// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// ADVAPI32's registry and ole32's COM start-up, as Microsoft documents
// them. The registry lives in memory: what the engine puts there (the
// values an installer would have written) and what the program writes.
// COM objects come from the engine (createComObject); without it, no class
// is registered.

#include "emulation/x86/com.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include "common/text.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kErrorFileNotFound = 2;
constexpr uint32_t kErrorAccessDenied = 5;
constexpr uint32_t kErrorInvalidHandle = 6;
constexpr uint32_t kErrorMoreData = 234;
constexpr uint32_t kErrorNoMoreItems = 259;

std::string lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

const char *rootName(uint32_t key) {
    switch (key) {
    case 0x80000000u:
        return "HKEY_CLASSES_ROOT";
    case 0x80000001u:
        return "HKEY_CURRENT_USER";
    case 0x80000002u:
        return "HKEY_LOCAL_MACHINE";
    case 0x80000003u:
        return "HKEY_USERS";
    case 0x80000005u:
        return "HKEY_CURRENT_CONFIG";
    default:
        return nullptr;
    }
}

std::string guid(Cpu &c, uint32_t p) {
    if (!c.valid(p, 16))
        return "{?}";
    char buf[40];
    std::snprintf(buf, sizeof buf, "{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", c.read32(p), c.read16(p + 4),
                  c.read16(p + 6), c.read8(p + 8), c.read8(p + 9), c.read8(p + 10), c.read8(p + 11), c.read8(p + 12),
                  c.read8(p + 13), c.read8(p + 14), c.read8(p + 15));
    return buf;
}

// Whether a value of a type is text: REG_SZ, REG_EXPAND_SZ, REG_MULTI_SZ.
bool isText(uint32_t type) {
    return type == kRegSz || type == 2 || type == 7;
}

} // namespace

void Win32Process::setRegistryValue(const std::string &key, const std::string &name, uint32_t type,
                                    std::vector<uint8_t> data) {
    // The key and those above it come into being.
    for (size_t at = key.find('\\'); at != std::string::npos; at = key.find('\\', at + 1))
        _registry.emplace(lower(key.substr(0, at)), RegistryKey{key.substr(0, at), {}});
    RegistryKey &k = _registry.emplace(lower(key), RegistryKey{key, {}}).first->second;
    for (auto &[n, v] : k.values)
        if (lower(n) == lower(name)) {
            v = {type, std::move(data)};
            return;
        }
    k.values.push_back({name, {type, std::move(data)}});
}

void Win32Process::setRegistryString(const std::string &key, const std::string &name, const std::string &text) {
    std::vector<uint8_t> data(text.begin(), text.end());
    data.push_back(0);
    setRegistryValue(key, name, kRegSz, std::move(data));
}

std::optional<std::vector<uint8_t>> Win32Process::registryValue(const std::string &key, const std::string &name,
                                                                uint32_t *type) const {
    auto it = _registry.find(lower(key));
    if (it == _registry.end())
        return std::nullopt;
    for (const auto &[n, v] : it->second.values)
        if (lower(n) == lower(name)) {
            if (type)
                *type = v.first;
            return v.second;
        }
    return std::nullopt;
}

