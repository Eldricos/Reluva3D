// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"

#include <array>
#include <cstdint>

namespace reluva::x86 {

/**
 * The x87 unit for Cpu16: Cpu's own, run an instruction at a time by a
 * small Cpu that does nothing else, its operand passed through a buffer.
 */
class Coprocessor {
public:
    /** Reset, as FNINIT leaves it but at Windows' 53-bit precision. */
    Coprocessor();

    /** What an instruction does with its operand in memory. */
    struct Access {
        uint32_t size = 0; // in bytes; 0: no such instruction
        bool writes = false;
    };
    /** For the opcode (0xd8 to 0xdf) and ModRM's middle field, with 16-bit operands or 32-bit ones. */
    static Access access(uint8_t opcode, int reg, int operandSize);

    /** Runs one with no operand in memory; `ax` is what FNSTSW AX gives, if it's that. */
    Error run(uint8_t opcode, uint8_t modrm, uint16_t &ax);
    /** Runs one on `operand`, whose size and direction are access()'s. */
    Error runOnMemory(uint8_t opcode, int reg, int operandSize, uint8_t *operand);

    /** Its registers, saved or loaded. */
    void sync(SavedState &s) { Cpu::sync(s, _cpu.fpu); }

private:
    Error execute(uint8_t opcode, uint8_t modrm);

    Cpu _cpu;
    std::array<bool, 8 * 256> _assembled{}; // which instructions are in its memory
};

} // namespace reluva::x86
