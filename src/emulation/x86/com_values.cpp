// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/com_values.h"

#include <algorithm>
#include <cstring>

namespace reluva::x86 {

void put32(Cpu &c, uint32_t at, uint32_t value) {
    if (at && c.valid(at, 4))
        c.write32(at, value);
}

void put64(Cpu &c, uint32_t at, int64_t value) {
    if (!at || !c.valid(at, 8))
        return;
    c.write32(at, uint32_t(uint64_t(value)));
    c.write32(at + 4, uint32_t(uint64_t(value) >> 32));
}

int64_t get64(Cpu &c, uint32_t at) {
    return c.valid(at, 8) ? int64_t(uint64_t(c.read32(at)) | uint64_t(c.read32(at + 4)) << 32) : 0;
}

void putDouble(Cpu &c, uint32_t at, double value) {
    int64_t bits;
    std::memcpy(&bits, &value, 8);
    put64(c, at, bits);
}

double getDouble(Cpu &c, uint32_t at) {
    const int64_t bits = get64(c, at);
    double value;
    std::memcpy(&value, &bits, 8);
    return value;
}

std::string readWide(Cpu &c, uint32_t at, uint32_t longest) {
    std::string out;
    for (; at && longest && c.valid(at, 2); --longest, at += 2) {
        const uint16_t ch = c.read16(at);
        if (!ch)
            break;
        out += ch < 0x80 ? char(ch) : '?';
    }
    return out;
}

bool writeWide(Cpu &c, uint32_t at, const std::string &text, uint32_t room) {
    if (!at || !room || !c.valid(at, room * 2))
        return false;
    const size_t n = std::min<size_t>(text.size(), room - 1);
    for (size_t i = 0; i < n; ++i)
        c.write16(at + uint32_t(2 * i), uint8_t(text[i]));
    c.write16(at + uint32_t(2 * n), 0);
    return n == text.size();
}

int64_t arg64(Cpu &c, int index) {
    return int64_t(uint64_t(c.arg(index)) | uint64_t(c.arg(index + 1)) << 32);
}

double argDouble(Cpu &c, int index) {
    const int64_t bits = arg64(c, index);
    double value;
    std::memcpy(&value, &bits, 8);
    return value;
}

} // namespace reluva::x86