void Win32Process::addRegistryStandIns() {
    const char *a = "ADVAPI32.dll";
    const char *o = "ole32.dll";

    // What every Windows has: the installed locales, English (United
    // States) the system's.
    const std::string locales = "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Control\\Nls\\Locale";
    setRegistryString(locales, "", "00000409");
    setRegistryString(locales, "00000409", "1");

    // The full path of `sub` under an open key or root; empty if the
    // handle is neither.
    auto pathOf = [this](Cpu &c, uint32_t key, uint32_t sub) -> std::string {
        std::string base;
        if (const char *root = rootName(key))
            base = root;
        else if (auto it = _openKeys.find(key); it != _openKeys.end())
            base = _registry.at(it->second).path;
        else
            return {};
        std::string rest = sub ? c.string(sub) : std::string();
        while (!rest.empty() && rest.back() == '\\')
            rest.pop_back();
        while (!rest.empty() && rest.front() == '\\')
            rest.erase(0, 1);
        return rest.empty() ? base : base + "\\" + rest;
    };
    auto open = [this](const std::string &path) {
        const uint32_t handle = _nextKey;
        _nextKey += 4;
        _openKeys[handle] = lower(path);
        return handle;
    };
    auto keyOf = [this](uint32_t handle) -> RegistryKey * {
        if (const char *root = rootName(handle)) {
            auto it = _registry.emplace(lower(root), RegistryKey{root, {}}).first;
            return &it->second;
        }
        auto it = _openKeys.find(handle);
        return it == _openKeys.end() ? nullptr : &_registry.at(it->second);
    };

    // RegOpenKeyExA(key, sub, options, access, result)
    stdcall(a, "RegOpenKeyExA", 5, [this, pathOf, open](Cpu &c) {
        const std::string path = pathOf(c, c.arg(0), c.arg(1));
        if (path.empty())
            return kErrorInvalidHandle;
        const char *root = rootName(c.arg(0));
        const bool isRoot = root && lower(path) == lower(root); // a root is always there
        if (!_registry.count(lower(path)) && !isRoot)
            return kErrorFileNotFound;
        _registry.emplace(lower(path), RegistryKey{path, {}});
        c.write32(c.arg(4), open(path));
        return 0u;
    });
    stdcall(a, "RegOpenKeyA", 3, [this, pathOf, open](Cpu &c) {
        const std::string path = pathOf(c, c.arg(0), c.arg(1));
        if (path.empty())
            return kErrorInvalidHandle;
        if (!_registry.count(lower(path)))
            return kErrorFileNotFound;
        c.write32(c.arg(2), open(path));
        return 0u;
    });
    // RegCreateKeyExA(key, sub, reserved, class, options, access, security,
    // result, disposition): 1 made, 2 there already.
    stdcall(a, "RegCreateKeyExA", 9, [this, pathOf, open](Cpu &c) {
        const std::string path = pathOf(c, c.arg(0), c.arg(1));
        if (path.empty())
            return kErrorInvalidHandle;
        const bool existed = _registry.count(lower(path)) != 0;
        if (!existed) {
            for (size_t at = path.find('\\'); at != std::string::npos; at = path.find('\\', at + 1))
                _registry.emplace(lower(path.substr(0, at)), RegistryKey{path.substr(0, at), {}});
            _registry.emplace(lower(path), RegistryKey{path, {}});
            programMadeKey(path);
        }
        c.write32(c.arg(7), open(path));
        if (c.arg(8))
            c.write32(c.arg(8), existed ? 2u : 1u);
        return 0u;
    });
    // RegDeleteKeyA(key, sub): the key and its values, as Windows NT does
    // it, which won't delete a key with keys under it (Windows 95 would).
    // Open handles to it are left dangling; the engine isn't told
    // (registryWritten is for values).
    stdcall(a, "RegDeleteKeyA", 2, [this, pathOf](Cpu &c) {
        const std::string path = pathOf(c, c.arg(0), c.arg(1));
        if (path.empty())
            return kErrorInvalidHandle;
        const std::string key = lower(path);
        if (rootName(c.arg(0)) && key == lower(rootName(c.arg(0))))
            return kErrorAccessDenied; // a root can't be deleted
        auto it = _registry.find(key);
        if (it == _registry.end())
            return kErrorFileNotFound;
        const std::string below = key + "\\";
        auto sub = _registry.lower_bound(below);
        if (sub != _registry.end() && sub->first.compare(0, below.size(), below) == 0)
            return kErrorAccessDenied;
        _registry.erase(it);
        programDeletedKey(path);
        return 0u;
    });
    stdcall(a, "RegCloseKey", 1, [this](Cpu &c) {
        if (rootName(c.arg(0)))
            return 0u;
        return _openKeys.erase(c.arg(0)) ? 0u : kErrorInvalidHandle;
    });
    // RegSetValueExA(key, name, reserved, type, data, size)
    stdcall(a, "RegSetValueExA", 6, [this, keyOf](Cpu &c) {
        RegistryKey *k = keyOf(c.arg(0));
        if (!k || !c.valid(c.arg(4), c.arg(5)))
            return kErrorInvalidHandle;
        const std::string name = c.arg(1) ? c.string(c.arg(1)) : std::string();
        const uint8_t *p = c.memory().data() + c.arg(4);
        const std::string path = k->path;
        setRegistryValue(path, name, c.arg(3), std::vector<uint8_t>(p, p + c.arg(5)));
        programWroteValue(path, name);
        if (registryWritten)
            registryWritten(path, name);
        return 0u;
    });
    // RegQueryValueExA(key, name, reserved, type, data, size): with no
    // buffer, or too small a one, the size needed.
    stdcall(a, "RegQueryValueExA", 6, [this, keyOf](Cpu &c) {
        RegistryKey *k = keyOf(c.arg(0));
        if (!k)
            return kErrorInvalidHandle;
        const std::string name = c.arg(1) ? c.string(c.arg(1)) : std::string();
        uint32_t type = 0;
        auto value = registryValue(k->path, name, &type);
        if (!value)
            return kErrorFileNotFound;
        const uint32_t typeOut = c.arg(3);
        const uint32_t data = c.arg(4);
        const uint32_t size = c.arg(5);
        if (typeOut)
            c.write32(typeOut, type);
        const uint32_t n = uint32_t(value->size());
        const uint32_t room = size ? c.read32(size) : 0;
        if (size)
            c.write32(size, n);
        if (!data)
            return 0u;
        if (room < n || !c.valid(data, n))
            return kErrorMoreData;
        if (n)
            std::memcpy(c.memory().data() + data, value->data(), n);
        return 0u;
    });
    // RegEnumValueA(key, index, name, name size, reserved, type, data, data
    // size): the sizes are in and out; the name's leaves out its terminator.
    stdcall(a, "RegEnumValueA", 8, [keyOf](Cpu &c) {
        RegistryKey *k = keyOf(c.arg(0));
        if (!k)
            return kErrorInvalidHandle;
        const uint32_t index = c.arg(1);
        if (index >= k->values.size())
            return kErrorNoMoreItems;
        const auto &[name, value] = k->values[index];
        const uint32_t nameOut = c.arg(2);
        const uint32_t nameSize = c.arg(3);
        const uint32_t typeOut = c.arg(5);
        const uint32_t data = c.arg(6);
        const uint32_t dataSize = c.arg(7);
        if (!c.valid(nameSize, 4) || c.read32(nameSize) < name.size() + 1 ||
            !c.valid(nameOut, uint32_t(name.size() + 1)))
            return kErrorMoreData;
        c.writeString(nameOut, name, uint32_t(name.size() + 1));
        c.write32(nameSize, uint32_t(name.size()));
        if (typeOut)
            c.write32(typeOut, value.first);
        const uint32_t n = uint32_t(value.second.size());
        if (dataSize) {
            const uint32_t room = c.read32(dataSize);
            c.write32(dataSize, n);
            if (data) {
                if (room < n || !c.valid(data, n))
                    return kErrorMoreData;
                if (n)
                    std::memcpy(c.memory().data() + data, value.second.data(), n);
            }
        }
        return 0u;
    });

    // COM.
    stdcall(o, "CoInitialize", 1, [](Cpu &) { return 0u; }); // S_OK
    stdcall(o, "CoInitializeEx", 2, [](Cpu &) { return 0u; });
    stdcall(o, "CoUninitialize", 0, [](Cpu &) { return 0u; });
    // CoCreateInstance(class, outer, context, interface, result)
    stdcall(o, "CoCreateInstance", 5, [this](Cpu &c) {
        const uint32_t out = c.arg(4);
        if (out && c.valid(out, 4))
            c.write32(out, 0);
        const uint32_t made =
            createComObject ? createComObject(guid(c, c.arg(0)), guid(c, c.arg(3)), out) : kClassNotRegistered;
        if (made != kClassNotRegistered || !_comServers)
            return made;
        // The class's factory, from its server's DLL, makes it: IClassFactory's
        // CreateInstance(outer, iid, out), then Release.
        Scratch scratch(*this);
        const uint32_t factoryIid = scratch.block(16);
        const uint32_t factory = scratch.block(4);
        ComHost::writeGuid(c, factoryIid, "{00000001-0000-0000-c000-000000000046}");
        if (const uint32_t e = serverClassObject(c, c.arg(0), factoryIid, factory))
            return e;
        const uint32_t object = c.read32(factory);
        const uint32_t vtable = c.read32(object);
        const uint32_t r = callGuest(c.read32(vtable + 12), {object, c.arg(1), c.arg(3), out});
        callGuest(c.read32(vtable + 8), {object});
        return r;
    });
}

