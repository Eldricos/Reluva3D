// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Activation contexts among the XP-era calls (Win32Process::provideXpCalls),
// as Microsoft documents them ("Activation Contexts", ACTCTX and each
// function's page). Windows looks a context's assemblies up in WinSxS, as
// for a program built with Visual C++ 2005 that names Microsoft.VC80.CRT;
// here each DLL is found as it would be without one, as Reluva's stand-ins
// are the same whatever the version asked for. A context keeps the
// assemblies its manifest names, and the threads' stacks of them are kept
// for GetCurrentActCtx.

#include "emulation/x86/manifest.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kInvalidHandle = 0xffffffffu;
constexpr uint32_t kErrorFileNotFound = 2;
constexpr uint32_t kErrorInvalidParameter = 87;
constexpr uint32_t kErrorInsufficientBuffer = 122;
constexpr uint32_t kErrorResourceTypeNotFound = 1813;
constexpr uint32_t kErrorSxsCantGenerate = 14001; // ERROR_SXS_CANT_GEN_ACTCTX
constexpr uint32_t kErrorSxsKeyNotFound = 14007;
constexpr uint32_t kRtManifest = 24;

// ACTCTX's dwFlags.
constexpr uint32_t kResourceNameValid = 0x8;
constexpr uint32_t kHmoduleValid = 0x80;

struct ActivationContext : KernelObject {
    std::vector<ManifestDependency> assemblies;
    uint32_t references = 1;
};

// An attribute's value in a tag's text, or "".
std::string attribute(std::string_view tag, std::string_view name) {
    for (size_t at = tag.find(name); at != std::string_view::npos; at = tag.find(name, at + 1)) {
        if (at == 0 || (tag[at - 1] != ' ' && tag[at - 1] != '\t' && tag[at - 1] != '\n' && tag[at - 1] != '\r'))
            continue;
        size_t i = at + name.size();
        while (i < tag.size() && (tag[i] == ' ' || tag[i] == '\t'))
            ++i;
        if (i >= tag.size() || tag[i] != '=')
            continue;
        ++i;
        while (i < tag.size() && (tag[i] == ' ' || tag[i] == '\t'))
            ++i;
        if (i >= tag.size() || (tag[i] != '"' && tag[i] != '\''))
            continue;
        const size_t end = tag.find(tag[i], i + 1);
        if (end != std::string_view::npos)
            return std::string(tag.substr(i + 1, end - i - 1));
    }
    return "";
}

} // namespace

bool manifestDependencies(std::string_view xml, std::vector<ManifestDependency> &out) {
    out.clear();
    if (xml.size() >= 3 && uint8_t(xml[0]) == 0xef && uint8_t(xml[1]) == 0xbb && uint8_t(xml[2]) == 0xbf)
        xml.remove_prefix(3); // UTF-8's byte order mark
    // An element's name may have a namespace's prefix (asmv1:assembly).
    const auto named = [](std::string_view tag, std::string_view name) {
        const size_t end = tag.find_first_of(" \t\r\n/>");
        std::string_view element = tag.substr(0, end);
        if (const size_t colon = element.find(':'); colon != std::string_view::npos)
            element.remove_prefix(colon + 1);
        return element == name;
    };
    bool isManifest = false;
    int dependent = 0; // inside <dependentAssembly>
    for (size_t at = xml.find('<'); at != std::string_view::npos; at = xml.find('<', at + 1)) {
        const size_t end = xml.find('>', at);
        if (end == std::string_view::npos)
            break;
        const std::string_view tag = xml.substr(at + 1, end - at - 1);
        if (named(tag, "assembly"))
            isManifest = true;
        else if (named(tag, "dependentAssembly"))
            ++dependent;
        else if (!tag.empty() && tag[0] == '/' && named(tag.substr(1), "dependentAssembly"))
            dependent = std::max(0, dependent - 1);
        else if (dependent && named(tag, "assemblyIdentity"))
            out.push_back({attribute(tag, "name"), attribute(tag, "version")});
        at = end;
    }
    return isManifest;
}

