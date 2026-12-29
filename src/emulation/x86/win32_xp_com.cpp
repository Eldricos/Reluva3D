// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// COM servers among the XP-era calls (Win32Process::provideXpCalls): the
// classes a game's own DLLs serve, found in the registry as Microsoft
// documents it ("InprocServer32", "DllGetClassObject", "DllRegisterServer").
// A class an engine stands in for (createComObject) is made by that still;
// any other is looked up under HKEY_CLASSES_ROOT\CLSID\{class}, its DLL
// loaded, and the DLL's DllGetClassObject asked for its factory.

#include "emulation/x86/com.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kDllNotFound = 0x800401f8u;    // CO_E_DLLNOTFOUND
constexpr uint32_t kErrorInDll = 0x800401f9u;     // CO_E_ERRORINDLL
constexpr uint32_t kBadClassString = 0x800401f3u; // CO_E_CLASSSTRING
constexpr uint32_t kInprocServer = 0x1;           // CLSCTX_INPROC_SERVER
constexpr uint32_t kRegSz = 1;
constexpr uint32_t kRegExpandSz = 2;

// A key's default value as text: what's before its NUL.
std::optional<std::string> defaultText(const Win32Process &p, const std::string &key) {
    uint32_t type = 0;
    const auto value = p.registryValue(key, "", &type);
    if (!value || (type != kRegSz && type != kRegExpandSz))
        return std::nullopt;
    std::string text(value->begin(), value->end());
    if (const size_t nul = text.find('\0'); nul != std::string::npos)
        text.resize(nul);
    return text;
}

// The key under HKEY_CLASSES_ROOT, or, where Windows 2000 and later merge
// it in, under HKEY_LOCAL_MACHINE\Software\Classes.
std::optional<std::string> classesText(const Win32Process &p, const std::string &key) {
    if (auto text = defaultText(p, "HKEY_CLASSES_ROOT\\" + key))
        return text;
    return defaultText(p, "HKEY_LOCAL_MACHINE\\Software\\Classes\\" + key);
}

} // namespace

uint32_t Win32Process::serverClassObject(Cpu &c, uint32_t clsid, uint32_t iid, uint32_t out) {
    const std::string name = ComHost::guid(c, clsid);
    const std::optional<std::string> dll = classesText(*this, "CLSID\\" + name + "\\InprocServer32");
    if (!dll || dll->empty())
        return kClassNotRegistered;
    Scratch scratch(*this);
    const uint32_t module = callStandIn("KERNEL32.dll", "LoadLibraryA", {scratch.text(*dll)});
    if (!module)
        return kDllNotFound;
    const uint32_t entry = callStandIn("KERNEL32.dll", "GetProcAddress", {module, scratch.text("DllGetClassObject")});
    if (!entry)
        return kErrorInDll;
    // DllGetClassObject(class, interface, out), stdcall.
    return callGuest(entry, {clsid, iid, out});
}

Error Win32Process::registerServer(const std::string &dll) {
    Scratch scratch(*this);
    const uint32_t module = callStandIn("KERNEL32.dll", "LoadLibraryA", {scratch.text(dll)});
    if (!module)
        return Error::fail(dll + " couldn't be loaded");
    const uint32_t entry = callStandIn("KERNEL32.dll", "GetProcAddress", {module, scratch.text("DllRegisterServer")});
    if (!entry)
        return Error::fail(dll + " has no DllRegisterServer");
    uint32_t result = 0;
    if (Error e = _cpu.call(entry, {}, result))
        return e;
    if (result & 0x80000000u) {
        char code[16];
        std::snprintf(code, sizeof code, "0x%08x", result);
        return Error::fail(dll + "'s DllRegisterServer failed with " + code);
    }
    return Error::success();
}

void Win32Process::addXpComServerCalls() {
    _comServers = true;
    const char *o = "ole32.dll";
    // CoGetClassObject(class, context, server, interface, out): an
    // in-process server's alone; what an engine stands in for has no factory.
    addWhenImported(o, "CoGetClassObject", 5, [this](Cpu &c) {
        if (c.valid(c.arg(4), 4))
            c.write32(c.arg(4), 0);
        if (!(c.arg(1) & kInprocServer))
            return kClassNotRegistered;
        return serverClassObject(c, c.arg(0), c.arg(3), c.arg(4));
    });
    // CLSIDFromProgID(name, class *): HKEY_CLASSES_ROOT\name\CLSID.
    const auto fromName = [this](Cpu &c) {
        const std::string name = wideString(c, c.arg(0), 256);
        const std::optional<std::string> text = classesText(*this, name + "\\CLSID");
        if (!text || text->size() != 38 || !c.valid(c.arg(1), 16))
            return kBadClassString;
        ComHost::writeGuid(c, c.arg(1), *text);
        return ComHost::guid(c, c.arg(1)) == "{}" ? kBadClassString : 0u;
    };
    addWhenImported(o, "CLSIDFromProgID", 2, fromName);
    addWhenImported(o, "CLSIDFromProgIDEx", 2, fromName);
}

} // namespace reluva::x86