// provideXpCalls' part: the UTF-16 forms, and what else is asked of keys.
// A value's text is kept as Windows-1252, as the narrow calls write it.
void Win32Process::addXpRegistryCalls() {
    const char *a = "ADVAPI32.dll";
    addWide(a, "RegOpenKey", "-s-");
    addWide(a, "RegOpenKeyEx", "-s---");
    addMissing(a, "RegCreateKeyA", 3, [this, a](Cpu &c) {
        return callStandIn(a, "RegCreateKeyExA", {c.arg(0), c.arg(1), 0, 0, 0, 0, 0, c.arg(2), 0});
    });
    addWide(a, "RegCreateKey", "-s-");
    addWide(a, "RegCreateKeyEx", "-s-s-----");
    addWide(a, "RegDeleteKey", "-s");
    addMissing(a, "RegFlushKey", 1, [](Cpu &) { return 0u; });

    const auto pathOf = [this](uint32_t key) -> std::string {
        if (const char *root = rootName(key))
            return root;
        const auto it = _openKeys.find(key);
        const auto found = it == _openKeys.end() ? _registry.end() : _registry.find(it->second);
        return found == _registry.end() ? std::string() : found->second.path;
    };
    addMissing(a, "RegDeleteValueA", 2, [this, pathOf](Cpu &c) {
        const std::string path = pathOf(c.arg(0));
        if (path.empty())
            return kErrorInvalidHandle;
        const std::string given = c.arg(1) ? c.string(c.arg(1)) : std::string();
        const std::string name = lower(given);
        const auto key = _registry.find(lower(path));
        if (key == _registry.end() ||
            !std::erase_if(key->second.values, [&](const auto &value) { return lower(value.first) == name; }))
            return kErrorFileNotFound;
        programDeletedValue(key->second.path, given);
        return 0u;
    });
    addWide(a, "RegDeleteValue", "-s");

    // The names of the keys straight under a key.
    const auto keysUnder = [this](const std::string &path) {
        std::vector<std::string> names;
        const std::string prefix = lower(path) + "\\";
        for (auto it = _registry.lower_bound(prefix); it != _registry.end() && it->first.starts_with(prefix); ++it)
            if (it->first.find('\\', prefix.size()) == std::string::npos)
                names.push_back(it->second.path.substr(prefix.size()));
        return names;
    };
    // A key's name by its number, into `room` characters.
    const auto enumKey = [pathOf, keysUnder](Cpu &c, uint32_t out, uint32_t room, bool wide, uint32_t &length) {
        const std::string path = pathOf(c.arg(0));
        if (path.empty())
            return kErrorInvalidHandle;
        const std::vector<std::string> names = keysUnder(path);
        if (c.arg(1) >= names.size())
            return kErrorNoMoreItems;
        const std::string &name = names[c.arg(1)];
        length = uint32_t(name.size());
        if (room <= length || !(wide ? writeWide(c, out, name, room) : c.writeString(out, name, room)))
            return kErrorMoreData;
        return 0u;
    };
    for (const bool wide : {false, true}) {
        const std::string suffix = wide ? "W" : "A";
        // RegEnumKey(key, index, name out, room)
        addMissing(a, "RegEnumKey" + suffix, 4, [enumKey, wide](Cpu &c) {
            uint32_t length = 0;
            return enumKey(c, c.arg(2), c.arg(3), wide, length);
        });
        // RegEnumKeyEx(key, index, name out, room (the length out),
        // reserved, class out, its room, last written): keys have no class
        // and no time here.
        addMissing(a, "RegEnumKeyEx" + suffix, 8, [enumKey, wide](Cpu &c) {
            uint32_t length = 0;
            const uint32_t result = enumKey(c, c.arg(2), c.read32(c.arg(3)), wide, length);
            if (result)
                return result;
            c.write32(c.arg(3), length);
            if (c.arg(6)) {
                if (c.arg(5) && c.read32(c.arg(6)))
                    wide ? c.write16(c.arg(5), 0) : c.write8(c.arg(5), 0);
                c.write32(c.arg(6), 0);
            }
            if (c.arg(7)) {
                c.write32(c.arg(7), 0);
                c.write32(c.arg(7) + 4, 0);
            }
            return 0u;
        });
        // RegQueryInfoKey(key, class, class room, reserved, keys, longest
        // key's name, longest class, values, longest value's name, longest
        // value, security descriptor, last written)
        addMissing(a, "RegQueryInfoKey" + suffix, 12, [this, pathOf, keysUnder, wide](Cpu &c) {
            const std::string path = pathOf(c.arg(0));
            if (path.empty())
                return kErrorInvalidHandle;
            uint32_t longestKey = 0;
            const std::vector<std::string> names = keysUnder(path);
            for (const std::string &name : names)
                longestKey = std::max(longestKey, uint32_t(name.size()));
            uint32_t count = 0;
            uint32_t longestName = 0;
            uint32_t longestData = 0;
            if (const auto key = _registry.find(lower(path)); key != _registry.end())
                for (const auto &[name, value] : key->second.values) {
                    ++count;
                    longestName = std::max(longestName, uint32_t(name.size()));
                    longestData =
                        std::max(longestData, uint32_t(value.second.size()) * (wide && isText(value.first) ? 2 : 1));
                }
            const std::pair<int, uint32_t> answers[] = {{2, 0},           {4, uint32_t(names.size())},
                                                        {5, longestKey},  {6, 0},
                                                        {7, count},       {8, longestName},
                                                        {9, longestData}, {10, 0}};
            if (c.arg(1) && c.arg(2) && c.read32(c.arg(2)))
                wide ? c.write16(c.arg(1), 0) : c.write8(c.arg(1), 0);
            for (const auto &[argument, answer] : answers)
                if (c.arg(argument))
                    c.write32(c.arg(argument), answer);
            if (c.arg(11)) {
                c.write32(c.arg(11), 0);
                c.write32(c.arg(11) + 4, 0);
            }
            return 0u;
        });
    }

    // Values, their data narrowed and widened where it's text. A string may
    // hold NULs (REG_MULTI_SZ), so it goes by its size.
    addMissing(a, "RegSetValueExW", 6, [this, a](Cpu &c) {
        Scratch scratch(*this);
        const uint32_t name = c.arg(1) ? scratch.text(wideString(c, c.arg(1))) : 0;
        uint32_t data = c.arg(4);
        uint32_t size = c.arg(5);
        if (isText(c.arg(3)) && c.valid(data, size)) {
            size /= 2;
            const uint32_t narrow = scratch.block(size);
            for (uint32_t i = 0; i < size; ++i)
                c.write8(narrow + i, text::toWindows1252(c.read16(data + 2 * i)));
            data = narrow;
        }
        return callStandIn(a, "RegSetValueExA", {c.arg(0), name, c.arg(2), c.arg(3), data, size});
    });
    const auto giveData = [](Cpu &c, uint32_t type, uint32_t narrow, uint32_t size, uint32_t out, uint32_t sizeAt) {
        const uint32_t unit = isText(type) ? 2 : 1;
        const uint32_t room = sizeAt ? c.read32(sizeAt) : 0;
        if (sizeAt)
            c.write32(sizeAt, size * unit);
        if (!out)
            return 0u;
        if (room < size * unit || !c.valid(out, size * unit))
            return kErrorMoreData;
        for (uint32_t i = 0; i < size; ++i)
            unit == 2 ? c.write16(out + 2 * i, text::fromWindows1252(c.read8(narrow + i)))
                      : c.write8(out + i, c.read8(narrow + i));
        return 0u;
    };
    addMissing(a, "RegQueryValueExW", 6, [this, a, giveData](Cpu &c) {
        Scratch scratch(*this);
        const uint32_t name = c.arg(1) ? scratch.text(wideString(c, c.arg(1))) : 0;
        const uint32_t type = scratch.block(4);
        const uint32_t size = scratch.block(4);
        if (const uint32_t error = callStandIn(a, "RegQueryValueExA", {c.arg(0), name, 0, type, 0, size}))
            return error;
        const uint32_t data = scratch.block(c.read32(size));
        if (const uint32_t error = callStandIn(a, "RegQueryValueExA", {c.arg(0), name, 0, type, data, size}))
            return error;
        if (c.arg(3))
            c.write32(c.arg(3), c.read32(type));
        return giveData(c, c.read32(type), data, c.read32(size), c.arg(4), c.arg(5));
    });
    // RegEnumValueW(key, index, name out, room, reserved, type, data, size)
    addMissing(a, "RegEnumValueW", 8, [this, a, giveData](Cpu &c) {
        constexpr uint32_t kNameRoom = 0x4000;
        Scratch scratch(*this);
        const uint32_t name = scratch.block(kNameRoom);
        const uint32_t length = scratch.block(4);
        const uint32_t type = scratch.block(4);
        const uint32_t size = scratch.block(4);
        c.write32(length, kNameRoom);
        if (const uint32_t error =
                callStandIn(a, "RegEnumValueA", {c.arg(0), c.arg(1), name, length, 0, type, 0, size}))
            return error;
        const uint32_t data = scratch.block(c.read32(size));
        c.write32(length, kNameRoom);
        if (const uint32_t error =
                callStandIn(a, "RegEnumValueA", {c.arg(0), c.arg(1), name, length, 0, type, data, size}))
            return error;
        const uint32_t room = c.read32(c.arg(3));
        if (room <= c.read32(length) || !writeWide(c, c.arg(2), c.string(name, kNameRoom), room))
            return kErrorMoreData;
        c.write32(c.arg(3), c.read32(length));
        if (c.arg(5))
            c.write32(c.arg(5), c.read32(type));
        return c.arg(7) || c.arg(6) ? giveData(c, c.read32(type), data, c.read32(size), c.arg(6), c.arg(7)) : 0u;
    });
}

