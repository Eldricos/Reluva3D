// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// VERSION.dll: files' version resources, found as Windows' loader finds a
// DLL, and the languages' names
// (docs/common/x86/windows.md#files-versions-versiondll).

#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include "common/pe.h"
#include "common/text.h"
#include "common/version_resource.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kFileNotFound = 2;      // ERROR_FILE_NOT_FOUND
constexpr uint32_t kInvalidParameter = 87; // ERROR_INVALID_PARAMETER
constexpr uint32_t kNoVersion = 1813;      // ERROR_RESOURCE_TYPE_NOT_FOUND
constexpr uint32_t kVersionType = 16;      // RT_VERSION

// The folders GetSystemDirectoryA and GetWindowsDirectoryA give.
constexpr std::string_view kSystemFolder = "C:\\WINDOWS\\SYSTEM";
constexpr std::string_view kWindowsFolder = "C:\\WINDOWS";

// VerLanguageName's names: "Spanish (Traditional Sort)" and "Language
// Neutral" are its page's; the rest are [MS-LCID]'s language and place in
// that form (windows.md).
struct LanguageName {
    uint32_t id;
    std::string_view name;
};
constexpr LanguageName kLanguages[] = {
    {0x0407, "German (Germany)"},    {0x0409, "English (United States)"}, {0x040a, "Spanish (Traditional Sort)"},
    {0x040c, "French (France)"},     {0x0410, "Italian (Italy)"},         {0x0411, "Japanese (Japan)"},
    {0x0413, "Dutch (Netherlands)"}, {0x041d, "Swedish (Sweden)"},        {0x0809, "English (United Kingdom)"},
    {0x0c0a, "Spanish (Spain)"},
};
constexpr std::string_view kNeutral = "Language Neutral";

std::string_view languageName(uint32_t id) {
    for (const LanguageName &l : kLanguages)
        if (l.id == id)
            return l.name;
    return kNeutral;
}

// The first RT_VERSION resource in a module's image, whatever its name and
// language, as findResource finds it in a file.
std::vector<uint8_t> moduleVersion(Cpu &cpu, const Win32Process::Module &m) {
    const uint32_t rva = m.image.resourceRva;
    const uint32_t size = m.image.resourceSize;
    if (!rva || rva > m.size || size > m.size - rva)
        return {};
    const uint32_t base = m.base + rva;
    const auto inside = [&](uint32_t offset, uint32_t length) { return offset <= size && length <= size - offset; };
    // A directory's first entry (of the type, at the first level).
    const auto entry = [&](uint32_t directory, bool ofType) -> std::optional<uint32_t> {
        if (!inside(directory, 16))
            return std::nullopt;
        const uint32_t count = uint32_t(cpu.read16(base + directory + 12)) + cpu.read16(base + directory + 14);
        for (uint32_t i = 0; i < count && inside(directory + 16 + 8 * i, 8); ++i) {
            const uint32_t id = cpu.read32(base + directory + 16 + 8 * i);
            if (!ofType || id == kVersionType)
                return cpu.read32(base + directory + 20 + 8 * i);
        }
        return std::nullopt;
    };
    std::optional<uint32_t> e = entry(0, true);
    for (int level = 0; level < 2 && e; ++level)
        e = *e & 0x80000000u ? entry(*e & 0x7fffffffu, false) : std::nullopt;
    if (!e || *e & 0x80000000u || !inside(*e, 8))
        return {};
    const uint32_t dataRva = cpu.read32(base + *e);
    const uint32_t length = cpu.read32(base + *e + 4);
    if (dataRva > m.size || length > m.size - dataRva || !cpu.valid(m.base + dataRva, length))
        return {};
    const uint8_t *data = cpu.memory().data() + m.base + dataRva;
    return {data, data + length};
}

std::optional<std::vector<uint8_t>> readFile(const std::filesystem::path &path) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec))
        return std::nullopt;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return std::nullopt;
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), {});
}

// The version resource in a file's bytes; empty if it isn't a PE image or has none.
std::vector<uint8_t> fileVersion(const std::vector<uint8_t> &file) {
    PeImage pe;
    if (parsePe(file, pe))
        return {};
    return findResource(pe, file, kVersionType);
}

