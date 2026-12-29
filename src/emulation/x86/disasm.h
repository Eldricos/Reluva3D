// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace reluva::x86 {

/**
 * The first processors an instruction ran on, as a program checks for
 * them: by CPUID's feature bits from the Pentium on.
 */
enum class InstructionSet : uint8_t {
    k386,
    k486,        // BSWAP, XADD, CMPXCHG, INVD, WBINVD, INVLPG
    kPentium,    // CPUID, RDTSC, RDMSR, WRMSR, CMPXCHG8B
    kPentiumPro, // CMOVcc, FCMOVcc, FCOMI, the NOPs with operands, UD2, RDPMC, SYSENTER
                 // (the Pentium II's, but in its family)
    kMmx,
    kMmxExt,   // SSE's new MMX-register instructions, prefetches and SFENCE, which AMD's Athlon also has
    k3dNow,    // AMD's
    k3dNowExt, // the Athlon's additions to it
    kFxsr,     // FXSAVE and FXRSTOR
    kSse,
    kSse2,
    kSse3,
};

/** Its name: "386", "MMX", "SSE2". */
const char *instructionSetName(InstructionSet set);

/**
 * One instruction of x86 code, in Intel syntax as capstone writes
 * it: a lower-case mnemonic ("rep movsd", "lock add") and its operands
 * ("dword ptr [ebp - 8], eax", "0x10").
 */
struct Instruction {
    uint32_t address = 0;
    int size = 0;       // in bytes; 1 for one that isn't valid
    bool valid = false; // false: not an instruction (shown as "db")
    std::string mnemonic;
    std::string operands;
    bool hasTarget = false; // a direct call, jmp, jcc, loop or jecxz:
    uint32_t target = 0;    // where it goes
    InstructionSet set = InstructionSet::k386;
};

/**
 * The instruction at `code` (`size` bytes available), as if at `address`:
 * 32-bit protected-mode code (operand and address size 32, unless prefixed
 * 0x66 or 0x67). Covers the one-byte opcodes, the 0x0F map's general
 * instructions (jcc, setcc, cmovcc, movzx/movsx, imul, bt*, shld/shrd,
 * bsf/bsr, the system ones), the x87 FPU and the string instructions with
 * their prefixes, MMX and its extensions, 3DNow! and its extensions, and
 * SSE to SSE3; not SSSE3 or later (those are invalid).
 * @param bits 16 for 16-bit code, which the two prefixes make 32: jumps
 *     then stay in the 64 KB `address` is in.
 */
Instruction disassemble(const uint8_t *code, size_t size, uint32_t address, int bits = 32);

} // namespace reluva::x86