// What the program changes, kept for keepRegistry. A key or value it
// deletes stops being its own; one it makes again after a deletion is
// written after the deletion, which the file keeps first.

void Win32Process::programMadeKey(const std::string &path) {
    _programKeys.emplace(lower(path), path);
    saveKeptRegistry();
}

void Win32Process::programWroteValue(const std::string &path, const std::string &name) {
    const ValueKey key{lower(path), lower(name)};
    _programValues[key] = {path, name};
    _programDeletedValues.erase(key);
    saveKeptRegistry();
}

void Win32Process::programDeletedKey(const std::string &path) {
    const std::string key = lower(path);
    const auto under = [&](const std::string &other) { return other == key || other.starts_with(key + "\\"); };
    std::erase_if(_programKeys, [&](const auto &entry) { return under(entry.first); });
    std::erase_if(_programValues, [&](const auto &entry) { return under(entry.first.first); });
    std::erase_if(_programDeletedValues, [&](const auto &entry) { return under(entry.first.first); });
    _programDeletedKeys[key] = path;
    saveKeptRegistry();
}

void Win32Process::programDeletedValue(const std::string &path, const std::string &name) {
    const ValueKey key{lower(path), lower(name)};
    _programValues.erase(key);
    _programDeletedValues[key] = {path, name};
    saveKeptRegistry();
}