// A file's version resource, searched for as LoadLibrary searches for a
// DLL, but with no extension added to a name (inferred: GetFileVersionInfo's
// page names only LoadLibrary's search order, and LoadLibrary's own adds
// .DLL to a bare name). By a bare name: the module of that name loaded
// already, else the program's folder, the system folder, the Windows folder
// and the current folder. By a relative path: the path from each of those
// folders, as LoadLibrary's page appends it to each. Each path leads to that
// file, else the module GetModuleFileNameA says is there. Files are read
// through mapPath, not the program's file functions, so no fileOpened or
// fileRead hook hears of them.
std::vector<uint8_t> findFileVersion(const Win32Process &process, Cpu &cpu, const std::string &name, uint32_t &error) {
    error = kFileNotFound;
    if (name.empty())
        return {};
    const auto read = [&](const std::string &path) -> std::optional<std::vector<uint8_t>> {
        if (!process.mapPath)
            return std::nullopt;
        const std::optional<std::filesystem::path> host = process.mapPath(path, false);
        return host ? readFile(*host) : std::nullopt;
    };
    const auto found = [&](const std::vector<uint8_t> &resource) {
        error = resource.empty() ? kNoVersion : 0;
        return resource;
    };
    const auto at = [&](const std::string &path) -> std::optional<std::vector<uint8_t>> {
        if (const auto file = read(path))
            return found(fileVersion(*file));
        for (const Win32Process::Module *m : process.modules())
            if (text::equalsIgnoreCase(process.programFolder() + m->name, path))
                return found(moduleVersion(cpu, *m));
        return std::nullopt;
    };
    if (name.find_first_of("\\/:") == std::string::npos)
        for (const Win32Process::Module *m : process.modules())
            if (text::equalsIgnoreCase(m->name, name))
                return found(moduleVersion(cpu, *m));
    const bool full = (name.size() >= 2 && name[1] == ':') || name[0] == '\\' || name[0] == '/';
    if (full)
        return at(process.fullPath(name)).value_or(std::vector<uint8_t>());
    for (std::string folder :
         {process.programFolder(), std::string(kSystemFolder), std::string(kWindowsFolder), process.currentFolder()}) {
        if (!folder.empty() && folder.back() != '\\')
            folder += '\\';
        if (auto resource = at(Win32Process::fullPathFrom(folder, name)))
            return *resource;
    }
    return {};
}

} // namespace