void Win32Process::addXpActivationContextCalls() {
    const char *k = "KERNEL32.dll";
    // Each thread's contexts activated, with their cookies, the last on top.
    struct Activation {
        uint32_t cookie;
        uint32_t context;
    };
    auto stacks = std::make_shared<std::map<uint32_t, std::vector<Activation>>>();
    auto nextCookie = std::make_shared<uint32_t>(0x1000);

    // CreateActCtx(ACTCTX *): the manifest is lpSource's file, or with
    // ACTCTX_FLAG_RESOURCE_NAME_VALID its resource lpResourceName (an
    // RT_MANIFEST) in hModule, or in the module lpSource names, which must
    // be loaded.
    const auto create = [this](Cpu &c, bool wide) {
        const uint32_t info = c.arg(0);
        if (!info || !c.valid(info, 32) || c.read32(info) < 32) {
            _lastError = kErrorInvalidParameter;
            return kInvalidHandle;
        }
        const uint32_t flags = c.read32(info + 4);
        const auto text = [&](uint32_t at) { return wide ? wideString(c, at, 1024) : c.string(at); };
        const std::string source = c.read32(info + 8) ? text(c.read32(info + 8)) : "";
        std::string xml;
        if (flags & kResourceNameValid) {
            const Module *module = nullptr;
            if (flags & kHmoduleValid)
                module = moduleAt(c.read32(info + 28));
            else if (!source.empty()) {
                const size_t slash = source.find_last_of("\\/");
                module = this->module(slash == std::string::npos ? source : source.substr(slash + 1));
            }
            uint32_t name = c.read32(info + 20);
            Scratch scratch(*this);
            if (wide && name >= 0x10000) // the lookup takes names in code page 1252
                name = scratch.text(wideString(c, name, 256));
            const auto [data, size] =
                module ? resource(module->base, kRtManifest, name) : std::pair<uint32_t, uint32_t>{};
            if (!data) {
                _lastError = module ? kErrorResourceTypeNotFound : kErrorFileNotFound;
                return kInvalidHandle;
            }
            xml.assign(reinterpret_cast<const char *>(c.memory().data() + data), size);
        } else {
            std::ifstream in(hostPath(source, false), std::ios::binary);
            if (source.empty() || !in) {
                _lastError = kErrorFileNotFound;
                return kInvalidHandle;
            }
            xml.assign(std::istreambuf_iterator<char>(in), {});
        }
        auto context = std::make_shared<ActivationContext>();
        if (!manifestDependencies(xml, context->assemblies)) {
            _lastError = kErrorSxsCantGenerate;
            return kInvalidHandle;
        }
        return addHandle(context);
    };
    addMissing(k, "CreateActCtxA", 1, [create](Cpu &c) { return create(c, false); });
    addMissing(k, "CreateActCtxW", 1, [create](Cpu &c) { return create(c, true); });
    addMissing(k, "AddRefActCtx", 1, [this](Cpu &c) {
        if (auto context = object<ActivationContext>(c.arg(0)))
            ++context->references;
        return 0u;
    });
    addMissing(k, "ReleaseActCtx", 1, [this](Cpu &c) {
        if (auto context = object<ActivationContext>(c.arg(0)); context && !--context->references)
            closeHandle(c.arg(0));
        return 0u;
    });
    // ZombifyActCtx: the context stays usable here; nothing else reads it.
    addMissing(k, "ZombifyActCtx", 1, [this](Cpu &c) {
        if (!object<ActivationContext>(c.arg(0))) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        return 1u;
    });
    // ActivateActCtx(context, cookie *): a null context is the process's
    // default, as much one as any.
    addMissing(k, "ActivateActCtx", 2, [this, stacks, nextCookie](Cpu &c) {
        if (c.arg(0) && !object<ActivationContext>(c.arg(0))) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        const uint32_t cookie = (*nextCookie)++;
        if (auto context = object<ActivationContext>(c.arg(0)))
            ++context->references;
        (*stacks)[runningThreadId()].push_back({cookie, c.arg(0)});
        if (c.arg(1))
            c.write32(c.arg(1), cookie);
        return 1u;
    });
    // DeactivateActCtx(flags, cookie): the top one's cookie; one further
    // down with DEACTIVATE_ACTCTX_FLAG_FORCE_EARLY_DEACTIVATION (1), and
    // those above it with it. Windows raises an exception for any other.
    addMissing(k, "DeactivateActCtx", 2, [this, stacks](Cpu &c) {
        auto &stack = (*stacks)[runningThreadId()];
        size_t at = stack.size();
        while (at && stack[at - 1].cookie != c.arg(1))
            --at;
        if (!at) {
            c.abort("DeactivateActCtx with a cookie of no context activated on this thread");
            return 0u;
        }
        if (at != stack.size() && !(c.arg(0) & 1)) {
            c.abort("DeactivateActCtx of a context with others activated after it");
            return 0u;
        }
        while (stack.size() >= at) {
            const uint32_t context = stack.back().context;
            stack.pop_back();
            if (auto object = this->object<ActivationContext>(context); object && !--object->references)
                closeHandle(context);
        }
        return 1u;
    });
    addMissing(k, "GetCurrentActCtx", 1, [this, stacks](Cpu &c) {
        if (!c.valid(c.arg(0), 4)) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        const auto &stack = (*stacks)[runningThreadId()];
        const uint32_t context = stack.empty() ? 0 : stack.back().context;
        if (auto object = this->object<ActivationContext>(context))
            ++object->references;
        c.write32(c.arg(0), context);
        return 1u;
    });
    // QueryActCtxW(flags, context, instance, class, buffer, size, needed *):
    // ActivationContextBasicInformation (1) alone, {context, flags}; with
    // QUERY_ACTCTX_FLAG_USE_ACTIVE_ACTCTX (4), of the active one.
    addMissing(k, "QueryActCtxW", 7, [this, stacks](Cpu &c) {
        if (c.arg(3) != 1) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        uint32_t context = c.arg(1);
        if (c.arg(0) & 4) {
            const auto &stack = (*stacks)[runningThreadId()];
            context = stack.empty() ? 0 : stack.back().context;
        }
        if (c.arg(6))
            c.write32(c.arg(6), 8);
        if (c.arg(5) < 8 || !c.valid(c.arg(4), 8)) {
            _lastError = kErrorInsufficientBuffer;
            return 0u;
        }
        c.write32(c.arg(4), context);
        c.write32(c.arg(4) + 4, 0);
        return 1u;
    });
    // The redirection a context's assemblies make (a DLL's name to its
    // file in WinSxS, a window class to its version) isn't there: none
    // is found, and the program goes on with the plain name.
    for (const char *name : {"FindActCtxSectionStringA", "FindActCtxSectionStringW"})
        addMissing(k, name, 5, [this](Cpu &) {
            _lastError = kErrorSxsKeyNotFound;
            return 0u;
        });
    addMissing(k, "FindActCtxSectionGuid", 5, [this](Cpu &) {
        _lastError = kErrorSxsKeyNotFound;
        return 0u;
    });
}

} // namespace reluva::x86
