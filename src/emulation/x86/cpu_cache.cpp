// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The decoded-instruction cache. Each instruction's address has an entry,
// direct-mapped, made the first time it runs: its operands decoded once
// (the ModRM operand as base, index, scale and displacement; the
// immediate), and a handler that runs it, in blocks that run straight
// through. The instructions programs run most (moves, the ALU operations,
// pushes and pops, jumps, calls and returns, LEA, MOVZX/MOVSX, shifts,
// SETcc, the x87 unit's commonest) have handlers of their own; the rest,
// and those with prefixes other than FS, run from their bytes as the
// interpreter runs them (Cpu::execute), without ending their block unless
// they may go elsewhere or change what the block takes as fixed
// (goesStraightOn). A block
// keeps its instructions' bytes and is remade when they've changed,
// however they were written (a program's loader copying code with a
// native memcpy, say).

#include "emulation/x86/cpu.h"
#include "emulation/x86/disasm.h"
#include "emulation/x86/jit.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <utility>

#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <xmmintrin.h>
#define RELUVA_PREFETCH(p) _mm_prefetch(reinterpret_cast<const char *>(p), _MM_HINT_T0)
#elif defined(__GNUC__)
#define RELUVA_PREFETCH(p) __builtin_prefetch(p)
#else
#define RELUVA_PREFETCH(p) ((void)(p))
#endif

namespace reluva::x86 {

// PF for each low byte of a result: set when its bits set are even.
struct ParityTable {
    uint8_t flag[256];
    constexpr ParityTable() : flag{} {
        for (int i = 0; i < 256; ++i) {
            int bits = 0;
            for (int v = i; v; v >>= 1)
                bits += v & 1;
            flag[i] = bits % 2 ? 0 : uint8_t(Cpu::PF);
        }
    }
};
constexpr ParityTable kParity;

struct CachedOps {
    using Cached = Cpu::Cached;

    RELUVA_FORCE_INLINE static uint32_t address(const Cpu &c, const Cached &e) {
        uint32_t a = e.disp;
        if (e.base >= 0)
            a += c.reg[size_t(e.base)];
        if (e.index >= 0)
            a += c.reg[size_t(e.index)] << e.scale;
        return e.fs ? a + c.fsBase : a;
    }
    template<int S>
    RELUVA_FORCE_INLINE static uint32_t getReg(const Cpu &c, int r) {
        return S == 4 ? c.reg[size_t(r)] : c.readReg(S, r);
    }
    template<int S>
    RELUVA_FORCE_INLINE static void setReg(Cpu &c, int r, uint32_t v) {
        if (S == 4)
            c.reg[size_t(r)] = v;
        else
            c.writeReg(S, r, v);
    }
    template<int S>
    RELUVA_FORCE_INLINE static uint32_t getRm(Cpu &c, const Cached &e) {
        return e.mem ? c.load(address(c, e), S) : getReg<S>(c, e.rm);
    }
    template<int S>
    RELUVA_FORCE_INLINE static void setRm(Cpu &c, const Cached &e, uint32_t v) {
        if (e.mem)
            c.store(address(c, e), v, S);
        else
            setReg<S>(c, e.rm, v);
    }
    RELUVA_FORCE_INLINE static void next(Cpu &c, const Cached &e) { c.eip += e.length; }

    static void legacy(Cpu &c, const Cached &e) {
        if (c._tally) [[unlikely]]
            c.countFromBytes(e.ends);
        c.execute();
    }

    // A function replaced (Cpu::replaceFunction), counted as one
    // instruction; else its first instruction, from its bytes.
    static void replaced(Cpu &c, const Cached &e) {
        if (!c.runReplaced())
            legacy(c, e);
    }

    // An MMX, SSE or 3DNow! instruction (Cpu::simd), its prefixes and
    // operands decoded once: `sub` the opcode, `imm` what kSimd* say.
    static void simd(Cpu &c, const Cached &e) {
        Cpu::Decoded &d = c._d;
        d = Cpu::Decoded{};
        d.opSize16 = (e.imm & kSimd66) != 0;
        d.rep = (e.imm & kSimdF3) != 0;
        d.repne = (e.imm & kSimdF2) != 0;
        d.segment = e.fs ? c.fsBase : 0; // MASKMOVQ's, through EDI
        if (e.imm & kSimdModrm) {
            d.hasModrm = true;
            d.mod = e.mem ? 0 : 3;
            d.regField = e.reg;
            d.rm = e.rm;
            d.memoryOperand = e.mem;
            if (e.mem)
                d.address = address(c, e);
        }
        // To its immediate, if it has one, which it fetches as ever.
        c.eip += e.length - (e.imm & kSimdImm ? 1 : 0);
        c.simd(e.sub);
    }
    // The commonest of them, with handlers of their own: MMX's moves, logic
    // and wrapping adds and subtracts, and SSE's and SSE2's moves and
    // logic. What's out of the ordinary (a processor without the
    // instruction, an operand not 16-aligned) goes to simd(), which faults
    // as the interpreter does. They read and write in the interpreter's
    // order, so a fault leaves what it does.
    template<int Bits, bool Subtract>
    static uint64_t wrapLanes(uint64_t a, uint64_t b) {
        constexpr uint64_t kM = (uint64_t(1) << Bits) - 1;
        uint64_t r = 0;
        for (int i = 0; i < 64; i += Bits)
            r |= (((a >> i) + (Subtract ? 0 - (b >> i) : b >> i)) & kM) << i;
        return r;
    }
    // 0f 6e, 6f, the logic and the wrapping adds and subtracts: mm, r/m.
    template<uint8_t Op>
    static void mmxToReg(Cpu &c, const Cached &e) {
        c.fpu.top = 0;
        c.fpu.tags = 0;
        const uint64_t d = c.mmRead(e.reg);
        uint64_t s;
        if constexpr (Op == 0x6e)
            s = e.mem ? c.load(address(c, e), 4) : c.reg[e.rm];
        else
            s = e.mem ? c.loadQword(address(c, e)) : c.mmRead(e.rm);
        uint64_t r;
        if constexpr (Op == 0x6e || Op == 0x6f)
            r = s;
        else if constexpr (Op == 0xdb)
            r = d & s;
        else if constexpr (Op == 0xdf)
            r = ~d & s;
        else if constexpr (Op == 0xeb)
            r = d | s;
        else if constexpr (Op == 0xef)
            r = d ^ s;
        else // F8-FA PSUBB/W/D, FC-FE PADDB/W/D
            r = wrapLanes < 8 << (Op & 3), Op<0xfc>(d, s);
        c.mmWrite(e.reg, r);
        next(c, e);
    }
    // 0f 7e, 7f: r/m, mm.
    template<uint8_t Op>
    static void mmxFromReg(Cpu &c, const Cached &e) {
        c.fpu.top = 0;
        c.fpu.tags = 0;
        const uint64_t d = c.mmRead(e.reg);
        if (Op == 0x7e && e.mem)
            c.store(address(c, e), uint32_t(d), 4);
        else if (Op == 0x7e)
            c.reg[e.rm] = uint32_t(d);
        else if (e.mem)
            c.storeQword(address(c, e), d);
        else
            c.mmWrite(e.rm, d);
        next(c, e);
    }
    // MOVUPS, MOVAPS, MOVDQU, MOVDQA and their doubles' xmm, xmm/m128, and
    // the logic on them (0f 54-57, 66 0f ef): Op the opcode, Sse2 for the
    // forms of SSE2's.
    template<uint8_t Op, bool Sse2, bool Aligned>
    static void xmmToReg(Cpu &c, const Cached &e) {
        if (!(Sse2 ? c.runsSse2() : c.runsSse())) [[unlikely]]
            return simd(c, e);
        std::array<uint32_t, 4> s;
        if (e.mem) {
            const uint32_t a = address(c, e);
            if (Aligned && (a & 15)) [[unlikely]]
                return simd(c, e);
            s = c.loadXmm(a);
        } else {
            s = c.sse.xmm[e.rm];
        }
        std::array<uint32_t, 4> &d = c.sse.xmm[e.reg];
        for (size_t i = 0; i < 4; ++i)
            d[i] = Op == 0x54                 ? d[i] & s[i]
                   : Op == 0x55               ? ~d[i] & s[i]
                   : Op == 0x56               ? d[i] | s[i]
                   : Op == 0x57 || Op == 0xef ? d[i] ^ s[i]
                                              : s[i];
        next(c, e);
    }
    // The same moves the other way: xmm/m128, xmm.
    template<bool Sse2, bool Aligned>
    static void xmmFromReg(Cpu &c, const Cached &e) {
        if (!(Sse2 ? c.runsSse2() : c.runsSse())) [[unlikely]]
            return simd(c, e);
        if (!e.mem) {
            c.sse.xmm[e.rm] = c.sse.xmm[e.reg];
        } else {
            const uint32_t a = address(c, e);
            if (Aligned && (a & 15)) [[unlikely]]
                return simd(c, e);
            c.storeXmm(a, c.sse.xmm[e.reg]);
        }
        next(c, e);
    }
    // MOVSS xmm, xmm/m32 and xmm/m32, xmm.
    template<bool Store>
    static void movss(Cpu &c, const Cached &e) {
        if (!c.runsSse()) [[unlikely]]
            return simd(c, e);
        std::array<uint32_t, 4> &d = c.sse.xmm[e.reg];
        if (Store && e.mem)
            c.store(address(c, e), d[0], 4);
        else if (Store)
            c.sse.xmm[e.rm][0] = d[0];
        else if (e.mem)
            d = {c.load(address(c, e), 4), 0, 0, 0};
        else
            d[0] = c.sse.xmm[e.rm][0];
        next(c, e);
    }

    // Fills `o` for an instruction of simd's family the Jit makes; false
    // for the others (or all SSE's arithmetic, if `exact`: Cpu::exactSimd).
    static bool simdOp(Jit::Op &o, const Cpu::Cached &e, bool exact);
    static constexpr uint32_t kSimd66 = 1;
    static constexpr uint32_t kSimdF3 = 2;
    static constexpr uint32_t kSimdF2 = 4;
    static constexpr uint32_t kSimdModrm = 8;
    static constexpr uint32_t kSimdImm = 16;

