// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

#if defined(_WIN64) && (defined(_M_X64) || defined(__x86_64__))
#define RELUVA_JIT_WINDOWS 1
#elif defined(__linux__) && defined(__x86_64__)
#define RELUVA_JIT_LINUX 1
#endif

namespace reluva::x86 {

// The code: what usually runs, the blocks' other versions, what seldom runs.
constexpr size_t kUsualSize = size_t(24) << 20;
constexpr size_t kOtherSize = size_t(16) << 20;
constexpr size_t kBufferSize = size_t(64) << 20;
constexpr size_t kDataSize = size_t(24) << 20; // after it
constexpr size_t kFirstData = 16;              // (0 is no link)

/** The host's registers, by their numbers in its instructions. */
enum HostReg : int {
    kRax = 0,
    kRcx = 1,
    kRdx = 2,
    kRbx = 3,
    kRbp = 5,
    kRsi = 6,
    kRdi = 7,
    kR8 = 8,
    kR9 = 9,
    kR10 = 10,
    kR11 = 11,
    kR12 = 12,
    kR13 = 13,
    kR14 = 14,
    kR15 = 15,
};

// Where a function called from the made code takes its arguments.
#if defined(RELUVA_JIT_WINDOWS)
constexpr int kFirstArg = kRcx;
constexpr int kSecondArg = kRdx;
constexpr int kThirdArg = kR8;
#else
constexpr int kFirstArg = kRdi;
constexpr int kSecondArg = kRsi;
constexpr int kThirdArg = kRdx;
#endif

/**
 * Writes x86-64 code at `at`. In all the made code rbx points into the Cpu
 * (Jit::Layout::base), r12 to its memory and r13 to its pages' marks; r11 is taken by
 * far calls.
 */
struct Emitter {
    uint8_t *at;

    /** An operand in memory: [base + index * 2^scale + disp]; no base, or no index, if -1. */
    struct Mem {
        int base;
        int32_t disp = 0;
        int index = -1;
        int scale = 0;
    };

    void bytes(const uint8_t *b, size_t n) {
        std::memcpy(at, b, n);
        at += n;
    }
    template<size_t N>
    void bytes(const uint8_t (&b)[N]) {
        bytes(b, N);
    }
    void u8(uint8_t v) { *at++ = v; }
    void u32(uint32_t v) {
        std::memcpy(at, &v, 4);
        at += 4;
    }
    void u64(uint64_t v) {
        std::memcpy(at, &v, 8);
        at += 8;
    }
    /**
     * An instruction on two registers: `prefix` (0x66, 0xf2, 0xf3; 0 for
     * none), REX where it's needed, `op`, and ModRM of `reg` and `rm`.
     * @param bytes Whether they're the low bytes of general registers.
     */
    void ins(uint8_t prefix, std::initializer_list<uint8_t> op, int reg, int rm, bool wide = false,
             bool bytes = false) {
        begin(prefix, op, reg, rm, -1, wide, bytes && ((reg & 15) > 3 || rm > 3));
        u8(uint8_t(0xc0 | (reg & 7) << 3 | (rm & 7)));
    }
    /** The same with one in memory (`bytes`: of `reg`). */
    void ins(uint8_t prefix, std::initializer_list<uint8_t> op, int reg, const Mem &m, bool wide = false,
             bool bytes = false) {
        begin(prefix, op, reg, m.base < 0 ? 0 : m.base, m.index, wide, bytes && reg > 3);
        const int r = (reg & 7) << 3;
        if (m.base < 0) { // (an index is given: a fixed address is in a register)
            u8(uint8_t(0x04 | r)), u8(uint8_t(m.scale << 6 | (m.index & 7) << 3 | 5)), u32(uint32_t(m.disp));
            return;
        }
        const int mod = m.disp == 0 && (m.base & 7) != 5 ? 0x00 : m.disp == int8_t(m.disp) ? 0x40 : 0x80;
        if (m.index >= 0 || (m.base & 7) == 4)
            u8(uint8_t(mod | r | 4)), u8(uint8_t(m.scale << 6 | (m.index < 0 ? 4 : m.index & 7) << 3 | (m.base & 7)));
        else
            u8(uint8_t(mod | r | (m.base & 7)));
        if (mod == 0x40)
            u8(uint8_t(m.disp));
        else if (mod == 0x80)
            u32(uint32_t(m.disp));
    }
    void mov(int to, int from) {
        if (to != from)
            ins(0, {0x8b}, to, from);
    }
    void movImm(int to, uint32_t v) {
        if (to > 7)
            u8(0x41);
        u8(uint8_t(0xb8 | (to & 7))), u32(v);
    }
    /** An instruction on a general register and what's at `address`, near the code: `after` bytes of immediate follow. */
    void relative(std::initializer_list<uint8_t> op, int reg, const void *address, bool wide = false, int after = 0) {
        begin(0, op, reg, 0, -1, wide, false);
        u8(uint8_t((reg & 7) << 3 | 5));
        const intptr_t rel = static_cast<const uint8_t *>(address) - (at + 4 + after);
        u32(uint32_t(int32_t(rel)));
    }
    /** A jump to `target`, in the made code. */
    void jumpTo(const uint8_t *target) {
        u8(0xe9);
        patch(rel32(), target);
    }
    /** A rel32 jump or call's offset, written later. */
    uint8_t *rel32() {
        uint8_t *p = at;
        u32(0);
        return p;
    }
    /** Jumps on the host's condition `cc` (0x0 to 0xf), to be told where by patch(). */
    uint8_t *jump(uint8_t cc) {
        u8(0x0f), u8(uint8_t(0x80 | cc));
        return rel32();
    }
    static void patch(uint8_t *field, const uint8_t *target) {
        const int32_t rel = int32_t(target - (field + 4));
        std::memcpy(field, &rel, 4);
    }
    void call(const void *fn) {
        const intptr_t rel = intptr_t(reinterpret_cast<uintptr_t>(fn)) - intptr_t(reinterpret_cast<uintptr_t>(at + 5));
        if (rel >= INT32_MIN && rel <= INT32_MAX) {
            u8(0xe8), u32(uint32_t(int32_t(rel)));
        } else {
            u8(0x49), u8(0xbb), u64(reinterpret_cast<uint64_t>(fn)); // mov r11, fn
            u8(0x41), u8(0xff), u8(0xd3);                            // call r11
        }
    }

    /** reg <- an address. */
    void movAddress(int reg, const void *value) {
        u8(uint8_t(0x48 | (reg > 7 ? 1 : 0))), u8(uint8_t(0xb8 | (reg & 7))), u64(reinterpret_cast<uint64_t>(value));
    }

private:
    void begin(uint8_t prefix, std::initializer_list<uint8_t> op, int reg, int base, int index, bool wide, bool rex) {
        if (prefix)
            u8(prefix);
        const int bits = (wide ? 8 : 0) | (reg > 7 ? 4 : 0) | (index > 7 ? 2 : 0) | (base > 7 ? 1 : 0);
        if (bits || rex)
            u8(uint8_t(0x40 | bits));
        for (uint8_t b : op)
            u8(b);
    }
};

} // namespace reluva::x86
