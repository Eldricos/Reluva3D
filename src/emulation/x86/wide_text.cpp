// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wide_text.h"

#include "common/text.h"

#include <algorithm>

namespace reluva::x86 {

std::string wideString(const Cpu &cpu, uint32_t address, size_t max) {
    std::string out;
    for (uint32_t at = address; out.size() < max && cpu.valid(at, 2); at += 2) {
        const uint16_t unit = cpu.read16(at);
        if (!unit)
            break;
        out.push_back(char(text::toWindows1252(unit)));
    }
    return out;
}

bool writeWide(Cpu &cpu, uint32_t address, std::string_view text, uint32_t size) {
    const uint32_t count = uint32_t(std::min<size_t>(text.size(), size ? size - 1 : 0));
    if (!size || !cpu.valid(address, 2 * (count + 1)))
        return false;
    for (uint32_t i = 0; i < count; ++i)
        cpu.write16(address + 2 * i, text::fromWindows1252(uint8_t(text[i])));
    cpu.write16(address + 2 * count, 0);
    return true;
}

Scratch::~Scratch() {
    for (const uint32_t block : _blocks)
        _process.memory().free(block);
}

uint32_t Scratch::block(uint32_t size) {
    const uint32_t address = _process.memory().alloc(std::max(size, 1u));
    if (address) {
        _blocks.push_back(address);
        for (uint32_t i = 0; i < size; ++i)
            _process.cpu().write8(address + i, 0);
    }
    return address;
}

uint32_t Scratch::text(std::string_view s) {
    const uint32_t address = block(uint32_t(s.size() + 1));
    if (address)
        _process.cpu().writeString(address, s, uint32_t(s.size() + 1));
    return address;
}

} // namespace reluva::x86
