// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/win32.h"

#include "common/fs.h"
#include "common/pe.h"
#include "common/text.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kDirectoryFlag = 0x80000000u;
constexpr uint32_t kResourceHeaderSize = 16;
constexpr uint32_t kResourceEntrySize = 8;

struct ResourceSection {
    Cpu &cpu;
    uint32_t base;
    uint32_t size;

    bool contains(uint32_t offset, uint32_t length) const { return offset <= size && length <= size - offset; }

    uint32_t find(uint32_t directory, uint32_t id, std::string_view name, bool first = false) const {
        if (!contains(directory, kResourceHeaderSize))
            return 0;
        const uint32_t header = base + directory;
        const uint32_t count = uint32_t(cpu.read16(header + 12)) + cpu.read16(header + 14);
        uint32_t offset = directory + kResourceHeaderSize;
        for (uint32_t index = 0; index < count && contains(offset, kResourceEntrySize); ++index) {
            const uint32_t key = cpu.read32(base + offset);
            const uint32_t value = cpu.read32(base + offset + 4);
            offset += kResourceEntrySize;
            if (first || (name.empty() && key == id))
                return value;
            const uint32_t stringAt = key & ~kDirectoryFlag;
            if (name.empty() || !(key & kDirectoryFlag) || !contains(stringAt, 2))
                continue;
            const uint16_t length = cpu.read16(base + stringAt);
            if (!contains(stringAt + 2, uint32_t(length) * 2))
                continue;
            std::vector<uint16_t> units(length);
            for (uint32_t i = 0; i < length; ++i)
                units[i] = cpu.read16(base + stringAt + 2 + 2 * i);
            if (text::equalsIgnoreCase(name, text::utf16leToUtf8(units.data(), units.size())))
                return value;
        }
        return 0;
    }
};

} // namespace

uint32_t Win32Process::findModuleResource(const Module &module, uint32_t type, uint32_t name) const {
    const uint32_t rva = module.image.resourceRva;
    const uint32_t size = module.image.resourceSize;
    if (!rva || rva > module.size || size > module.size - rva)
        return 0;
    const ResourceSection resources{_cpu, module.base + rva, size};
    const auto find = [&](uint32_t directory, uint32_t key) {
        return resources.find(directory, key, key < 0x10000 ? "" : text::windows1252ToUtf8(_cpu.string(key)));
    };
    const uint32_t typeDirectory = find(0, type);
    if (!(typeDirectory & kDirectoryFlag))
        return 0;
    const uint32_t nameDirectory = find(typeDirectory & ~kDirectoryFlag, name);
    if (!(nameDirectory & kDirectoryFlag))
        return 0;
    const uint32_t languageDirectory = nameDirectory & ~kDirectoryFlag;
    uint32_t leaf = resources.find(languageDirectory, 0x0409, "");
    if (!leaf)
        leaf = resources.find(languageDirectory, 0, "", true);
    if (!leaf || !resources.contains(leaf, kResourceHeaderSize))
        return 0;
    return resources.base + leaf;
}

std::pair<uint32_t, uint32_t> Win32Process::resourceData(const Module &module, uint32_t handle) const {
    const uint32_t sectionRva = module.image.resourceRva;
    const uint32_t size = module.image.resourceSize;
    if (!sectionRva || sectionRva > module.size || size > module.size - sectionRva)
        return {};
    const uint32_t base = module.base + sectionRva;
    if (handle < base || size < kResourceHeaderSize || handle - base > size - kResourceHeaderSize ||
        !_cpu.valid(handle, kResourceHeaderSize))
        return {};
    const uint32_t rva = _cpu.read32(handle);
    const uint32_t length = _cpu.read32(handle + 4);
    if (rva >= module.size || length > module.size - rva)
        return {};
    return {module.base + rva, length};
}

void Win32Process::addResourceStandIns() {
    const auto resourceModule = [this](uint32_t handle) { return moduleAt(handle ? handle : exeBase()); };
    stdcall("KERNEL32.dll", "FindResourceA", 3, [this, resourceModule](Cpu &c) {
        const Module *module = resourceModule(c.arg(0));
        const uint32_t resource = module ? findModuleResource(*module, c.arg(2), c.arg(1)) : 0u;
        if (!resource)
            _lastError = 1814; // ERROR_RESOURCE_NAME_NOT_FOUND
        return resource;
    });
    stdcall("KERNEL32.dll", "SizeofResource", 2, [this, resourceModule](Cpu &c) {
        const Module *module = resourceModule(c.arg(0));
        return module ? resourceData(*module, c.arg(1)).second : 0u;
    });
    stdcall("KERNEL32.dll", "LoadResource", 2, [this, resourceModule](Cpu &c) {
        const Module *module = resourceModule(c.arg(0));
        return module ? resourceData(*module, c.arg(1)).first : 0u;
    });
    stdcall("KERNEL32.dll", "LockResource", 1, [](Cpu &c) { return c.arg(0) && c.valid(c.arg(0), 1) ? c.arg(0) : 0u; });
    // PE resources remain mapped until the module is unloaded.
    stdcall("KERNEL32.dll", "FreeResource", 1, [](Cpu &) { return 0u; });
    stdcall("USER32.dll", "LoadStringA", 4, [this, resourceModule](Cpu &c) {
        const Module *module = resourceModule(c.arg(0));
        const uint32_t id = c.arg(1) & 0xffffu;
        if (!module || !c.arg(2) || int32_t(c.arg(3)) <= 0 || !c.writeString(c.arg(2), "", c.arg(3)))
            return 0u;
        const auto [address, length] = resourceData(*module, findModuleResource(*module, 6, id / 16 + 1));
        uint32_t offset = 0;
        for (uint32_t i = 0; length - offset >= 2; ++i) {
            const uint16_t characters = c.read16(address + offset);
            offset += 2;
            if (uint32_t(characters) * 2 > length - offset)
                break;
            if (i == (id & 15)) {
                std::string text;
                const uint32_t count = std::min<uint32_t>(characters, c.arg(3) - 1);
                for (uint32_t ch = 0; ch < count; ++ch)
                    text.push_back(char(reluva::text::toWindows1252(c.read16(address + offset + 2 * ch))));
                c.writeString(c.arg(2), text, c.arg(3));
                return count;
            }
            offset += uint32_t(characters) * 2;
        }
        return 0u;
    });
}