void Win32Process::addVersionStandIns() {
    const char *v = "VERSION.dll";
    // Only a program's import gives these a native address, the one its
    // missing import's stub would take, so a process whose program doesn't
    // import them has every address it would have without them.
    const auto lazy = [this](const char *dll, const char *name, int args, std::function<uint32_t(Cpu &)> fn) {
        const uint32_t pop = uint32_t(args) * 4;
        provideWhenImported(dll, name, [fn = std::move(fn), pop](Cpu &c) {
            c.reg[Cpu::EAX] = fn(c);
            return pop;
        });
    };
    // The blocks GetFileVersionInfo filled, by address: the bytes copied, the
    // buffer's size, past which VerQueryValue doesn't look, and the root's
    // wLength, so a block of another length put there later isn't taken
    // for it.
    struct Filled {
        uint32_t copied = 0;
        uint32_t room = 0;
        uint16_t rootLength = 0;
    };
    auto filled = std::make_shared<std::map<uint32_t, Filled>>();

    // GetFileVersionInfoSize(name, handle*): twice the resource, as the A
    // form's text copies go in the block's second half.
    const auto size = [this](Cpu &c, const std::string &name) -> uint32_t {
        if (c.arg(1) && c.valid(c.arg(1), 4))
            c.write32(c.arg(1), 0);
        if (!c.arg(0)) {
            _lastError = kInvalidParameter;
            return 0;
        }
        uint32_t error = 0;
        const std::vector<uint8_t> resource = findFileVersion(*this, c, name, error);
        if (resource.empty()) {
            _lastError = error;
            return 0;
        }
        return uint32_t(resource.size() * 2);
    };
    lazy(v, "GetFileVersionInfoSizeA", 2, [size](Cpu &c) { return size(c, c.string(c.arg(0))); });
    lazy(v, "GetFileVersionInfoSizeW", 2, [size](Cpu &c) { return size(c, wideString(c, c.arg(0))); });
    // GetFileVersionInfo(name, ignored, size, data): cut to the buffer if it's short.
    const auto info = [this, filled](Cpu &c, const std::string &name) -> uint32_t {
        const uint32_t room = c.arg(2);
        const uint32_t data = c.arg(3);
        if (!c.arg(0) || !data || !room || !c.valid(data, room)) {
            _lastError = kInvalidParameter;
            return 0;
        }
        uint32_t error = 0;
        const std::vector<uint8_t> resource = findFileVersion(*this, c, name, error);
        if (resource.empty()) {
            _lastError = error;
            return 0;
        }
        const auto copied = uint32_t(std::min<size_t>(resource.size(), room));
        std::copy_n(resource.begin(), copied, c.memory().begin() + data);
        // Blocks filled before in the buffer are written over.
        filled->erase(filled->lower_bound(data), filled->lower_bound(data + room));
        (*filled)[data] = {copied, room, c.read16(data)};
        return 1;
    };
    lazy(v, "GetFileVersionInfoA", 4, [info](Cpu &c) { return info(c, c.string(c.arg(0))); });
    lazy(v, "GetFileVersionInfoW", 4, [info](Cpu &c) { return info(c, wideString(c, c.arg(0))); });

    // VerQueryValue(block, subBlock, value**, length*): a binary value where
    // it is; text where it is for the W form, and for the A form a copy in
    // code page 1252, with its NUL, at the root's length past its structure.
    // The length is the value's bytes, or its characters with the NUL; a
    // name with no value gives 0, its place and a length of 0.
    const auto query = [this, filled](Cpu &c, const std::string &subBlock, bool wide) -> uint32_t {
        const uint32_t block = c.arg(0);
        const uint32_t out = c.arg(2);
        const uint32_t length = c.arg(3);
        if (!c.valid(block, 6) || !c.arg(1) || !c.valid(out, 4))
            return 0;
        const uint16_t rootLength = c.read16(block);
        // A block GetFileVersionInfo didn't fill: a copy of one, room to
        // twice its length; one in a module's resources, none past it. A
        // copy in a module's data sections is still a copy. Unsigned, a
        // block below the resources wraps past their size.
        Filled extent{rootLength, 2u * rootLength};
        for (const Module *m : modules())
            if (block >= m->base && block - m->base - m->image.resourceRva < m->image.resourceSize)
                extent.room = rootLength;
        if (const auto it = filled->find(block); it != filled->end() && it->second.rootLength == rootLength)
            extent = {std::min<uint32_t>(it->second.copied, rootLength), it->second.room};
        if (!c.valid(block, extent.copied))
            return 0;
        const std::span<const uint8_t> bytes(c.memory().data() + block, extent.copied);
        const std::optional<VersionValue> found = findVersionValue(bytes, subBlock);
        if (!found)
            return 0;
        // A value GetFileVersionInfo cut short isn't there.
        const uint32_t declared = uint32_t(c.read16(block + found->node + 2)) * (found->text ? 2 : 1);
        if (extent.copied < rootLength && found->offset + declared > extent.copied)
            return 0;
        uint32_t at = block + found->offset;
        uint32_t count = found->bytes;
        if (found->text) {
            const uint32_t characters = found->bytes / 2;
            uint32_t n = 0;
            while (n < characters && c.read16(at + 2 * n))
                ++n;
            if (!wide && characters) {
                const uint32_t copy = rootLength + found->node;
                if (copy > extent.room || n + 1 > extent.room - copy || !c.valid(block + copy, n + 1))
                    return 0;
                for (uint32_t i = 0; i < n; ++i)
                    c.write8(block + copy + i, text::toWindows1252(c.read16(at + 2 * i)));
                c.write8(block + copy + n, 0);
                at = block + copy;
                count = n + 1;
            } else {
                count = n < characters ? n + 1 : n;
            }
        }
        c.write32(out, at);
        if (c.valid(length, 4))
            c.write32(length, count);
        return count ? 1u : 0u;
    };
    lazy(v, "VerQueryValueA", 4, [query](Cpu &c) { return query(c, c.string(c.arg(1)), false); });
    lazy(v, "VerQueryValueW", 4, [query](Cpu &c) { return query(c, wideString(c, c.arg(1)), true); });

    // VerLanguageName(language, text, characters): the name cut to the
    // room, with its NUL; its length without.
    lazy(v, "VerLanguageNameA", 3, [](Cpu &c) -> uint32_t {
        const std::string_view name = languageName(c.arg(0));
        if (!c.arg(1) || !c.writeString(c.arg(1), name, c.arg(2)))
            return 0;
        return uint32_t(std::min<size_t>(name.size(), c.arg(2) - 1));
    });
    lazy(v, "VerLanguageNameW", 3, [](Cpu &c) -> uint32_t {
        const std::string_view name = languageName(c.arg(0));
        if (!c.arg(1) || !writeWide(c, c.arg(1), name, c.arg(2)))
            return 0;
        return uint32_t(std::min<size_t>(name.size(), c.arg(2) - 1));
    });
}

} // namespace reluva::x86