    // Cpu::alu and Cpu::condition, for one operation each.
    template<int Op, int S>
    RELUVA_FORCE_INLINE static uint32_t alu(Cpu &c, uint32_t a, uint32_t b) {
        constexpr uint32_t kM = S == 4 ? 0xffffffffu : S == 2 ? 0xffffu : 0xffu;
        constexpr uint32_t kSign = S == 4 ? 0x80000000u : S == 2 ? 0x8000u : 0x80u;
        a &= kM;
        b &= kM;
        uint32_t r = 0;
        uint32_t flags = c.eflags & ~(Cpu::CF | Cpu::OF | Cpu::AF | Cpu::ZF | Cpu::SF | Cpu::PF);
        if constexpr (Op == 0 || Op == 2) { // ADD, ADC
            const uint64_t wide = uint64_t(a) + b + (Op == 2 ? (c.eflags & Cpu::CF) : 0);
            r = uint32_t(wide) & kM;
            if (wide > kM)
                flags |= Cpu::CF;
            if ((a ^ r) & (b ^ r) & kSign)
                flags |= Cpu::OF;
            flags |= (a ^ b ^ r) & Cpu::AF;
        } else if constexpr (Op == 3 || Op == 5 || Op == 7) { // SBB, SUB, CMP
            const uint64_t subtrahend = uint64_t(b) + (Op == 3 ? (c.eflags & Cpu::CF) : 0);
            r = uint32_t(uint64_t(a) - subtrahend) & kM;
            if (uint64_t(a) < subtrahend)
                flags |= Cpu::CF;
            if ((a ^ b) & (a ^ r) & kSign)
                flags |= Cpu::OF;
            flags |= (a ^ b ^ r) & Cpu::AF;
        } else if constexpr (Op == 1) {
            r = a | b;
        } else if constexpr (Op == 4) {
            r = a & b;
        } else {
            r = a ^ b;
        }
        c.eflags = flags | logicFlags<S>(r);
        return r;
    }
    template<int S>
    RELUVA_FORCE_INLINE static uint32_t logicFlags(uint32_t r) { // ZF, SF and PF of a result
        constexpr uint32_t kSign = S == 4 ? 0x80000000u : S == 2 ? 0x8000u : 0x80u;
        return (r ? 0 : Cpu::ZF) | (r & kSign ? Cpu::SF : 0) | kParity.flag[r & 0xff];
    }
    template<int S>
    RELUVA_FORCE_INLINE static void test(Cpu &c, uint32_t r) {
        constexpr uint32_t kM = S == 4 ? 0xffffffffu : S == 2 ? 0xffffu : 0xffu;
        c.eflags = (c.eflags & ~(Cpu::CF | Cpu::OF | Cpu::AF | Cpu::ZF | Cpu::SF | Cpu::PF)) | logicFlags<S>(r & kM);
    }
    template<int Cc>
    RELUVA_FORCE_INLINE static bool condition(const Cpu &c) {
        const uint32_t f = c.eflags;
        bool r;
        if constexpr (Cc >> 1 == 0)
            r = f & Cpu::OF;
        else if constexpr (Cc >> 1 == 1)
            r = f & Cpu::CF;
        else if constexpr (Cc >> 1 == 2)
            r = f & Cpu::ZF;
        else if constexpr (Cc >> 1 == 3)
            r = f & (Cpu::CF | Cpu::ZF);
        else if constexpr (Cc >> 1 == 4)
            r = f & Cpu::SF;
        else if constexpr (Cc >> 1 == 5)
            r = f & Cpu::PF;
        else if constexpr (Cc >> 1 == 6)
            r = bool(f & Cpu::SF) != bool(f & Cpu::OF);
        else
            r = (f & Cpu::ZF) || bool(f & Cpu::SF) != bool(f & Cpu::OF);
        return (Cc & 1) ? !r : r;
    }

    // The ALU operations (Op: ADD, OR, ADC, SBB, AND, SUB, XOR, CMP).
    template<int Op, int S>
    static void aluRmReg(Cpu &c, const Cached &e) {
        next(c, e);
        if (e.mem) {
            const uint32_t a = address(c, e);
            const uint32_t r = alu<Op, S>(c, c.load(a, S), getReg<S>(c, e.reg));
            if (Op != 7)
                c.store(a, r, S);
        } else {
            const uint32_t r = alu<Op, S>(c, getReg<S>(c, e.rm), getReg<S>(c, e.reg));
            if (Op != 7)
                setReg<S>(c, e.rm, r);
        }
    }
    template<int Op, int S>
    static void aluRegRm(Cpu &c, const Cached &e) {
        next(c, e);
        const uint32_t r = alu<Op, S>(c, getReg<S>(c, e.reg), getRm<S>(c, e));
        if (Op != 7)
            setReg<S>(c, e.reg, r);
    }
    template<int Op, int S>
    static void aluAccImm(Cpu &c, const Cached &e) {
        next(c, e);
        const uint32_t r = alu<Op, S>(c, getReg<S>(c, Cpu::EAX), e.imm);
        if (Op != 7)
            setReg<S>(c, Cpu::EAX, r);
    }
    template<int Op, int S>
    static void aluRmImm(Cpu &c, const Cached &e) {
        next(c, e);
        if (e.mem) {
            const uint32_t a = address(c, e);
            const uint32_t r = alu<Op, S>(c, c.load(a, S), e.imm);
            if (Op != 7)
                c.store(a, r, S);
        } else {
            const uint32_t r = alu<Op, S>(c, getReg<S>(c, e.rm), e.imm);
            if (Op != 7)
                setReg<S>(c, e.rm, r);
        }
    }
    template<int S>
    static void testRmReg(Cpu &c, const Cached &e) {
        next(c, e);
        test<S>(c, getRm<S>(c, e) & getReg<S>(c, e.reg));
    }
    template<int S>
    static void testAccImm(Cpu &c, const Cached &e) {
        next(c, e);
        test<S>(c, getReg<S>(c, Cpu::EAX) & e.imm);
    }
    // INC (Op 0) and DEC (Op 5), which leave CF.
    template<int Op>
    static void incDecReg(Cpu &c, const Cached &e) {
        next(c, e);
        const uint32_t cf = c.eflags & Cpu::CF;
        c.reg[e.rm] = alu<Op, 4>(c, c.reg[e.rm], 1);
        c.eflags = (c.eflags & ~Cpu::CF) | cf;
    }
    template<int Op, int S>
    static void incDecRm(Cpu &c, const Cached &e) {
        next(c, e);
        const uint32_t cf = c.eflags & Cpu::CF;
        if (e.mem) {
            const uint32_t a = address(c, e);
            c.store(a, alu<Op, S>(c, c.load(a, S), 1), S);
        } else {
            setReg<S>(c, e.rm, alu<Op, S>(c, getReg<S>(c, e.rm), 1));
        }
        c.eflags = (c.eflags & ~Cpu::CF) | cf;
    }

    // Moves.
    template<int S>
    static void movRmReg(Cpu &c, const Cached &e) {
        next(c, e);
        setRm<S>(c, e, getReg<S>(c, e.reg));
    }
    template<int S>
    static void movRegRm(Cpu &c, const Cached &e) {
        next(c, e);
        setReg<S>(c, e.reg, getRm<S>(c, e));
    }
    template<int S>
    static void movRmImm(Cpu &c, const Cached &e) {
        next(c, e);
        setRm<S>(c, e, e.imm);
    }
    template<int S>
    static void movRegImm(Cpu &c, const Cached &e) {
        next(c, e);
        setReg<S>(c, e.rm, e.imm);
    }
    // MOVZX and MOVSX, from S bytes to D.
    template<int S, int D, bool Signed>
    static void movExtend(Cpu &c, const Cached &e) {
        next(c, e);
        const uint32_t v = getRm<S>(c, e);
        setReg<D>(c, e.reg, !Signed ? v : S == 1 ? uint32_t(int32_t(int8_t(v))) : uint32_t(int32_t(int16_t(v))));
    }
    // LEA: the offset, without a segment's base.
    static void lea(Cpu &c, const Cached &e) {
        next(c, e);
        uint32_t a = e.disp;
        if (e.base >= 0)
            a += c.reg[size_t(e.base)];
        if (e.index >= 0)
            a += c.reg[size_t(e.index)] << e.scale;
        c.reg[e.reg] = a;
    }

    // The stack.
    static void pushReg(Cpu &c, const Cached &e) {
        next(c, e);
        c.push(c.reg[e.rm]);
    }
    static void popReg(Cpu &c, const Cached &e) {
        next(c, e);
        c.reg[e.rm] = c.pop();
    }
    static void pushImm(Cpu &c, const Cached &e) {
        next(c, e);
        c.push(e.imm);
    }
    static void pushRm(Cpu &c, const Cached &e) {
        next(c, e);
        c.push(getRm<4>(c, e));
    }
    static void leave(Cpu &c, const Cached &e) {
        next(c, e);
        c.reg[Cpu::ESP] = c.reg[Cpu::EBP];
        c.reg[Cpu::EBP] = c.pop();
    }

    // Jumps, calls and returns (relative ones: e.imm from the next instruction).
    template<int Cc>
    static void jcc(Cpu &c, const Cached &e) {
        next(c, e);
        if (condition<Cc>(c))
            c.eip += e.imm;
    }
    static void jmp(Cpu &c, const Cached &e) { c.eip += e.length + e.imm; }
    static void jmpRm(Cpu &c, const Cached &e) {
        next(c, e);
        c.eip = getRm<4>(c, e);
    }
    static void call(Cpu &c, const Cached &e) {
        next(c, e);
        c.push(c.eip);
        c.eip += e.imm;
    }
    static void callRm(Cpu &c, const Cached &e) {
        next(c, e);
        const uint32_t target = getRm<4>(c, e);
        c.push(c.eip);
        c.eip = target;
    }
    static void ret(Cpu &c, const Cached &e) {
        c.eip = c.pop();
        c.reg[Cpu::ESP] += e.imm;
    }