void Win32Process::saveKeptRegistry() const {
    if (_keptRegistry.empty())
        return;
    RegFile file;
    for (const auto &[key, path] : _programDeletedKeys)
        file.keys.push_back({path, true, {}});
    // Each key the program made or wrote in, with its values as they are now.
    std::map<std::string, RegFileKey> keys;
    const auto keyOf = [&](const std::string &lowerPath, const std::string &path) -> RegFileKey & {
        RegFileKey &key = keys[lowerPath];
        if (key.path.empty()) {
            const auto it = _registry.find(lowerPath);
            key.path = it == _registry.end() ? path : it->second.path;
        }
        return key;
    };
    for (const auto &[lowerPath, path] : _programKeys)
        if (_registry.count(lowerPath))
            keyOf(lowerPath, path);
    for (const auto &[at, given] : _programValues) {
        uint32_t type = 0;
        std::optional<std::vector<uint8_t>> data = registryValue(given.first, given.second, &type);
        if (data)
            keyOf(at.first, given.first).values.push_back({given.second, type, std::move(*data), false});
    }
    for (const auto &[at, given] : _programDeletedValues)
        keyOf(at.first, given.first).values.push_back({given.second, 0, {}, true});
    for (auto &[lowerPath, key] : keys)
        file.keys.push_back(std::move(key));
    const std::vector<uint8_t> bytes = file.write();
    std::ofstream out(_keptRegistry, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

void Win32Process::eraseRegistryKey(const std::string &path) {
    const std::string key = lower(path);
    _registry.erase(key);
    const std::string below = key + "\\";
    for (auto it = _registry.lower_bound(below); it != _registry.end() && it->first.starts_with(below);)
        it = _registry.erase(it);
}

void Win32Process::applyRegFile(const RegFile &file, bool asProgram) {
    // Saved once at the end, not at each change.
    const std::filesystem::path kept = std::exchange(_keptRegistry, {});
    for (const RegFileKey &key : file.keys) {
        if (key.remove) {
            eraseRegistryKey(key.path);
            if (asProgram)
                programDeletedKey(key.path);
            continue;
        }
        const bool existed = _registry.count(lower(key.path)) != 0;
        if (!existed) {
            for (size_t at = key.path.find('\\'); at != std::string::npos; at = key.path.find('\\', at + 1))
                _registry.emplace(lower(key.path.substr(0, at)), RegistryKey{key.path.substr(0, at), {}});
            _registry.emplace(lower(key.path), RegistryKey{key.path, {}});
            if (asProgram)
                programMadeKey(key.path);
        }
        for (const RegFileValue &value : key.values) {
            if (!value.remove) {
                setRegistryValue(key.path, value.name, value.type, value.data);
                if (asProgram)
                    programWroteValue(key.path, value.name);
                continue;
            }
            auto &values = _registry.at(lower(key.path)).values;
            std::erase_if(values, [&](const auto &v) { return lower(v.first) == lower(value.name); });
            if (asProgram)
                programDeletedValue(key.path, value.name);
        }
    }
    _keptRegistry = kept;
    if (asProgram)
        saveKeptRegistry();
}

RegFile Win32Process::registryFile(const std::string &key, RegFile::Form form) const {
    RegFile file;
    file.form = form;
    const auto add = [&file](const RegistryKey &k) {
        RegFileKey out{k.path, false, {}};
        for (const auto &[name, value] : k.values)
            out.values.push_back({name, value.first, value.second, false});
        file.keys.push_back(std::move(out));
    };
    const std::string top = lower(key);
    if (const auto it = _registry.find(top); it != _registry.end())
        add(it->second);
    const std::string below = top + "\\";
    for (auto it = _registry.lower_bound(below); it != _registry.end() && it->first.starts_with(below); ++it)
        add(it->second);
    return file;
}

Error Win32Process::keepRegistry(const std::filesystem::path &file) {
    std::error_code ec;
    if (std::filesystem::exists(file, ec)) {
        std::ifstream in(file, std::ios::binary);
        const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        RegFile kept;
        if (Error e = RegFile::read(bytes, kept))
            return Error::fail(file.string() + ": " + e.message);
        applyRegFile(kept, true);
    }
    _keptRegistry = file;
    return Error::success();
}

} // namespace reluva::x86