void Win32Process::addVersionStandIns() {
    const char *v = "VERSION.dll";
    // File versions, from the files' version resources. The size asked for
    // is twice the resource's: VerQueryValueA writes text values, converted
    // to ANSI, into the second half, as Windows NT does.
    auto versionInfo = [this](const std::string &windowsPath) {
        std::ifstream in(hostPath(windowsPath, false), std::ios::binary);
        const std::vector<uint8_t> file((std::istreambuf_iterator<char>(in)), {});
        PeImage pe;
        if (file.empty() || parsePe(file, pe))
            return std::vector<uint8_t>{};
        return findResource(pe, file, 16);
    };
    stdcall(v, "GetFileVersionInfoSizeA", 2, [versionInfo](Cpu &c) {
        if (c.arg(1))
            c.write32(c.arg(1), 0);
        return uint32_t(versionInfo(c.string(c.arg(0))).size() * 2);
    });
    stdcall(v, "GetFileVersionInfoA", 4, [versionInfo](Cpu &c) {
        const std::vector<uint8_t> info = versionInfo(c.string(c.arg(0)));
        if (info.empty() || !c.valid(c.arg(3), c.arg(2)))
            return 0u;
        std::memcpy(c.memory().data() + c.arg(3), info.data(), std::min<size_t>(info.size(), c.arg(2)));
        return 1u;
    });
    // VerQueryValueA(block, path, value**, length*): the tree's nodes are
    // length, value length, type (1 text), a UTF-16 key, the value and the
    // children, each 4-byte aligned.
    stdcall(v, "VerQueryValueA", 4, [](Cpu &c) {
        const uint32_t block = c.arg(0);
        std::string path = c.string(c.arg(1));
        std::vector<std::string> want;
        for (size_t at = 0; at < path.size();) {
            const size_t slash = path.find('\\', at);
            const size_t end = slash == std::string::npos ? path.size() : slash;
            if (end > at)
                want.push_back(fs::toLower(path.substr(at, end - at)));
            at = end + 1;
        }
        auto align = [](uint32_t v) { return (v + 3) & ~3u; };
        auto key = [&](uint32_t node, uint32_t &end) {
            std::string k;
            uint32_t p = node + 6;
            for (uint16_t ch; (ch = c.read16(p)) != 0; p += 2)
                k.push_back(char(ch < 128 ? ch : '?'));
            end = align(p + 2);
            return fs::toLower(k);
        };
        uint32_t node = block;
        uint32_t valueAt = 0;
        key(node, valueAt);
        for (const std::string &part : want) {
            const uint32_t length = c.read16(node);
            const uint32_t valueBytes = c.read16(node + 2) * (c.read16(node + 4) == 1 ? 2u : 1u);
            uint32_t child = align(valueAt + valueBytes);
            uint32_t found = 0;
            while (child < node + length && c.read16(child)) {
                uint32_t childValue = 0;
                if (key(child, childValue) == part) {
                    found = child;
                    valueAt = childValue;
                    break;
                }
                child = align(child + c.read16(child));
            }
            if (!found)
                return 0u;
            node = found;
        }
        const uint32_t valueLength = c.read16(node + 2);
        if (c.read16(node + 4) == 1) {
            // Text: converted into the second half of the block.
            const uint32_t to = block + c.read16(block) + (node - block);
            uint32_t n = 0;
            for (uint16_t ch; n + 1 < valueLength * 2 && (ch = c.read16(valueAt + 2 * n)) != 0; ++n)
                c.write8(to + n, uint8_t(ch < 256 ? ch : '?'));
            c.write8(to + n, 0);
            c.write32(c.arg(2), to);
            c.write32(c.arg(3), n + 1);
        } else {
            c.write32(c.arg(2), valueAt);
            c.write32(c.arg(3), valueLength);
        }
        return valueLength ? 1u : 0u;
    });
}

} // namespace reluva::x86
