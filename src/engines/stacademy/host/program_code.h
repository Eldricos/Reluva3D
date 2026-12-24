// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::stacademy {

/** A program's code in memory, searched for functions by their first bytes. */
class ProgramCode {
public:
    ProgramCode(x86::Cpu &cpu, uint32_t base, uint32_t size);
    /**
     * Where the bytes `pattern` writes in hex, "??" for any byte, are.
     * @return 0 if they're nowhere, or in more places than one.
     */
    uint32_t find(std::string_view pattern) const;

private:
    uint32_t _base;
    std::vector<uint8_t> _bytes;
};

/** Code of Reluva's written into the program's memory, a piece at a time. */
class CodeWriter {
public:
    CodeWriter &bytes(std::initializer_list<uint8_t> code);
    /** A copy of `count` bytes at `address`, whole instructions that don't depend on where they are. */
    CodeWriter &copy(x86::Cpu &cpu, uint32_t address, uint32_t count);
    CodeWriter &call(uint32_t address) { return relative({0xe8}, address); }
    CodeWriter &jump(uint32_t address) { return relative({0xe9}, address); }
    CodeWriter &jumpIfEqual(uint32_t address) { return relative({0x0f, 0x84}, address); }
    /** Its length so far, for branches within it. */
    uint32_t size() const { return uint32_t(_code.size()); }
    /** Writes it to memory of its own. @return Where, or 0 if there's no room. */
    uint32_t place(x86::Win32Process &process) const;

private:
    CodeWriter &relative(std::initializer_list<uint8_t> opcode, uint32_t address);

    std::vector<uint8_t> _code;
    std::vector<std::pair<uint32_t, uint32_t>> _targets; // where each distance goes, and what to
};

/** Makes the program's code at `from`, whose first instructions take `replaced` bytes, go to `to`. */
void divert(x86::Cpu &cpu, uint32_t from, uint32_t to, uint32_t replaced);

} // namespace reluva::stacademy