    // Shifts and rotates (e.sub the operation): by e.imm, or by CL.
    template<int S>
    static void shiftImm(Cpu &c, const Cached &e) {
        next(c, e);
        if (e.mem) {
            const uint32_t a = address(c, e);
            c.store(a, c.shift(e.sub, c.load(a, S), e.imm, S), S);
        } else {
            setReg<S>(c, e.rm, c.shift(e.sub, getReg<S>(c, e.rm), e.imm, S));
        }
    }
    template<int S>
    static void shiftCl(Cpu &c, const Cached &e) {
        next(c, e);
        const uint32_t count = c.reg[Cpu::ECX] & 0xff;
        if (e.mem) {
            const uint32_t a = address(c, e);
            c.store(a, c.shift(e.sub, c.load(a, S), count, S), S);
        } else {
            setReg<S>(c, e.rm, c.shift(e.sub, getReg<S>(c, e.rm), count, S));
        }
    }
    static void setcc(Cpu &c, const Cached &e) {
        next(c, e);
        setRm<1>(c, e, c.condition(e.sub) ? 1 : 0);
    }
    static void cdq(Cpu &c, const Cached &e) {
        next(c, e);
        c.reg[Cpu::EDX] = (c.reg[Cpu::EAX] & 0x80000000u) ? 0xffffffffu : 0;
    }
    static void nop(Cpu &c, const Cached &e) { next(c, e); }

    template<int S>
    static void testRmImm(Cpu &c, const Cached &e) {
        next(c, e);
        test<S>(c, getRm<S>(c, e) & e.imm);
    }
    // IMUL r, r/m (e.mem or e.rm), times e.imm when Imm.
    template<int S, bool Imm>
    static void imul(Cpu &c, const Cached &e) {
        next(c, e);
        const auto extend = [](uint32_t v) { return S == 2 ? int64_t(int16_t(v)) : int64_t(int32_t(v)); };
        const int64_t p = extend(getRm<S>(c, e)) * (Imm ? int64_t(int32_t(e.imm)) : extend(getReg<S>(c, e.reg)));
        setReg<S>(c, e.reg, uint32_t(p));
        c.eflags &= ~(Cpu::CF | Cpu::OF);
        if (p != extend(uint32_t(p)))
            c.eflags |= Cpu::CF | Cpu::OF;
    }

