// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/host/program_code.h"

#include <algorithm>
#include <charconv>

namespace reluva::stacademy {

ProgramCode::ProgramCode(x86::Cpu &cpu, uint32_t base, uint32_t size) : _base(base), _bytes(size) {
    for (uint32_t i = 0; i < size; ++i)
        _bytes[i] = cpu.read8(base + i);
}

uint32_t ProgramCode::find(std::string_view pattern) const {
    constexpr int kAny = -1;
    std::vector<int> wanted;
    for (size_t i = 0; i + 2 <= pattern.size(); i += 3) {
        int value = kAny;
        if (pattern[i] != '?')
            std::from_chars(pattern.data() + i, pattern.data() + i + 2, value, 16);
        wanted.push_back(value);
    }
    const auto same = [](uint8_t have, int want) { return want == kAny || have == want; };
    const auto first = std::search(_bytes.begin(), _bytes.end(), wanted.begin(), wanted.end(), same);
    if (first == _bytes.end() ||
        std::search(first + 1, _bytes.end(), wanted.begin(), wanted.end(), same) != _bytes.end())
        return 0;
    return _base + uint32_t(first - _bytes.begin());
}

CodeWriter &CodeWriter::bytes(std::initializer_list<uint8_t> code) {
    _code.insert(_code.end(), code);
    return *this;
}

CodeWriter &CodeWriter::copy(x86::Cpu &cpu, uint32_t address, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i)
        _code.push_back(cpu.read8(address + i));
    return *this;
}

CodeWriter &CodeWriter::relative(std::initializer_list<uint8_t> opcode, uint32_t address) {
    bytes(opcode);
    _targets.emplace_back(size(), address);
    return bytes({0, 0, 0, 0});
}

uint32_t CodeWriter::place(x86::Win32Process &process) const {
    const uint32_t at = process.memory().alloc(size());
    if (!at)
        return 0;
    x86::Cpu &cpu = process.cpu();
    for (uint32_t i = 0; i < size(); ++i)
        cpu.write8(at + i, _code[i]);
    for (const auto &[offset, target] : _targets)
        cpu.write32(at + offset, target - (at + offset + 4));
    return at;
}

void divert(x86::Cpu &cpu, uint32_t from, uint32_t to, uint32_t replaced) {
    constexpr uint32_t kJump = 5;
    cpu.write8(from, 0xe9);
    cpu.write32(from + 1, to - (from + kJump));
    for (uint32_t i = kJump; i < replaced; ++i)
        cpu.write8(from + i, 0x90);
}

} // namespace reluva::stacademy
