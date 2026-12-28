// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/win32.h"

#include "common/resource_text.h"

#include "common/text.h"

#include <algorithm>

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
        if (key < 0x10000)
            return resources.find(directory, key, "");
        const std::string text = _cpu.string(key);
        if (text.size() > 1 && text[0] == '#') // "#258" is the number 258
            return resources.find(directory, uint32_t(std::strtoul(text.c_str() + 1, nullptr, 10)), "");
        return resources.find(directory, key, textToUtf8(text));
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

std::pair<uint32_t, uint32_t> Win32Process::resource(uint32_t module, uint32_t type, uint32_t name) const {
    const Module *m = moduleAt(module ? module : exeBase());
    return m ? resourceData(*m, findModuleResource(*m, type, name)) : std::pair<uint32_t, uint32_t>{};
}

std::pair<uint32_t, uint32_t> Win32Process::resource(uint32_t handle) const {
    for (const auto &m : _modules)
        if (handle >= m->base && handle - m->base < m->size)
            return resourceData(*m, handle);
    return {};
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
        if (!module || !c.arg(2) || int32_t(c.arg(3)) <= 0 || !c.writeString(c.arg(2), "", c.arg(3)))
            return 0u;
        const std::optional<std::string> text = moduleString(*module, c.arg(1) & 0xffffu);
        if (!text || text->empty())
            return 0u;
        const auto count = uint32_t(std::min<size_t>(text->size(), c.arg(3) - 1));
        c.writeString(c.arg(2), text->substr(0, count), c.arg(3));
        return count;
    });
}

std::optional<std::string> Win32Process::moduleString(const Module &module, uint32_t id) const {
    const auto [address, length] = resourceData(module, findModuleResource(module, 6, id / 16 + 1));
    uint32_t offset = 0;
    for (uint32_t i = 0; length - offset >= 2; ++i) {
        const uint16_t characters = _cpu.read16(address + offset);
        offset += 2;
        if (uint32_t(characters) * 2 > length - offset)
            break;
        if (i == (id & 15)) {
            std::string text;
            for (uint32_t ch = 0; ch < characters; ++ch)
                text.push_back(char(text::codePageByte(codePage, _cpu.read16(address + offset + 2 * ch))));
            return text;
        }
        offset += uint32_t(characters) * 2;
    }
    return std::nullopt;
}

std::optional<std::string> Win32Process::programDialogCaption(uint32_t id) const {
    const Module *module = moduleAt(exeBase());
    if (!module)
        return std::nullopt;
    const auto [address, length] = resourceData(*module, findModuleResource(*module, 5, id));
    if (!length)
        return std::nullopt;
    std::vector<uint8_t> dialog(length);
    for (uint32_t i = 0; i < length; ++i)
        dialog[i] = _cpu.read8(address + i);
    std::vector<std::string> text;
    if (readDialogText(dialog, text) || text.empty())
        return std::nullopt;
    return text::toCodePage(text.front(), codePage);
}

std::optional<std::string> Win32Process::programString(uint32_t id) const {
    const Module *module = moduleAt(exeBase());
    return module ? moduleString(*module, id) : std::nullopt;
}

} // namespace reluva::x86