    // The x87 unit's commonest: loads, stores and arithmetic on memory and
    // registers, FXCH, FNSTSW AX (as Cpu::x87 does them).
    RELUVA_FORCE_INLINE static double loadReal(Cpu &c, uint32_t a, bool wide) {
        if (wide) {
            const uint64_t bits = uint64_t(c.load(a, 4)) | uint64_t(c.load(a + 4, 4)) << 32;
            double v;
            std::memcpy(&v, &bits, 8);
            return v;
        }
        const uint32_t bits = c.load(a, 4);
        float f;
        std::memcpy(&f, &bits, 4);
        return double(f);
    }
    RELUVA_FORCE_INLINE static void storeReal(Cpu &c, uint32_t a, double v, bool wide) {
        if (wide) {
            uint64_t bits;
            std::memcpy(&bits, &v, 8);
            c.store(a, uint32_t(bits), 4);
            c.store(a + 4, uint32_t(bits >> 32), 4);
        } else {
            const float f = float(v);
            uint32_t bits;
            std::memcpy(&bits, &f, 4);
            c.store(a, bits, 4);
        }
    }
    // dst = x op y, for the eight forms (2 and 3 compare x with y).
    template<int R>
    RELUVA_FORCE_INLINE static void arith(Cpu &c, double &dst, double x, double y) {
        if constexpr (R == 0)
            dst = c.fpuRound(x87Sum(x + y, x, y));
        else if constexpr (R == 1)
            dst = c.fpuRound(x87Sum(x * y, x, y));
        else if constexpr (R == 2 || R == 3)
            c.fpuCompare(x, y, false, false);
        else if constexpr (R == 4)
            dst = c.fpuRound(x87Sum(x - y, x, y));
        else if constexpr (R == 5)
            dst = c.fpuRound(x87Sum(y - x, x, y));
        else if constexpr (R == 6)
            dst = c.fpuRound(x87Sum(x / y, x, y));
        else
            dst = c.fpuRound(x87Sum(y / x, x, y));
    }
    template<int R, bool Wide>
    static void fArithMem(Cpu &c, const Cached &e) { // D8 /r, DC /r
        next(c, e);
        arith<R>(c, c.st(0), c.st(0), loadReal(c, address(c, e), Wide));
        if (R == 3)
            c.fpuPop();
    }
    template<int R>
    static void fArithSt0(Cpu &c, const Cached &e) { // D8 C0+r*8+i: st(0) = st(0) op st(i)
        next(c, e);
        arith<R>(c, c.st(0), c.st(0), c.st(e.rm));
        if (R == 3)
            c.fpuPop();
    }
    template<int R, bool Pop>
    static void fArithSti(Cpu &c, const Cached &e) { // DC and DE (R 0, 1, 4-7): st(i) = st(i) op st(0)
        next(c, e);
        constexpr int kSwap[8] = {0, 1, 2, 3, 5, 4, 7, 6};
        arith<kSwap[R]>(c, c.st(e.rm), c.st(e.rm), c.st(0));
        if (Pop)
            c.fpuPop();
    }
    template<bool Wide>
    static void fLoadMem(Cpu &c, const Cached &e) {
        next(c, e);
        c.fpuPush(loadReal(c, address(c, e), Wide));
    }
    template<bool Wide, bool Pop>
    static void fStoreMem(Cpu &c, const Cached &e) {
        next(c, e);
        storeReal(c, address(c, e), Pop ? c.fpuPop() : c.st(0), Wide);
    }
    static void fLoadInt(Cpu &c, const Cached &e) { // DB /0
        next(c, e);
        c.fpuPush(double(int32_t(c.load(address(c, e), 4))));
    }
    static void fLoadSt(Cpu &c, const Cached &e) {
        next(c, e);
        c.fpuPush(c.st(e.rm));
        c.copyExact(0, e.rm + 1);
    }
    template<bool Pop>
    static void fStoreSt(Cpu &c, const Cached &e) { // DD D0+i, D8+i
        next(c, e);
        c.st(e.rm) = c.st(0);
        c.copyExact(e.rm, 0);
        if (Pop)
            c.fpuPop();
    }
    static void fxch(Cpu &c, const Cached &e) {
        next(c, e);
        std::swap(c.st(0), c.st(e.rm));
        c.exchangeExtras(e.rm);
    }
    static void fchs(Cpu &c, const Cached &e) {
        next(c, e);
        c.st(0) = -c.st(0);
    }
    static void fabs(Cpu &c, const Cached &e) {
        next(c, e);
        c.st(0) = std::fabs(c.st(0));
    }
    template<int V>
    static void fLoadConstant(Cpu &c, const Cached &e) { // FLDZ, FLD1
        next(c, e);
        c.fpuPush(double(V));
    }
    static void fnstswAx(Cpu &c, const Cached &e) {
        next(c, e);
        c.writeReg(2, Cpu::EAX, uint16_t((c.fpu.status & ~(7u << 11)) | (c.fpu.top << 11)));
    }
};

// Runs instructions from the cache until one returns to `returnAddress` or
// goes to a native. A block's instructions run one after another: only its
// last can go elsewhere.
void Cpu::runCached(uint32_t returnAddress, uint32_t nativeStart) {
    if (_blocks.empty()) {
        _blocks.resize(kBlockEntries);
        if (Jit::supported()) {
            const char *self = reinterpret_cast<const char *>(this);
            auto at = [&](const void *member) { return size_t(static_cast<const char *>(member) - self); };
            Jit::Layout l{};
            l.reg = at(reg.data()), l.eip = at(&eip), l.start = at(&_instructionStart), l.epoch = at(&_codeEpoch);
            l.eflags = at(&eflags);
            l.fpuRegs = at(fpu.regs.data()), l.fpuTop = at(&fpu.top), l.fpuTags = at(&fpu.tags);
            l.fpuControl = at(&fpu.control), l.fpuStatus = at(&fpu.status);
            l.fpuMm = at(fpu.mm.data()), l.fpuMmDouble = at(fpu.mmDouble.data()), l.fpuMmValid = at(&fpu.mmValid);
            l.fpuExactValid = at(&fpu.exactValid);
            l.xmm = at(sse.xmm.data()), l.mxcsr = at(&sse.mxcsr), l.hostMxcsr = at(&_hostMxcsr);
            l.mxcsrScratch = at(&_mxcsrScratch), l.simdLevel = at(&_simdLevel);
            l.fsBase = at(&fsBase), l.memory = _memory.data(), l.pages = _codePages.data(), l.span = _span;
            l.low = kPageSize;
            if (_dos && _dos->dos.firstPage) // the first page as any other
                l.low = 0, l.span = _span + kPageSize;
            l.memoryFault = &Cpu::jitMemoryFault;
            l.executed = at(&_executed), l.countingOps = at(&_counting.ops), l.countingCount = at(&_counting.count);
            l.countingStart = at(&_counting.start);
            static_assert(sizeof(_stop) == 1, "the stop flag a byte, as the Jit reads it");
            l.stop = at(&_stop), l.runReturn = at(&_run.returnAddress), l.runNative = at(&_run.nativeStart);
            l.runEnd = at(&_run.end);
            l.blocks = reinterpret_cast<const uint8_t *>(_blocks.data());
            l.blockSize = uint32_t(sizeof(Block)), l.blockMask = kBlockEntries - 1;
            l.nativeBase = _nativeBase, l.callNative = &Cpu::jitCallNative;
            _jit = std::make_unique<Jit>(l);
            if (!_jit->ready())
                _jit.reset();
        }
    }
    Jit *const jit = jitOn && !transferTrace ? _jit.get() : nullptr;
    // The made code's SIMD asks this rather than the profile: a host sets
    // the profile and osSavesSse between runs.
    _simdLevel = uint8_t(runsSse2() ? 2 : runsSse() ? 1 : 0);
    // This run's bounds, for the Jit's dispatch; the run this one is
    // inside of (a native's call back in) gets its own back after.
    struct Bounds {
        decltype(_run) &now;
        const decltype(_run) before;
        Bounds(decltype(_run) &r, uint32_t ret, uint32_t natives, uint64_t end) : now(r), before(r) {
            now = {ret, natives, end};
        }
        ~Bounds() { now = before; }
    } bounds{_run, returnAddress, nativeStart, eventsAt()};
    // Where events() is due: the limit, or a thread's slice.
    uint64_t end = eventsAt();
    Block *const blocks = _blocks.data();
    const uint8_t *const memory = _memory.data();
    do {
        if (_codeEpoch >= codeEpochRenewal && _jitDepth == 0) [[unlikely]]
            renewCodeEpoch();
        if (const uint8_t stop = _stop.load(std::memory_order_relaxed)) {
            if (stop & kStopAsked) { // counted, as step() counts the one it stops at
                _instructionStart = eip;
                if (_executed + 1 > end)
                    events();
                ++_executed;
                if (_tally)
                    ++_tally->stopped;
                fault("stopped");
            }
            attend();
            if (_segmented) // on in the interpreter
                return;
            end = _run.end = eventsAt(); // (a step attend took may have reached them)
            continue;
        }
        const uint32_t pair = slotOf(eip);
        uint8_t &recent = _recent[pair >> 1];
        // The one of the pair it's in, else the one used less lately.
        const uint32_t way = blocks[pair].start == eip ? 0 : blocks[pair + 1].start == eip ? 1 : recent ^ 1;
        recent = uint8_t(way);
        Block &b = blocks[pair + way];
        bool fresh = b.start == eip;
        if (fresh && b.epoch != _codeEpoch) {
            uint64_t differ = 0;
            const int last = b.words - 1;
            for (int w = 0; w < last; ++w) {
                uint64_t now;
                std::memcpy(&now, memory + eip + 8 * uint32_t(w), 8);
                differ |= now ^ b.code[w];
            }
            uint64_t now;
            std::memcpy(&now, memory + eip + 8 * uint32_t(last), 8);
            differ |= (now ^ b.code[last]) & b.lastMask;
            fresh = differ == 0;
            b.epoch = _codeEpoch;
        }
        if (!fresh)
            rebuild(b, eip);
        // The dispatch's index, as the slot now is (whatever else ran it
        // last, it mustn't find code that isn't this block's).
        const auto index = [&] {
            const bool made = _jit && b.jit && b.jitGeneration == _jit->generation();
            if (_jit)
                _jit->setEntry(uint32_t(&b - blocks), b.start, b.epoch, made ? b.jit : nullptr, b.count);
        };
        index();
        // The blocks it may go to next, into the cache while it runs: the
        // table is larger than the caches, and finding the next block was
        // much of this loop's time.
        for (uint32_t to : b.next)
            if (to != 0xffffffffu)
                RELUVA_PREFETCH(&blocks[slotOf(to)]);
        const Cached *e = b.ops;
        const Cached *const last = e + b.count - 1;
        if (_executed + b.count <= end) {
            // Counted as a whole; a fault part way through uncounts the
            // rest (uncountBlock). Only a block's last instruction reads
            // the count (RDTSC ends its block).
            _executed += b.count;
            _counting.ops = b.ops; // stores of their own: as one, Visual Studio's build stalled on it
            _counting.count = b.count;
            _counting.start = eip;
            if (jit && b.start == eip) { // (not one rebuilt each time it runs)
                // Made on its second run: many blocks made run once, and
                // are made again for another address before the next.
                if (b.jitGeneration != jit->generation() && ++b.runs >= 2) {
                    compileBlock(b);
                    index();
                }
                if (b.jit && b.jitGeneration == jit->generation()) {
                    // Counted while it runs: native code a native's call back
                    // in made mustn't be forgotten under it (compileBlock).
                    struct Depth {
                        int &d;
                        explicit Depth(int &n) : d(n) { ++d; }
                        ~Depth() { --d; }
                    } depth{_jitDepth};
                    try {
                        jit->run(this, b.jit);
                    } catch (FirstPageLoad &) {
                        // A load from the first page, which reads 0
                        // (readableFirstPage): the instruction run from its
                        // bytes, counted already.
                        _counting.ops = nullptr;
                        eip = _instructionStart;
                        execute();
                    }
                    _counting.ops = nullptr;
                    continue;
                }
            }
            if (_tally) [[unlikely]]
                _tally->looped += b.count, _tally->inLoop = true;
            for (;; ++e) {
                _instructionStart = eip;
                e->run(*this, *e);
                if (e == last)
                    break;
            }
            _counting.ops = nullptr;
            if (_tally) [[unlikely]]
                _tally->inLoop = false;
        } else {
            bool sliced = false;
            for (;; ++e) {
                _instructionStart = eip;
                if (_executed + 1 > end) {
                    // Another thread may run meanwhile, and change the
                    // table: the block is found again after.
                    sliced = events();
                    end = eventsAt();
                    _run.end = end;
                    if (sliced)
                        break;
                }
                ++_executed;
                if (_tally) [[unlikely]]
                    ++_tally->looped;
                e->run(*this, *e);
                if (e == last)
                    break;
            }
            if (sliced)
                continue;
        }
        if (transferTrace)
            transferTrace(*this, _instructionStart);
        // (A native the Jit's dispatch called may have asked the thread to
        // yield: runUntil sees to it.)
    } while (eip != returnAddress && eip < nativeStart && !_yield);
}

// The block's native code: each instruction's start stored, its handler
// called, as the loop in runCached does. With the buffer full, all the code
// is forgotten and made again as blocks run, unless some is running (a
// native called back in): then this block runs through the loop for now.
namespace {
// The handlers the Jit makes with flags, and what each is.
struct Made {
    Jit::Kind kind;
    uint8_t alu;
    uint8_t form;
    uint8_t size;
    uint8_t cc;
    bool lahf = true; // needs Jit::flagsOps
};
struct MadeTable {
    std::unordered_map<const void *, Made> map;
    template<class F>
    Made &operator[](F *handler) {
        return map[reinterpret_cast<const void *>(handler)];
    }
};
// By the handler's address.
const std::unordered_map<const void *, Made> &madeWithFlags() {
    using O = CachedOps;
    using K = Jit::Kind;
    static const std::unordered_map<const void *, Made> kMade = [] {
        MadeTable m;
        auto sizes = [&]<int Op>(std::integral_constant<int, Op>) {
            m[&O::aluRmReg<Op, 1>] = {K::kAlu, Op, 0, 1, 0}, m[&O::aluRmReg<Op, 4>] = {K::kAlu, Op, 0, 4, 0};
            m[&O::aluRegRm<Op, 1>] = {K::kAlu, Op, 1, 1, 0}, m[&O::aluRegRm<Op, 4>] = {K::kAlu, Op, 1, 4, 0};
            m[&O::aluAccImm<Op, 1>] = {K::kAlu, Op, 2, 1, 0}, m[&O::aluAccImm<Op, 4>] = {K::kAlu, Op, 2, 4, 0};
            m[&O::aluRmImm<Op, 1>] = {K::kAlu, Op, 3, 1, 0}, m[&O::aluRmImm<Op, 4>] = {K::kAlu, Op, 3, 4, 0};
            m[&O::aluRmReg<Op, 2>] = {K::kAlu, Op, 0, 2, 0}, m[&O::aluRegRm<Op, 2>] = {K::kAlu, Op, 1, 2, 0};
            m[&O::aluAccImm<Op, 2>] = {K::kAlu, Op, 2, 2, 0}, m[&O::aluRmImm<Op, 2>] = {K::kAlu, Op, 3, 2, 0};
        };
        [&]<int... Op>(std::integer_sequence<int, Op...>) {
            (sizes(std::integral_constant<int, Op>{}), ...);
        }(std::make_integer_sequence<int, 8>{});
        m[&O::testRmReg<1>] = {K::kAlu, 8, 0, 1, 0}, m[&O::testRmReg<4>] = {K::kAlu, 8, 0, 4, 0};
        m[&O::testAccImm<1>] = {K::kAlu, 8, 2, 1, 0}, m[&O::testAccImm<4>] = {K::kAlu, 8, 2, 4, 0};
        m[&O::incDecReg<0>] = {K::kAlu, 9, 3, 4, 0}, m[&O::incDecReg<5>] = {K::kAlu, 10, 3, 4, 0};
        m[&O::incDecRm<0, 1>] = {K::kAlu, 9, 3, 1, 0}, m[&O::incDecRm<0, 4>] = {K::kAlu, 9, 3, 4, 0};
        m[&O::incDecRm<5, 1>] = {K::kAlu, 10, 3, 1, 0}, m[&O::incDecRm<5, 4>] = {K::kAlu, 10, 3, 4, 0};
        m[&O::testRmImm<1>] = {K::kAlu, 8, 3, 1, 0}, m[&O::testRmImm<4>] = {K::kAlu, 8, 3, 4, 0};
        m[&O::testRmReg<2>] = {K::kAlu, 8, 0, 2, 0}, m[&O::testAccImm<2>] = {K::kAlu, 8, 2, 2, 0};
        m[&O::testRmImm<2>] = {K::kAlu, 8, 3, 2, 0};
        m[&O::incDecRm<0, 2>] = {K::kAlu, 9, 3, 2, 0}, m[&O::incDecRm<5, 2>] = {K::kAlu, 10, 3, 2, 0};
        // IMUL's CF and OF by SETO, and SETcc's reading of eflags: no LAHF.
        m[&O::imul<4, false>] = {K::kImul, 0, 0, 4, 0, false}, m[&O::imul<4, true>] = {K::kImul, 0, 1, 4, 0, false};
        m[&O::setcc] = {K::kSetcc, 0, 0, 1, 0, false};
        m[&O::fArithMem<2, true>] = {K::kFCom, 0, 0, 8, 0}, m[&O::fArithMem<2, false>] = {K::kFCom, 0, 0, 4, 0};
        m[&O::fArithMem<3, true>] = {K::kFCom, 0, 0, 8, 1}, m[&O::fArithMem<3, false>] = {K::kFCom, 0, 0, 4, 1};
        m[&O::fArithSt0<2>] = {K::kFCom, 0, 0, 4, 0}, m[&O::fArithSt0<3>] = {K::kFCom, 0, 0, 4, 1}; // LAHF too
        m[&O::fnstswAx] = {K::kFnstswAx, 0, 0, 4, 0, false};
        [&]<int... Cc>(std::integer_sequence<int, Cc...>) {
            ((m[&O::jcc<Cc>] = {K::kJcc, 0, 0, 4, uint8_t(Cc)}), ...);
        }(std::make_integer_sequence<int, 16>{});
        // The x87 unit (no flags).
        m[&O::fLoadMem<true>] = {K::kFLoad, 0, 0, 8, 0, false}, m[&O::fLoadMem<false>] = {K::kFLoad, 0, 0, 4, 0, false};
        m[&O::fStoreMem<true, false>] = {K::kFStore, 0, 0, 8, 0, false};
        m[&O::fStoreMem<true, true>] = {K::kFStore, 0, 0, 8, 1, false};
        m[&O::fStoreMem<false, false>] = {K::kFStore, 0, 0, 4, 0, false};
        m[&O::fStoreMem<false, true>] = {K::kFStore, 0, 0, 4, 1, false};
        m[&O::fLoadInt] = {K::kFLoadInt, 0, 0, 4, 0, false};
        m[&O::fLoadSt] = {K::kFLoadSt, 0, 0, 4, 0, false};
        m[&O::fStoreSt<false>] = {K::kFStoreSt, 0, 0, 4, 0, false};
        m[&O::fStoreSt<true>] = {K::kFStoreSt, 0, 0, 4, 1, false};
        m[&O::fxch] = {K::kFxch, 0, 0, 4, 0, false};
        auto arith = [&]<int R>(std::integral_constant<int, R>) { // not the compares (2, 3)
            m[&O::fArithMem<R, true>] = {K::kFArith, R, 0, 8, 0, false};
            m[&O::fArithMem<R, false>] = {K::kFArith, R, 0, 4, 0, false};
            m[&O::fArithSt0<R>] = {K::kFArithSt0, R, 0, 4, 0, false};
            m[&O::fArithSti<R, false>] = {K::kFArithSti, R, 0, 4, 0, false};
            m[&O::fArithSti<R, true>] = {K::kFArithSti, R, 0, 4, 1, false};
        };
        [&]<int... R>(std::integer_sequence<int, R...>) {
            (arith(std::integral_constant<int, R>{}), ...);
        }(std::integer_sequence<int, 0, 1, 4, 5, 6, 7>{});
        return m.map;
    }();
    return kMade;
}
} // namespace

// What of MMX, SSE and SSE2 the Jit makes (Jit::Kind::kSimd): those with
// handlers of their own (CachedOps::mmxToReg and the like), and SSE's and
// SSE2's arithmetic but for its compares and conversions.
bool CachedOps::simdOp(Jit::Op &o, const Cpu::Cached &e, bool exact) {
    using O = CachedOps;
    using K = Jit::Kind;
    static const bool kSimdArithmetic = Jit::simdArithmetic();
    const auto run = e.run;
    const uint8_t op = e.sub;
    const uint8_t form = (e.imm & O::kSimdF3) ? 0xf3 : (e.imm & O::kSimdF2) ? 0xf2 : (e.imm & O::kSimd66) ? 0x66 : 0;
    o.form = op, o.imm = form, o.cc = 0, o.size = 16;
    auto made = [&](Jit::SimdOp kind, int size, bool aligned, bool sse2) {
        o.kind = K::kSimd, o.alu = kind, o.size = uint8_t(size);
        o.cc = uint8_t((aligned ? 1 : 0) | (sse2 ? 2 : 0));
        return true;
    };
    if (run != &O::simd) { // one with a handler of its own
        if (run == &O::movss<false> || run == &O::movss<true>)
            return made(Jit::kMovss, 4, false, false);
        if (form == 0 && ((op >= 0xf8 && op <= 0xfe && op != 0xfb) || op == 0x6e || op == 0x6f || op == 0xdb ||
                          op == 0xdf || op == 0xeb || op == 0xef || op == 0x7e || op == 0x7f))
            return made(Jit::kMmx, op == 0x6e || op == 0x7e ? 4 : 8, false, false);
        const bool sse2 = form != 0;
        const bool aligned = op != 0x10 && op != 0x11 && form != 0xf3;
        if (op == 0x11 || op == 0x29 || op == 0x7f)
            return made(Jit::kXmmFromReg, 16, aligned, sse2);
        made(Jit::kXmmToReg, 16, aligned, sse2);
        o.form = op >= 0x54 && op <= 0x57 ? op : op == 0xef ? 0xef : 0;
        return true;
    }
    if (exact || !(op == 0x51 || op == 0x58 || op == 0x59 || (op >= 0x5c && op <= 0x5f)) || !kSimdArithmetic)
        return false;
    // PS, SS, PD, SD: 16 bytes aligned, a float, 16 bytes aligned, a double.
    const bool packed = form == 0 || form == 0x66;
    made(Jit::kXmmArith, packed ? 16 : form == 0xf3 ? 4 : 8, packed, form == 0x66 || form == 0xf2);
    o.form = op;
    return true;
}

void Cpu::compileBlock(Block &b) {
    using O = CachedOps;
    using K = Jit::Kind;
    static const bool kFlags = Jit::flagsOps();
    Jit::Op ops[kBlockOps];
    uint32_t at = b.start;
    for (int i = 0; i < b.count; ++i) {
        const Cached &e = b.ops[i];
        Jit::Op &o = ops[i];
        o.start = at;
        o.length = e.length;
        o.reg = e.reg, o.rm = e.rm, o.scale = e.scale, o.base = e.base, o.index = e.index;
        o.mem = e.mem, o.fs = e.fs, o.disp = e.disp, o.imm = e.imm;
        o.size = 4;
        const auto run = e.run;
        // Every op's, for a back end that calls it for a kind it doesn't make.
        o.handler = reinterpret_cast<const void *>(run), o.entry = &e;
        const auto bySize = [&](auto one, auto two, auto four) {
            return run == one ? 1 : run == two ? 2 : run == four ? 4 : 0;
        };
        if (const int s = bySize(&O::movRegRm<1>, &O::movRegRm<2>, &O::movRegRm<4>))
            o.kind = K::kMovRegRm, o.size = uint8_t(s);
        else if (const int s = bySize(&O::movRmReg<1>, &O::movRmReg<2>, &O::movRmReg<4>))
            o.kind = K::kMovRmReg, o.size = uint8_t(s);
        else if (const int s = bySize(&O::movRmImm<1>, &O::movRmImm<2>, &O::movRmImm<4>))
            o.kind = K::kMovRmImm, o.size = uint8_t(s);
        else if (run == &O::movRegImm<4> || run == &O::movRegImm<1>)
            o.kind = K::kMovRegImm, o.size = run == &O::movRegImm<4> ? 4 : 1;
        else if (run == &O::movExtend<1, 2, false> || run == &O::movExtend<1, 4, false> ||
                 run == &O::movExtend<2, 4, false>)
            o.kind = K::kMovExtend, o.cc = 0, o.size = run == &O::movExtend<2, 4, false> ? 2 : 1,
            o.form = run == &O::movExtend<1, 2, false> ? 2 : 4;
        else if (run == &O::movExtend<1, 2, true> || run == &O::movExtend<1, 4, true> ||
                 run == &O::movExtend<2, 4, true>)
            o.kind = K::kMovExtend, o.cc = 1, o.size = run == &O::movExtend<2, 4, true> ? 2 : 1,
            o.form = run == &O::movExtend<1, 2, true> ? 2 : 4;
        else if (run == &O::leave)
            o.kind = K::kLeave;
        else if (run == &O::cdq)
            o.kind = K::kCdq;
        else if (run == &O::fchs)
            o.kind = K::kFchs;
        else if (run == &O::fabs)
            o.kind = K::kFabs;
        else if (run == &O::lea)
            o.kind = K::kLea;
        else if (run == &O::pushReg)
            o.kind = K::kPushReg;
        else if (run == &O::pushImm)
            o.kind = K::kPushImm;
        else if (run == &O::popReg)
            o.kind = K::kPopReg;
        else if (run == &O::jmp)
            o.kind = K::kJmp;
        else if (run == &O::call)
            o.kind = K::kCallRel;
        else if (run == &O::jmpRm)
            o.kind = K::kJmpRm;
        else if (run == &O::callRm)
            o.kind = K::kCallRm;
        else if (run == &O::ret)
            o.kind = K::kRet;
        else if (kFlags && run == &O::shiftImm<4> && e.sub >= 4 && (e.imm & 31) != 0) {
            // SHL (and SAL, 6), SHR, SAR by 1 to 31.
            o.kind = K::kAlu, o.form = 3, o.size = 4, o.imm = e.imm & 31;
            o.alu = uint8_t(e.sub == 5 ? 12 : e.sub == 7 ? 13 : 11);
        } else if (kFlags && run == &O::shiftCl<4> && e.sub >= 4) {
            // The same by CL: 32 bits only, where the host's flags are
            // Cpu::shift's for every count.
            o.kind = K::kAlu, o.form = 4, o.size = 4;
            o.alu = uint8_t(e.sub == 5 ? 12 : e.sub == 7 ? 13 : 11);
        } else if (auto it = madeWithFlags().find(reinterpret_cast<const void *>(run));
                   it != madeWithFlags().end() && (kFlags || !it->second.lahf)) {
            o.kind = it->second.kind, o.alu = it->second.alu, o.form = it->second.form;
            o.size = it->second.size, o.cc = it->second.cc;
            if (o.kind == K::kSetcc)
                o.cc = e.sub;
            if (run == &O::incDecReg<0> || run == &O::incDecReg<5>)
                o.mem = false; // INC and DEC of a register: its number in rm
        } else
            o.kind = K::kCall, o.handler = reinterpret_cast<const void *>(run), o.entry = &e;
        // The x87 unit's exact integers and MMX values move with these in
        // their handlers only (exactX87).
        if (exactX87 && (o.kind == K::kFLoadSt || o.kind == K::kFStoreSt || o.kind == K::kFxch))
            o.kind = K::kCall, o.handler = reinterpret_cast<const void *>(run), o.entry = &e;
        if (o.kind == K::kCall && e.simd && O::simdOp(o, e, exactSimd))
            o.handler = reinterpret_cast<const void *>(run), o.entry = &e;
        // One run from its bytes (length 0) can't be made here: it reads eip.
        if (!e.length)
            o.kind = K::kCall, o.handler = reinterpret_cast<const void *>(run), o.entry = &e;
        at += e.length;
    }
    const uint8_t *code = _jit->compile(ops, b.count, at, b.ops, sizeof(Cached));
    if (!code && _jitDepth == 0) {
        _jit->reset();
        code = _jit->compile(ops, b.count, at, b.ops, sizeof(Cached));
    }
    b.jit = code;
    b.jitGeneration = code ? _jit->generation() : 0;
    if (_tally && code)
        ++_tally->blocksCompiled;
}

void Cpu::renewCodeEpoch() {
    // 0 is no stamp's after this (the epoch starts at 1 again), and links
    // stamped in the old count go with the Jit's code.
    for (Block &b : _blocks)
        b.epoch = 0;
    _codeEpoch = 1;
    if (_jit)
        _jit->reset();
}

void Cpu::jitMemoryFault(void *cpu, uint32_t address, uint32_t access) {
    Cpu &c = *static_cast<Cpu *>(cpu);
    const uint32_t size = access & ~Jit::kWriting;
    if (c.readableFirstPage && address < kPageSize && address + size <= kPageSize) {
        // Perhaps a load (a store faults still): runCached runs the
        // instruction again from its bytes, as one that faulted would be
        // left (uncountBlock).
        c.uncountBlock();
        throw FirstPageLoad{};
    }
    c.memoryFault(address, size, (access & Jit::kWriting) != 0);
}

// A native at eip, from the Jit's dispatch, as runUntil's step() calls it:
// out of any block's count, and with no made code under it but the
// dispatch's (which reset() keeps), so a run it calls back into may make
// the buffer afresh.
int Cpu::jitCallNative(void *cpu) {
    Cpu &c = *static_cast<Cpu *>(cpu);
    c._counting.ops = nullptr;
    c._instructionStart = c.eip;
    struct Out {
        int &d;
        explicit Out(int &n) : d(n) { --d; }
        ~Out() { ++d; }
    } out{c._jitDepth};
    c.callNative(c.eip);
    return c._yield ? 0 : 1;
}

void Cpu::uncountBlock() {
    const Cached *ops = _counting.ops;
    if (!ops)
        return;
    _counting.ops = nullptr;
    const int count = int(_counting.count);
    uint32_t at = _counting.start;
    int i = 0;
    while (i < count - 1 && at != _instructionStart)
        at += ops[i++].length;
    _executed -= uint64_t(count - 1 - i);
    if (_tally && _tally->inLoop) {
        _tally->looped -= uint64_t(count - 1 - i);
        _tally->inLoop = false;
    }
}

// Makes the block that starts at `at`: its instructions up to the first
// that may go elsewhere (or runs from its bytes), at most kBlockOps of
// them and 8 * kBlockWords bytes.
void Cpu::build(Block &b, uint32_t at) {
    b.start = at;
    b.count = 0;
    b.jit = nullptr; // made again when it runs
    b.jitGeneration = 0;
    b.runs = 0;
    uint32_t bytes = 0;
    for (;;) {
        Cached &e = b.ops[b.count++];
        decode(e, at + bytes);
        bytes += e.length;
        if (e.ends || b.count == kBlockOps || bytes + 16 > 8 * kBlockWords)
            break;
    }
    // One that ends the block and is run from its bytes has length 0: the
    // block's bytes are those before it.
    b.bytes = uint8_t(bytes);
    // Where it goes next, when that's known.
    const Cached &last = b.ops[b.count - 1];
    if (_tally)
        ++(!last.ends ? _tally->blocksFull : last.length ? _tally->blocksByJump : _tally->blocksByFromBytes);
    b.next[0] = b.next[1] = 0xffffffffu;
    if (!last.ends) {
        b.next[0] = at + bytes; // full: straight on
    } else if (last.length) {
        using O = CachedOps;
        const uint32_t after = at + bytes;
        const uint32_t target = after + last.imm;
        if (last.run == &O::jmp || last.run == &O::call)
            b.next[0] = target;
        else if (last.run != &O::ret && last.run != &O::jmpRm && last.run != &O::callRm)
            b.next[0] = after, b.next[1] = target; // a conditional jump
    }
    b.words = uint8_t(std::max<uint32_t>(1, (bytes + 7) / 8));
    const uint32_t tail = bytes - 8 * (b.words - 1u);
    b.lastMask = tail >= 8 ? ~uint64_t(0) : (uint64_t(1) << (8 * tail)) - 1;
    if (!valid(at, 8u * b.words)) { // never checked again: rebuilt each time
        b.start = 0xffffffffu;
        return;
    }
    std::memcpy(b.code, _memory.data() + at, 8u * b.words);
    // Its pages, and the one before (a write starting there may reach in),
    // are code: writes to them make blocks check their bytes again.
    for (uint32_t page = (at >= 3 ? at - 3 : 0) >> 12; page <= (at + 8u * b.words - 1) >> 12; ++page)
        _codePages[page] = 1;
    b.epoch = _codeEpoch;
}

void Cpu::rebuild(Block &b, uint32_t at) {
    if (b.jit && b.start != 0xffffffffu && b.start != at) { // put by for when it comes round again
        if (_spare.size() >= kSpareBlocks)
            _spare.clear();
        auto &kept = _spare[b.start];
        if (!kept)
            kept = std::make_unique<Block>();
        *kept = b;
    }
    if (auto it = _spare.find(at); it != _spare.end()) {
        Block &k = *it->second;
        bool same = valid(at, 8u * k.words);
        for (int w = 0; same && w < k.words; ++w) {
            uint64_t now;
            std::memcpy(&now, _memory.data() + at + 8 * uint32_t(w), 8);
            same = ((now ^ k.code[w]) & (w == k.words - 1 ? k.lastMask : ~uint64_t(0))) == 0;
        }
        if (same) {
            b = k;
            b.epoch = _codeEpoch;
            _spare.erase(it);
            return;
        }
        _spare.erase(it);
    }
    build(b, at);
}

// Makes the entry for the instruction at `at`: a handler of its own if it's
// one of those that have one, else one that runs it from its bytes.

namespace {

// Whether an instruction run from its bytes can have its block go on after
// it: it doesn't go elsewhere, change a segment register, read the count,
// or touch what decides when an interrupt comes (IF, the ports), and its
// length is known. Prefixes are the interpreter's to heed.
bool goesStraightOn(const uint8_t *p) {
    size_t i = 0;
    while (i < 15 && (p[i] == 0x26 || p[i] == 0x2e || p[i] == 0x36 || p[i] == 0x3e || p[i] == 0x64 || p[i] == 0x65 ||
                      p[i] == 0x66 || p[i] == 0x67 || p[i] == 0xf0 || p[i] == 0xf2 || p[i] == 0xf3))
        ++i;
    const uint8_t op = p[i];
    if (op == 0x0f) {
        const uint8_t two = p[i + 1];
        // CMOVcc, BT and its kin, SHLD and SHRD, BSF and BSR, BSWAP, XADD,
        // CMPXCHG and CMPXCHG8B, CPUID, IMUL, MOVZX and MOVSX, SETcc.
        return (two >= 0x40 && two <= 0x4f) || (two >= 0x90 && two <= 0x9f) || (two >= 0xc8 && two <= 0xcf) ||
               two == 0xa2 || two == 0xa3 || two == 0xa4 || two == 0xa5 || two == 0xab || two == 0xac || two == 0xad ||
               two == 0xaf || two == 0xb0 || two == 0xb1 || two == 0xb3 || two == 0xb6 || two == 0xb7 || two == 0xba ||
               two == 0xbb || two == 0xbc || two == 0xbd || two == 0xbe || two == 0xbf || two == 0xc0 || two == 0xc1 ||
               two == 0xc7;
    }
    switch (op) {
    case 0x07: // POP ES, SS, DS
    case 0x17:
    case 0x1f:
    case 0x8e: // MOV Sreg
    case 0xc4: // LES, LDS
    case 0xc5:
    case 0x9a: // CALL far
    case 0x9d: // POPF
    case 0xc2: // RET
    case 0xc3:
    case 0xca:
    case 0xcb:
    case 0xcc: // INT3, INT, INTO, IRET
    case 0xcd:
    case 0xce:
    case 0xcf:
    case 0xea: // JMP far
    case 0xf4: // HLT
    case 0xfa: // CLI, STI
    case 0xfb:
    case 0x6c: // INS, OUTS
    case 0x6d:
    case 0x6e:
    case 0x6f:
        return false;
    default:
        break;
    }
    if ((op >= 0x70 && op <= 0x7f) || (op >= 0xe0 && op <= 0xef)) // Jcc, LOOP, JCXZ, IN, OUT, CALL, JMP
        return false;
    if (op == 0xff) // CALL and JMP, near and far, through r/m
        return ((p[i + 1] >> 3) & 7) < 2 || ((p[i + 1] >> 3) & 7) == 6;
    return true;
}

} // namespace

void Cpu::decode(Cached &e, uint32_t at) {
    using O = CachedOps;
    using Handler = Cached::Handler;
    // Handlers by operand size (1, 2, 4 bytes), operation and condition.
#define RELUVA_BY_OP(name, size)                                                                                       \
    {                                                                                                                  \
        &O::name<0, size>, &O::name<1, size>, &O::name<2, size>, &O::name<3, size>, &O::name<4, size>,                 \
            &O::name<5, size>, &O::name<6, size>, &O::name<7, size>                                                    \
    }
#define RELUVA_BY_SIZE(name)                                                                                           \
    { RELUVA_BY_OP(name, 1), RELUVA_BY_OP(name, 2), RELUVA_BY_OP(name, 4) }
    static constexpr Handler kAluRmReg[3][8] = RELUVA_BY_SIZE(aluRmReg);
    static constexpr Handler kAluRegRm[3][8] = RELUVA_BY_SIZE(aluRegRm);
    static constexpr Handler kAluAccImm[3][8] = RELUVA_BY_SIZE(aluAccImm);
    static constexpr Handler kAluRmImm[3][8] = RELUVA_BY_SIZE(aluRmImm);
#undef RELUVA_BY_SIZE
#undef RELUVA_BY_OP
#define RELUVA_BY_R(name, ...)                                                                                         \
    {                                                                                                                  \
        &O::name<0 __VA_ARGS__>, &O::name<1 __VA_ARGS__>, &O::name<2 __VA_ARGS__>, &O::name<3 __VA_ARGS__>,            \
            &O::name<4 __VA_ARGS__>, &O::name<5 __VA_ARGS__>, &O::name<6 __VA_ARGS__>, &O::name<7 __VA_ARGS__>         \
    }
    static constexpr Handler kJcc[16] = {&O::jcc<0>,  &O::jcc<1>,  &O::jcc<2>,  &O::jcc<3>, &O::jcc<4>,  &O::jcc<5>,
                                         &O::jcc<6>,  &O::jcc<7>,  &O::jcc<8>,  &O::jcc<9>, &O::jcc<10>, &O::jcc<11>,
                                         &O::jcc<12>, &O::jcc<13>, &O::jcc<14>, &O::jcc<15>};
    static constexpr Handler kFArithMem[2][8] = {RELUVA_BY_R(fArithMem, , false), RELUVA_BY_R(fArithMem, , true)};
    static constexpr Handler kFArithSt0[8] = RELUVA_BY_R(fArithSt0);
    static constexpr Handler kFArithSti[2][8] = {RELUVA_BY_R(fArithSti, , false), RELUVA_BY_R(fArithSti, , true)};
#undef RELUVA_BY_R

    e = Cached{};
    e.run = &O::legacy;
    e.ends = true;
    if (!_replaced.empty() && _replaced.count(at)) [[unlikely]] {
        e.run = &O::replaced;
        return;
    }
    if (!valid(at, 16))
        return;
    const uint8_t *p = _memory.data() + at;
    size_t i = 0;
    bool o16 = false; // an operand-size prefix
    uint8_t rep = 0;  // F3 or F2: REP, or which form of an SSE instruction
    for (;; ++i) {
        if (p[i] == 0x64 && !e.fs)
            e.fs = true;
        else if (p[i] == 0x66 && !o16)
            o16 = true;
        else if ((p[i] == 0xf3 || p[i] == 0xf2) && !rep)
            rep = p[i];
        else
            break;
    }
    uint8_t op = p[i++];
    // From its bytes, each time, but its block goes on after it: it doesn't
    // go elsewhere, and its length is known.
    auto straight = [&] {
        e = Cached{};
        e.run = &O::legacy;
        e.length = uint8_t(i);
    };
    // From its bytes, each time: its block going on after it where that's
    // safe (goesStraightOn), its length the disassembler's; else ending it.
    auto fromBytes = [&] {
        e = Cached{};
        e.run = &O::legacy;
        e.ends = true;
        if (!goesStraightOn(p))
            return;
        const Instruction d = disassemble(p, 16, at);
        if (!d.valid || d.size <= 0 || d.size > 15 || d.hasTarget)
            return;
        e.length = uint8_t(d.size);
        e.ends = false;
    };
    const bool simd = op == 0x0f && Cpu::simdOpcode(p[i]);
    if (rep && !simd) {
        if (op >= 0xa4 && op <= 0xaf) // REP string operations
            straight();
        else
            fromBytes();
        return;
    }
    switch (op) { // other prefixes: from the bytes
    case 0x26:
    case 0x2e:
    case 0x36:
    case 0x3e:
    case 0x64:
    case 0x65:
    case 0x66:
    case 0x67:
    case 0xf0:
    case 0xf2:
    case 0xf3:
        fromBytes();
        return;
    default:
        break;
    }
    const bool twoByte = op == 0x0f;
    if (twoByte)
        op = p[i++];
    const int wideIndex = o16 ? 1 : 2; // the handlers for a full-sized operand
    bool sized = false;                // the handler chosen heeds the operand size
    // The ModRM operand: a register (e.rm) or memory (base, index, scale,
    // displacement).
    auto modrm = [&] {
        const uint8_t m = p[i++];
        const uint8_t mod = m >> 6;
        const uint8_t rm = m & 7;
        e.reg = (m >> 3) & 7;
        if (mod == 3) {
            e.rm = rm;
            return;
        }
        e.mem = true;
        if (rm == 4) {
            const uint8_t sib = p[i++];
            const uint8_t scale = sib >> 6;
            const uint8_t index = (sib >> 3) & 7;
            const uint8_t base = sib & 7;
            if (index != 4) {
                e.index = int8_t(index);
                e.scale = scale;
            }
            if (base == 5 && mod == 0) {
                std::memcpy(&e.disp, p + i, 4);
                i += 4;
            } else {
                e.base = int8_t(base);
            }
        } else if (rm == 5 && mod == 0) {
            std::memcpy(&e.disp, p + i, 4);
            i += 4;
        } else {
            e.base = int8_t(rm);
        }
        if (mod == 1) {
            e.disp += uint32_t(int32_t(int8_t(p[i++])));
        } else if (mod == 2) {
            uint32_t d;
            std::memcpy(&d, p + i, 4);
            e.disp += d;
            i += 4;
        }
    };
    auto imm8 = [&] { return uint32_t(p[i++]); };
    auto simm8 = [&] { return uint32_t(int32_t(int8_t(p[i++]))); };
    auto imm16 = [&] {
        const uint32_t v = uint32_t(p[i] | p[i + 1] << 8);
        i += 2;
        return v;
    };
    auto imm32 = [&] {
        uint32_t v;
        std::memcpy(&v, p + i, 4);
        i += 4;
        return v;
    };
    auto immOsz = [&] { return o16 ? imm16() : imm32(); };
    auto bySize = [&](Handler h2, Handler h4) {
        sized = true;
        return o16 ? h2 : h4;
    };
    if (simd) {
        e.sub = op;
        e.imm = (o16 ? O::kSimd66 : 0) | (rep == 0xf3 ? O::kSimdF3 : 0) | (rep == 0xf2 ? O::kSimdF2 : 0);
        // EMMS and FEMMS alone have no ModRM.
        if (op != 0x77 && op != 0x0e) {
            e.imm |= O::kSimdModrm;
            modrm();
        }
        // The shifts by an immediate, the shuffles, CMPPS, PINSRW and
        // PEXTRW have a byte after their operand; 3DNow!'s is its opcode.
        if ((op >= 0x70 && op <= 0x73) || (op >= 0xc2 && op <= 0xc6 && op != 0xc3) || op == 0x0f) {
            e.imm |= O::kSimdImm;
            ++i;
        }
        e.run = &O::simd;
        // Those with handlers of their own: which form, by the prefix that
        // picks it (F2 and F3 before 66, as the interpreter has it).
        const uint8_t form = rep ? rep : o16 ? 0x66 : 0;
        if (form == 0) {
            switch (op) {
            case 0x6e:
                e.run = &O::mmxToReg<0x6e>;
                break;
            case 0x6f:
                e.run = &O::mmxToReg<0x6f>;
                break;
            case 0xdb:
                e.run = &O::mmxToReg<0xdb>;
                break;
            case 0xdf:
                e.run = &O::mmxToReg<0xdf>;
                break;
            case 0xeb:
                e.run = &O::mmxToReg<0xeb>;
                break;
            case 0xef:
                e.run = &O::mmxToReg<0xef>;
                break;
            case 0xf8:
                e.run = &O::mmxToReg<0xf8>;
                break;
            case 0xf9:
                e.run = &O::mmxToReg<0xf9>;
                break;
            case 0xfa:
                e.run = &O::mmxToReg<0xfa>;
                break;
            case 0xfc:
                e.run = &O::mmxToReg<0xfc>;
                break;
            case 0xfd:
                e.run = &O::mmxToReg<0xfd>;
                break;
            case 0xfe:
                e.run = &O::mmxToReg<0xfe>;
                break;
            case 0x7e:
                e.run = &O::mmxFromReg<0x7e>;
                break;
            case 0x7f:
                e.run = &O::mmxFromReg<0x7f>;
                break;
            case 0x10:
                e.run = &O::xmmToReg<0x10, false, false>;
                break;
            case 0x28:
                e.run = &O::xmmToReg<0x28, false, true>;
                break;
            case 0x54:
                e.run = &O::xmmToReg<0x54, false, true>;
                break;
            case 0x55:
                e.run = &O::xmmToReg<0x55, false, true>;
                break;
            case 0x56:
                e.run = &O::xmmToReg<0x56, false, true>;
                break;
            case 0x57:
                e.run = &O::xmmToReg<0x57, false, true>;
                break;
            case 0x11:
                e.run = &O::xmmFromReg<false, false>;
                break;
            case 0x29:
                e.run = &O::xmmFromReg<false, true>;
                break;
            default:
                break;
            }
        } else if (form == 0x66) {
            switch (op) {
            case 0x10:
                e.run = &O::xmmToReg<0x10, true, false>;
                break;
            case 0x28:
                e.run = &O::xmmToReg<0x28, true, true>;
                break;
            case 0x6f:
                e.run = &O::xmmToReg<0x6f, true, true>;
                break;
            case 0x54:
                e.run = &O::xmmToReg<0x54, true, true>;
                break;
            case 0x55:
                e.run = &O::xmmToReg<0x55, true, true>;
                break;
            case 0x56:
                e.run = &O::xmmToReg<0x56, true, true>;
                break;
            case 0x57:
                e.run = &O::xmmToReg<0x57, true, true>;
                break;
            case 0xef:
                e.run = &O::xmmToReg<0xef, true, true>;
                break;
            case 0x11:
                e.run = &O::xmmFromReg<true, false>;
                break;
            case 0x29:
            case 0x7f:
                e.run = &O::xmmFromReg<true, true>;
                break;
            default:
                break;
            }
        } else if (form == 0xf3) {
            switch (op) {
            case 0x10:
                e.run = &O::movss<false>;
                break;
            case 0x11:
                e.run = &O::movss<true>;
                break;
            case 0x6f:
                e.run = &O::xmmToReg<0x6f, true, false>;
                break;
            case 0x7f:
                e.run = &O::xmmFromReg<true, false>;
                break;
            default:
                break;
            }
        }
        e.length = uint8_t(i);
        e.ends = false;
        e.simd = true;
        return;
    }
    Handler run = nullptr;
    bool plain = false; // with no handler of its own, still straight on (length i)
    if (twoByte) {
        if (op >= 0x80 && op <= 0x8f) { // Jcc rel32
            e.imm = imm32();
            run = kJcc[op & 15];
        } else if (op >= 0x90 && op <= 0x9f) { // SETcc
            modrm();
            e.sub = op & 15;
            run = &O::setcc;
        } else if (op == 0xb6 || op == 0xbe) { // MOVZX, MOVSX from 8 bits
            modrm();
            run = op == 0xb6 ? bySize(&O::movExtend<1, 2, false>, &O::movExtend<1, 4, false>)
                             : bySize(&O::movExtend<1, 2, true>, &O::movExtend<1, 4, true>);
        } else if (op == 0xb7 || op == 0xbf) {
            modrm();
            run = op == 0xb7 ? &O::movExtend<2, 4, false> : &O::movExtend<2, 4, true>;
        } else if (op == 0xaf) {
            modrm();
            run = bySize(&O::imul<2, false>, &O::imul<4, false>);
        }
    } else if (op < 0x40 && (op & 7) < 6) { // the ALU operations
        const int sub = op >> 3;
        const int size = (op & 1) ? wideIndex : 0;
        sized = true;
        switch (op & 7) {
        case 0:
        case 1:
            modrm();
            run = kAluRmReg[size][sub];
            break;
        case 2:
        case 3:
            modrm();
            run = kAluRegRm[size][sub];
            break;
        default:
            e.imm = (op & 1) ? immOsz() : imm8();
            run = kAluAccImm[size][sub];
            break;
        }
    } else if (op >= 0x40 && op <= 0x4f) { // INC/DEC r
        e.rm = op & 7;
        run = op < 0x48 ? &O::incDecReg<0> : &O::incDecReg<5>;
    } else if (op >= 0x50 && op <= 0x57) {
        e.rm = op & 7;
        run = &O::pushReg;
    } else if (op >= 0x58 && op <= 0x5f) {
        e.rm = op & 7;
        run = &O::popReg;
    } else if (op >= 0x70 && op <= 0x7f) { // Jcc rel8
        e.imm = simm8();
        run = kJcc[op & 15];
    } else if (op >= 0xb0 && op <= 0xb7) {
        e.rm = op & 7;
        e.imm = imm8();
        run = &O::movRegImm<1>;
    } else if (op >= 0xb8 && op <= 0xbf) {
        e.rm = op & 7;
        e.imm = immOsz();
        run = bySize(&O::movRegImm<2>, &O::movRegImm<4>);
    } else if (op >= 0xd8 && op <= 0xdf) { // x87
        modrm();
        plain = true; // none goes elsewhere
        const int r = e.reg;
        if (e.mem) {
            if (op == 0xd8 || op == 0xdc)
                run = kFArithMem[op == 0xdc][r];
            else if ((op == 0xd9 || op == 0xdd) && r == 0)
                run = op == 0xdd ? &O::fLoadMem<true> : &O::fLoadMem<false>;
            else if ((op == 0xd9 || op == 0xdd) && (r == 2 || r == 3))
                run = op == 0xdd ? (r == 3 ? &O::fStoreMem<true, true> : &O::fStoreMem<true, false>)
                                 : (r == 3 ? &O::fStoreMem<false, true> : &O::fStoreMem<false, false>);
            else if (op == 0xdb && r == 0)
                run = &O::fLoadInt;
        } else {
            const uint8_t m = uint8_t(0xc0 | r << 3 | e.rm);
            if (op == 0xd8)
                run = kFArithSt0[r];
            else if ((op == 0xdc || op == 0xde) && r != 2 && r != 3)
                run = kFArithSti[op == 0xde][r];
            else if (op == 0xd9 && r == 0)
                run = &O::fLoadSt;
            else if (op == 0xd9 && r == 1)
                run = &O::fxch;
            else if (op == 0xd9 && m == 0xe0)
                run = &O::fchs;
            else if (op == 0xd9 && m == 0xe1)
                run = &O::fabs;
            else if (op == 0xd9 && m == 0xe8)
                run = &O::fLoadConstant<1>;
            else if (op == 0xd9 && m == 0xee)
                run = &O::fLoadConstant<0>;
            else if (op == 0xdd && (r == 2 || r == 3))
                run = r == 3 ? &O::fStoreSt<true> : &O::fStoreSt<false>;
            else if (op == 0xdf && m == 0xe0)
                run = &O::fnstswAx;
        }
    } else {
        switch (op) {
        case 0x68:
            e.imm = imm32();
            run = &O::pushImm;
            break;
        case 0x6a:
            e.imm = simm8();
            run = &O::pushImm;
            break;
        case 0x69:
        case 0x6b:
            modrm();
            e.imm = op == 0x6b ? simm8() : o16 ? uint32_t(int32_t(int16_t(imm16()))) : imm32();
            run = bySize(&O::imul<2, true>, &O::imul<4, true>);
            break;
        case 0x80:
        case 0x81:
        case 0x83:
            modrm();
            e.imm = op == 0x80 ? imm8() : op == 0x81 ? immOsz() : simm8();
            run = kAluRmImm[op == 0x80 ? 0 : wideIndex][e.reg];
            sized = true;
            break;
        case 0x84:
            modrm();
            run = &O::testRmReg<1>;
            break;
        case 0x85:
            modrm();
            run = bySize(&O::testRmReg<2>, &O::testRmReg<4>);
            break;
        case 0x88:
            modrm();
            run = &O::movRmReg<1>;
            break;
        case 0x89:
            modrm();
            run = bySize(&O::movRmReg<2>, &O::movRmReg<4>);
            break;
        case 0x8a:
            modrm();
            run = &O::movRegRm<1>;
            break;
        case 0x8b:
            modrm();
            run = bySize(&O::movRegRm<2>, &O::movRegRm<4>);
            break;
        case 0x8d:
            modrm();
            if (e.mem)
                run = &O::lea;
            break;
        case 0x90:
            run = &O::nop;
            break;
        case 0x99:
            run = &O::cdq;
            break;
        case 0xa0: // MOV AL/EAX, moffs; MOV moffs, AL/EAX
        case 0xa1:
        case 0xa2:
        case 0xa3:
            e.mem = true;
            e.reg = EAX;
            e.disp = imm32();
            run = op == 0xa0   ? &O::movRegRm<1>
                  : op == 0xa1 ? bySize(&O::movRegRm<2>, &O::movRegRm<4>)
                  : op == 0xa2 ? &O::movRmReg<1>
                               : bySize(&O::movRmReg<2>, &O::movRmReg<4>);
            break;
        case 0xa8:
            e.imm = imm8();
            run = &O::testAccImm<1>;
            break;
        case 0xa9:
            e.imm = immOsz();
            run = bySize(&O::testAccImm<2>, &O::testAccImm<4>);
            break;
        case 0xc0:
        case 0xc1:
        case 0xd0:
        case 0xd1:
        case 0xd2:
        case 0xd3: {
            modrm();
            e.sub = e.reg;
            const bool wide = op & 1;
            if (op <= 0xd1) {
                e.imm = op <= 0xc1 ? imm8() : 1;
                run = wide ? bySize(&O::shiftImm<2>, &O::shiftImm<4>) : &O::shiftImm<1>;
            } else {
                run = wide ? bySize(&O::shiftCl<2>, &O::shiftCl<4>) : &O::shiftCl<1>;
            }
            break;
        }
        case 0xc2:
            e.imm = imm16();
            run = &O::ret;
            break;
        case 0xc3:
            run = &O::ret;
            break;
        case 0xc6:
            modrm();
            e.imm = imm8();
            run = &O::movRmImm<1>;
            break;
        case 0xc7:
            modrm();
            e.imm = immOsz();
            run = bySize(&O::movRmImm<2>, &O::movRmImm<4>);
            break;
        case 0xc9:
            run = &O::leave;
            break;
        case 0xe8:
            e.imm = imm32();
            run = &O::call;
            break;
        case 0xe9:
            e.imm = imm32();
            run = &O::jmp;
            break;
        case 0xeb:
            e.imm = simm8();
            run = &O::jmp;
            break;
        case 0xf6:
        case 0xf7:
            modrm();
            if (e.reg <= 1) { // TEST r/m, imm
                e.imm = op == 0xf6 ? imm8() : immOsz();
                run = op == 0xf6 ? &O::testRmImm<1> : bySize(&O::testRmImm<2>, &O::testRmImm<4>);
            } else {
                plain = true; // NOT, NEG, MUL, IMUL, DIV, IDIV
            }
            break;
        case 0xfe:
            modrm();
            if (e.reg <= 1)
                run = e.reg ? &O::incDecRm<5, 1> : &O::incDecRm<0, 1>;
            break;
        case 0xff:
            modrm();
            switch (e.reg) {
            case 0:
            case 1:
                run = bySize(e.reg ? &O::incDecRm<5, 2> : &O::incDecRm<0, 2>,
                             e.reg ? &O::incDecRm<5, 4> : &O::incDecRm<0, 4>);
                break;
            case 2:
                run = &O::callRm;
                break;
            case 4:
                run = &O::jmpRm;
                break;
            case 6:
                run = &O::pushRm;
                break;
            default:
                break;
            }
            break;
        default:
            break;
        }
    }
    if (!run && plain) {
        straight();
        return;
    }
    if (!run || (o16 && !sized)) {
        fromBytes();
        return;
    }
    e.run = run;
    e.length = uint8_t(i);
    e.ends = run == &O::call || run == &O::callRm || run == &O::jmp || run == &O::jmpRm || run == &O::ret;
    for (Handler j : kJcc)
        e.ends = e.ends || run == j;
}

} // namespace reluva::x86
