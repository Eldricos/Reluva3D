// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/jit.h"
#include "emulation/x86/jit_emitter.h"

#include <array>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <utility>

#if defined(RELUVA_JIT_WINDOWS)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace reluva::x86 {

namespace {

using Mem = Emitter::Mem;

// The host register each of the program's has in a block (EAX to EDI).
// rax, rcx, rdx and r11 are for the code's own use.
constexpr int kHost[8] = {kR8, kR9, kR10, kRsi, kRdi, kRbp, kR14, kR15};
// Where the frame has 8 bytes to spare, from rsp.
constexpr int kRsp = 4;
constexpr int32_t kSpare = 80;

constexpr uint32_t kCf = 0x1;
constexpr uint32_t kPf = 0x4;
constexpr uint32_t kAf = 0x10;
constexpr uint32_t kZf = 0x40;
constexpr uint32_t kSf = 0x80;
constexpr uint32_t kOf = 0x800;
constexpr uint32_t kAllFlags = kCf | kPf | kAf | kZf | kSf | kOf;

// The host's conditions, for Emitter::jump.
constexpr uint8_t kBelow = 0x2;
constexpr uint8_t kEqual = 0x4;
constexpr uint8_t kNotEqual = 0x5;
constexpr uint8_t kAbove = 0x7;

bool isFlagless(Jit::Kind kind) {
    using K = Jit::Kind;
    switch (kind) {
    case K::kCall:
    case K::kAlu:
    case K::kSetcc:
    case K::kDoubleShift:
    case K::kJcc:
    case K::kJmp:
    case K::kCallRel:
    case K::kJmpRm:
    case K::kCallRm:
    case K::kRet:
        return false;
    default: // IMUL and MUL set only CF and OF
        return true;
    }
}

} // namespace

/**
 * Makes one block's code. Within it the program's registers and the x87
 * stack are in the host's, loaded when first read and written back where
 * something else may read them: before a handler, at the block's end, and
 * at a fault (by code of its own, out of the way in the cold part of the
 * buffer, for what had changed by then).
 */
struct Jit::BlockCompiler {
    /** What precision control rounds to: known while nothing may have changed it since the block's start. */
    enum class Precision { kSingle, kDouble, kUnknown };
    /**
     * An x87 register, by its place from the block's first top. In `xmm` if
     * that isn't -1: as a float whose value it is (`single`), perhaps a
     * signalling NaN (`raw`: as it was loaded), or a double.
     */
    struct Slot {
        int8_t xmm = -1;
        bool dirty = false;
        bool single = false;
        bool raw = false;
    };
    enum class Tag : uint8_t { kAsWas, kFull, kEmpty };

    const Layout &layout;
    const uint8_t *dispatch;
    Link *links;
    const uint8_t *copies;
    size_t entrySize;
    const Op *ops;
    int count;
    uint32_t end;
    Emitter w;
    Emitter cold;

    // Each bit a register's.
    uint32_t loaded = 0;
    uint32_t dirty = 0;
    std::array<Slot, 8> slots{};
    std::array<Tag, 8> tags{};
    int top = 0; // from the block's first, 0 to 7
    Precision precision = Precision::kUnknown;

    static constexpr int kCpu = kRbx;
    Mem field(size_t offset) const { return {kCpu, int32_t(offset)}; }
    Mem regField(int r) const { return field(layout.reg + 4 * size_t(r)); }
    static void storeImm(Emitter &e, const Mem &m, uint32_t v) { e.ins(0, {0xc7}, 0, m), e.u32(v); }

    // The program's registers.

    int use(int r) {
        if (!(loaded >> r & 1)) {
            w.ins(0, {0x8b}, kHost[r], regField(r));
            loaded |= 1u << r;
        }
        return kHost[r];
    }
    /** To be written whole. */
    int define(int r) {
        loaded |= 1u << r;
        dirty |= 1u << r;
        return kHost[r];
    }
    int modify(int r) {
        use(r);
        dirty |= 1u << r;
        return kHost[r];
    }
    /** A register with the value of r (of `size` bytes) in its low part: its own, or `scratch` for AH to BH. */
    int value(int r, int size, int scratch) {
        if (size != 1 || r < 4)
            return use(r);
        w.mov(scratch, use(r - 4));
        shift(5, scratch, 8);
        return scratch;
    }
    /** r <- the low `size` bytes of `from` (to AH to BH by edx). */
    void assign(int r, int from, int size) {
        if (size == 4) {
            w.mov(define(r), from);
        } else if (size == 2) {
            w.ins(0x66, {0x8b}, modify(r), from);
        } else if (r < 4) {
            w.ins(0, {0x8a}, modify(r), from, false, true);
        } else {
            const int host = modify(r - 4);
            w.ins(0, {0x0f, 0xb6}, kRdx, from, false, true);
            shift(4, kRdx, 8);
            w.ins(0, {0x81}, 4, host), w.u32(0xffff00ffu);
            w.ins(0, {0x0b}, host, kRdx);
        }
    }
    /** `op` 4 SHL, 5 SHR, 7 SAR. */
    void shift(int op, int host, int by) { w.ins(0, {0xc1}, op, host), w.u8(uint8_t(by)); }

    // Writing back, for whatever reads the Cpu.

    /** As things now are, which it leaves known: rax, rcx and xmm0 go, and the host's flags. */
    void writeBack(Emitter &e) const {
        for (int r = 0; r < 8; ++r)
            if (dirty >> r & 1)
                e.ins(0, {0x89}, kHost[r], regField(r));
        writeBackFpu(e);
    }
    void writeBackFpu(Emitter &e) const {
        uint32_t filled = 0;
        uint32_t emptied = 0;
        bool any = top != 0;
        for (size_t k = 0; k < 8; ++k) {
            filled |= uint32_t(tags[k] == Tag::kFull) << k;
            emptied |= uint32_t(tags[k] == Tag::kEmpty) << k;
            any = any || slots[k].dirty;
        }
        if (!any && !filled && !emptied)
            return;
        e.ins(0, {0x0f, 0xb6}, kRcx, field(layout.fpuTop)); // movzx ecx, byte [top]
        for (int k = 0; k < 8; ++k) {
            const Slot &s = slots[size_t(k)];
            if (!s.dirty)
                continue;
            int from = s.xmm;
            if (s.single) {
                e.ins(0, {0x0f, 0x28}, 0, from); // movaps
                e.ins(0xf3, {0x0f, 0x5a}, 0, 0); // cvtss2sd
                from = 0;
            }
            e.ins(0xf2, {0x0f, 0x11}, from, fpuHome(e, k)); // movsd
        }
        const auto rotated = [&](uint32_t mask, uint8_t op) {
            e.movImm(kRax, mask);
            e.ins(0, {0xd2}, 0, kRax);                   // rol al, cl
            e.ins(0, {op}, kRax, field(layout.fpuTags)); // and/or [tags], al
        };
        if (filled)
            rotated(~filled & 0xffu, 0x20);
        if (emptied)
            rotated(emptied, 0x08);
        if (top) {
            e.ins(0, {0x83}, 0, kRcx), e.u8(uint8_t(top));
            e.ins(0, {0x83}, 4, kRcx), e.u8(7);
            e.ins(0, {0x88}, kRcx, field(layout.fpuTop));
        }
    }
    /** Slot k's place in Cpu::fpu, with the block's first top in ecx; eax goes. */
    Mem fpuHome(Emitter &e, int k) const {
        if (!k)
            return {kCpu, int32_t(layout.fpuRegs), kRcx, 3};
        e.ins(0, {0x8d}, kRax, Mem{kRcx, k}); // lea eax, [rcx + k]
        e.ins(0, {0x83}, 4, kRax), e.u8(7);   // and eax, 7
        return {kCpu, int32_t(layout.fpuRegs), kRax, 3};
    }
    /** Everything back in the Cpu, and only there. */
    void flush() {
        writeBack(w);
        loaded = dirty = 0;
        slots = {};
        tags = {};
        top = 0;
    }

    // Memory.

    /** An operand's address: in a register, or known (`host` -1) and in memory. */
    struct Address {
        int host = -1;
        uint32_t known = 0;
    };
    /** A memory operand as the host's. */
    static Mem at(const Address &a) { return a.host < 0 ? Mem{kR12, int32_t(a.known)} : Mem{kR12, 0, a.host}; }
    /** The parts of the address, as [base + index * scale + disp] of the host's registers. */
    Mem parts(const Op &o) {
        Mem m{-1, int32_t(o.disp)};
        if (o.base >= 0)
            m.base = use(o.base);
        if (o.index >= 0) {
            m.index = use(o.index);
            m.scale = o.scale;
        }
        return m;
    }
    /** `host` <- the address the parts make. */
    void addressTo(int host, const Op &o) {
        const Mem m = parts(o);
        if (m.base < 0 && m.index < 0)
            w.movImm(host, o.disp);
        else if (m.index < 0 && !o.disp)
            w.mov(host, m.base);
        else
            w.ins(0, {0x8d}, host, m);
    }
    /** As CachedOps::address; in eax if it isn't a register's. */
    Address address(const Op &o, int size) {
        if (!o.fs && o.index < 0) {
            if (o.base < 0 && o.disp - 4096u <= layout.span - uint32_t(size) && o.disp <= 0x7fffffffu)
                return {-1, o.disp};
            if (o.base >= 0 && !o.disp)
                return {use(o.base)};
        }
        addressTo(kRax, o);
        if (o.fs)
            w.ins(0, {0x03}, kRax, field(layout.fsBase));
        return {kRax};
    }
    /**
     * Cpu::valid, else the fault, with everything as it is now. Of 8 bytes
     * (the two halves of a double, which the handlers move one by one) the
     * first half is moved first if it can be: `half` has it for a store.
     */
    void check(const Op &o, const Address &a, int size, bool writing, int half = -1) {
        if (a.host < 0)
            return;
        compareValid(w, a.host, size);
        uint8_t *fault = w.jump(kAbove);
        Emitter::patch(fault, cold.at);
        cold.mov(kRax, a.host);
        if (size == 8) {
            compareValid(cold, kRax, 4);
            uint8_t *first = cold.jump(kAbove);
            if (writing) {
                cold.ins(0xf3, {0x0f, 0x11}, half, Mem{kR12, 0, kRax}); // movss
                cold.ins(0, {0xff}, 0, field(layout.epoch));
            }
            cold.ins(0, {0x83}, 0, kRax), cold.u8(4);
            Emitter::patch(first, cold.at);
        }
        cold.ins(0, {0x89}, kRax, Mem{kRsp, kSpare});
        writeBack(cold);
        cold.ins(0, {0x8b}, kR10, Mem{kRsp, kSpare});
        // As the handler would have had them.
        storeImm(cold, field(layout.eip), o.start + o.length);
        storeImm(cold, field(layout.start), o.start);
        cold.bytes(kFirstArgCpu);
        cold.bytes(kSecondArgR10);
        cold.bytes(kThirdArgImm32), cold.u32(uint32_t(size == 8 ? 4 : size) | (writing ? kWriting : 0));
        cold.call(reinterpret_cast<const void *>(layout.memoryFault));
        // It throws: this is never reached, and keeps the return address
        // from being taken for an epilogue's.
        cold.u8(0xcc);
    }
    void compareValid(Emitter &e, int host, int size) const {
        e.ins(0, {0x8d}, kRcx, Mem{host, -4096});                       // lea ecx, [address - 4096]
        e.ins(0, {0x81}, 7, kRcx), e.u32(layout.span - uint32_t(size)); // cmp ecx, span - size
    }
    /** Cpu::notePageWrite: the code epoch on if the page `offset` from the address holds cached code. */
    void mark(const Address &a, int offset = 0) {
        if (a.host < 0) {
            w.ins(0, {0x80}, 7, Mem{kR13, int32_t((a.known + uint32_t(offset)) >> 12)});
        } else {
            if (offset)
                w.ins(0, {0x8d}, kRcx, Mem{a.host, offset});
            else
                w.mov(kRcx, a.host);
            shift(5, kRcx, 12);
            w.ins(0, {0x80}, 7, Mem{kR13, 0, kRcx});
        }
        w.u8(0);
        uint8_t *marked = w.jump(kNotEqual);
        Emitter::patch(marked, cold.at);
        cold.ins(0, {0xff}, 0, field(layout.epoch)); // inc dword [codeEpoch]
        cold.u8(0xe9);
        Emitter::patch(cold.rel32(), w.at);
    }
    /** The operand, checked; eax and ecx go. */
    Mem read(const Op &o, int size) {
        const Address a = address(o, size);
        check(o, a, size, false);
        return at(a);
    }
    /** The operand, checked and marked as written. */
    Mem write(const Op &o, int size, int half = -1) {
        const Address a = address(o, size);
        check(o, a, size, true, half);
        mark(a);
        if (size == 8)
            mark(a, 4);
        return at(a);
    }
    void loadTo(int host, const Mem &m, int size) { // zero-extended
        if (size == 4)
            w.ins(0, {0x8b}, host, m);
        else
            w.ins(0, {0x0f, uint8_t(size == 2 ? 0xb7 : 0xb6)}, host, m);
    }
    void storeFrom(int host, const Mem &m, int size) {
        w.ins(size == 2 ? 0x66 : 0, {uint8_t(size == 1 ? 0x88 : 0x89)}, host, m, false, size == 1);
    }
    void immediate(uint32_t v, int size) {
        w.u8(uint8_t(v));
        if (size > 1)
            w.u8(uint8_t(v >> 8));
        if (size > 2)
            w.u8(uint8_t(v >> 16)), w.u8(uint8_t(v >> 24));
    }
    /** ESP down, then the place to store at (Cpu::push). */
    Mem pushPlace(const Op &o) {
        const int esp = modify(4);
        w.ins(0, {0x8d}, esp, Mem{esp, -4});
        const Address a{esp};
        check(o, a, 4, true);
        mark(a);
        return at(a);
    }
    /** What ESP points at, checked. */
    Mem popPlace(const Op &o) {
        const Address a{use(4)};
        check(o, a, 4, false);
        return at(a);
    }
    void raiseEsp(uint32_t by) {
        const int esp = modify(4);
        w.ins(0, {0x8d}, esp, Mem{esp, int32_t(by)});
    }

    // Flags.

    /**
     * Whether the flags instruction i sets are read: by a later one in the
     * block before one sets them all, or after the block. INC and DEC keep
     * CF, so they read it; ADC and SBB read it; a handler may read any.
     */
    bool flagsRead(int i) const {
        for (int j = i + 1; j < count; ++j) {
            const Op &n = ops[j];
            if (isFlagless(n.kind) || (n.kind == Kind::kAlu && n.alu == 15)) // NOT
                continue;
            if (n.kind == Kind::kDoubleShift)
                return false;
            return n.kind != Kind::kAlu || n.alu == 2 || n.alu == 3 || n.alu == 9 || n.alu == 10;
        }
        return true;
    }
    /**
     * The flags the host's last operation set, into eflags: those in `take`
     * of LAHF's (SF ZF AF PF CF), OF too if `of`, the rest of `clear`
     * cleared. eax is eflags after; ecx and edx go.
     */
    void mergeFlags(uint32_t take, uint32_t clear, bool of) {
        if (of)
            w.ins(0, {0x0f, 0x90}, 0, kRdx, false, true); // seto dl
        w.u8(0x9f);                                       // lahf
        takeFlags(take);
        if (of) {
            w.ins(0, {0x0f, 0xb6}, kRdx, kRdx); // movzx edx, dl
            shift(4, kRdx, 11);
            w.ins(0, {0x0b}, kRcx, kRdx);
        }
        setFlags(clear);
    }
    /** ecx <- those in `take` of the flags LAHF left in AH. */
    void takeFlags(uint32_t take) {
        w.u8(0x0f), w.u8(0xb6), w.u8(0xcc); // movzx ecx, ah
        w.ins(0, {0x81}, 4, kRcx), w.u32(take);
    }
    /** Of eflags, `clear` cleared and ecx set; eax is eflags after. */
    void setFlags(uint32_t clear) {
        w.ins(0, {0x8b}, kRax, field(layout.eflags));
        w.ins(0, {0x81}, 4, kRax), w.u32(~clear);
        w.ins(0, {0x0b}, kRax, kRcx);
        w.ins(0, {0x89}, kRax, field(layout.eflags));
    }
    /** A multiplication's: CF and OF set if it overflowed (the host's OF), or cleared. ecx goes. */
    void mergeOverflow() {
        w.ins(0, {0x0f, 0x90}, 0, kRcx, false, true); // seto cl
        w.ins(0, {0x0f, 0xb6}, kRcx, kRcx);           // movzx ecx, cl
        w.ins(0, {0x69}, kRcx, kRcx), w.u32(kOf | kCf);
        w.ins(0, {0x81}, 4, field(layout.eflags)), w.u32(~(kOf | kCf));
        w.ins(0, {0x09}, kRcx, field(layout.eflags));
    }
    /**
     * The host's ZF clear if condition `cc` (its low bit, which turns it
     * over, apart) holds of eflags, in eax already if `inEax`. ecx goes.
     */
    void testCondition(int cc, bool inEax) {
        if (!inEax)
            w.ins(0, {0x8b}, kRax, field(layout.eflags));
        static constexpr uint32_t kMask[6] = {kOf, kCf, kZf, kCf | kZf, kSf, kPf};
        const int c = cc >> 1;
        if (c < 6) {
            w.u8(0xa9), w.u32(kMask[c]); // test eax, mask
            return;
        }
        w.mov(kRcx, kRax);
        shift(5, kRcx, 4);            // OF to SF's place
        w.ins(0, {0x33}, kRcx, kRax); // SF != OF
        if (c == 7) {
            shift(4, kRax, 1); // ZF to SF's place
            w.ins(0, {0x0b}, kRcx, kRax);
        }
        w.ins(0, {0xf7}, 0, kRcx), w.u32(kSf); // test ecx, SF
    }

    // The x87 unit.

    int slotOf(int i) const { return (top + i) & 7; }
    int freeXmm() const {
        uint32_t used = 1; // xmm0 is for the code's own use
        for (const Slot &s : slots)
            if (s.xmm >= 0)
                used |= 1u << s.xmm;
        int x = 1;
        while (used >> x & 1)
            ++x;
        return x;
    }
    /** st(i), in a register; eax and ecx go. */
    Slot &st(int i) {
        const int k = slotOf(i);
        Slot &s = slots[size_t(k)];
        if (s.xmm < 0) {
            s = {int8_t(freeXmm()), false, false, false};
            w.ins(0, {0x0f, 0xb6}, kRcx, field(layout.fpuTop));
            w.ins(0xf2, {0x0f, 0x10}, s.xmm, fpuHome(w, k));
        }
        return s;
    }
    /** Cpu::fpuPush: the new st(0), its register to be loaded. */
    Slot &push() {
        top = (top - 1) & 7;
        Slot &s = slots[size_t(top)];
        const int8_t xmm = s.xmm >= 0 ? s.xmm : int8_t(freeXmm());
        s = {xmm, true, false, false};
        tags[size_t(top)] = Tag::kFull;
        return s;
    }
    void pop() {
        tags[size_t(top)] = Tag::kEmpty;
        top = (top + 1) & 7;
    }
    void moveXmm(int to, int from) {
        if (to != from)
            w.ins(0, {0x0f, 0x28}, to, from);
    }
    void widen(Slot &s) {
        if (s.single)
            w.ins(0xf3, {0x0f, 0x5a}, s.xmm, s.xmm);
        s.single = s.raw = false;
    }
    /** xmm0 <- the slot's value as a double. */
    void doubleTo0(const Slot &s) {
        moveXmm(0, s.xmm);
        if (s.single)
            w.ins(0xf3, {0x0f, 0x5a}, 0, 0);
    }
    /** Cpu::fpuRound, of a double. */
    void round(Slot &s) {
        if (precision == Precision::kDouble)
            return;
        if (precision == Precision::kSingle) {
            w.ins(0xf2, {0x0f, 0x5a}, s.xmm, s.xmm); // cvtsd2ss
            s.single = true;
            return;
        }
        testPrecision();
        uint8_t *past = w.jump(kNotEqual);
        w.ins(0xf2, {0x0f, 0x5a}, s.xmm, s.xmm);
        w.ins(0xf3, {0x0f, 0x5a}, s.xmm, s.xmm);
        Emitter::patch(past, w.at);
    }
    void testPrecision() { // ZF set for 24 bits
        w.ins(0x66, {0xf7}, 0, field(layout.fpuControl)), w.u8(0x00), w.u8(0x03);
    }
    /** An x87 operation's second operand: a register, or in memory (`xmm` -1). */
    struct Operand {
        int xmm = -1;
        Mem mem{0};
        bool single = false;
    };
    /** The memory operand, checked (an integer one is a double in xmm0). */
    Operand fpuMemory(const Op &o) {
        if (o.form == 1) {
            const Mem m = read(o, o.size);
            if (o.size == 2)
                w.ins(0, {0x0f, 0xbf}, kRdx, m); // movsx edx, word
            else
                w.ins(0, {0x8b}, kRdx, m);
            w.ins(0, {0x0f, 0x57}, 0, 0);       // xorps: what's in it isn't waited for
            w.ins(0xf2, {0x0f, 0x2a}, 0, kRdx); // cvtsi2sd
            return {0};
        }
        return {-1, read(o, o.size), o.size == 4};
    }
    template<typename To>
    void fpuIns(uint8_t prefix, uint8_t op, int xmm, const To &operand) {
        w.ins(prefix, {0x0f, op}, xmm, operand);
    }
    /** s <- s op y, for arith's r (0 ADD, 1 MUL, 4 SUB, 5 SUBR, 6 DIV, 7 DIVR), rounded. */
    void operate(int r, Slot &s, Operand y) {
        static constexpr uint8_t kOp[8] = {0x58, 0x59, 0, 0, 0x5c, 0x5c, 0x5e, 0x5e};
        // Of two floats the float operation rounds as the double one
        // rounded to a float after does: a double has over twice a
        // float's bits, and two more.
        const bool single = precision == Precision::kSingle && s.single && y.single;
        if (!single)
            y = widen(s, y);
        const uint8_t prefix = single ? 0xf3 : 0xf2;
        if (r == 5 || r == 7) { // y op s
            if (y.xmm < 0)
                fpuIns(prefix, 0x10, 0, y.mem);
            else
                moveXmm(0, y.xmm);
            fpuIns(prefix, kOp[r], 0, s.xmm);
            moveXmm(s.xmm, 0);
        } else if (y.xmm < 0)
            fpuIns(prefix, kOp[r], s.xmm, y.mem);
        else
            fpuIns(prefix, kOp[r], s.xmm, y.xmm);
        s.dirty = true;
        s.raw = false;
        if (!single)
            round(s);
    }
    /** `s` made a double, and `y` too (in xmm0, unless it's `s`). */
    Operand widen(Slot &s, const Operand &y) {
        const bool same = y.xmm == s.xmm;
        widen(s);
        if (!y.single)
            return y;
        if (same)
            return {s.xmm};
        if (y.xmm < 0)
            fpuIns(0xf3, 0x10, 0, y.mem);
        else
            moveXmm(0, y.xmm);
        w.ins(0xf3, {0x0f, 0x5a}, 0, 0);
        return {0};
    }
    static Operand operandOf(const Slot &s) { return {s.xmm, {0}, s.single}; }

    void fpuLoad(const Op &o) {
        const Operand y = fpuMemory(o);
        Slot &s = push();
        if (y.xmm >= 0) {
            moveXmm(s.xmm, y.xmm);
            return;
        }
        fpuIns(y.single ? 0xf3 : 0xf2, 0x10, s.xmm, y.mem);
        s.single = s.raw = y.single;
    }
    void fpuStore(const Op &o) {
        // Popped first if it's to be: a fault finds it so.
        const Slot s = st(0);
        int from = s.xmm;
        if (o.size == 8 ? s.single : !s.single || s.raw) {
            doubleTo0(s);
            if (o.size == 4)
                w.ins(0xf2, {0x0f, 0x5a}, 0, 0); // (a signalling NaN is quiet after)
            from = 0;
        }
        if (o.cc)
            pop();
        const Mem m = write(o, o.size, from);
        fpuIns(o.size == 8 ? 0xf2 : 0xf3, 0x11, from, m);
    }
    /** Cpu::fpuInteger of 32 bits, stored, then popped. */
    void fpuStoreInteger(const Op &o) {
        doubleTo0(st(0));
        w.ins(0, {0x0f, 0xb7}, kRcx, field(layout.fpuControl));
        w.ins(0, {0x81}, 4, kRcx), w.u32(0xc00); // rounding control
        uint8_t *other = w.jump(kNotEqual);
        w.ins(0xf2, {0x0f, 0x2d}, kRdx, 0); // cvtsd2si: to the nearest
        uint8_t *const back = w.at;
        Emitter::patch(other, cold.at);
        cold.ins(0, {0x81}, 7, kRcx), cold.u32(0xc00);
        uint8_t *directed = cold.jump(kNotEqual);
        cold.ins(0xf2, {0x0f, 0x2c}, kRdx, 0); // cvttsd2si: towards 0
        cold.u8(0xe9), Emitter::patch(cold.rel32(), back);
        // Down or up: one further than towards 0 where that's the wrong way.
        Emitter::patch(directed, cold.at);
        cold.ins(0xf2, {0x0f, 0x11}, 0, Mem{kRsp, kSpare});
        cold.ins(0xf2, {0x0f, 0x2c}, kRdx, 0, true);
        cold.ins(0xf2, {0x0f, 0x2a}, 0, kRdx, true);
        cold.ins(0, {0x81}, 7, kRcx), cold.u32(0x400);
        uint8_t *up = cold.jump(kNotEqual);
        cold.ins(0x66, {0x0f, 0x2e}, 0, Mem{kRsp, kSpare}); // ucomisd
        uint8_t *downDone = cold.jump(kAbove ^ 1);
        cold.ins(0, {0xff}, 1, kRdx, true);
        cold.u8(0xe9);
        uint8_t *downTo = cold.rel32();
        Emitter::patch(up, cold.at);
        cold.ins(0x66, {0x0f, 0x2e}, 0, Mem{kRsp, kSpare});
        uint8_t *upDone = cold.jump(kBelow ^ 1);
        cold.ins(0, {0xff}, 0, kRdx, true);
        for (uint8_t *to : {downDone, downTo, upDone})
            Emitter::patch(to, cold.at);
        cold.ins(0, {0x63}, kRcx, kRdx, true); // movsxd rcx, edx
        cold.ins(0, {0x3b}, kRcx, kRdx, true);
        cold.u8(0x0f), cold.u8(0x84), Emitter::patch(cold.rel32(), back);
        cold.movImm(kRdx, 0x80000000u); // doesn't fit
        cold.u8(0xe9), Emitter::patch(cold.rel32(), back);

        storeFrom(kRdx, write(o, 4), 4);
        if (o.cc)
            pop();
    }
    /**
     * Cpu::fpuCompare into the status word: C0, C2, C3 where UCOMISD sets
     * CF, PF and ZF (all three unordered), C1 cleared.
     */
    void fpuCompare(const Op &o) {
        Slot &s = st(0); // (first: an address may be where loading it works)
        Operand y;
        if (o.alu) { // FTST
            w.ins(0, {0x0f, 0x57}, 0, 0);
            y = {0, {0}, s.single};
        } else if (o.mem) {
            y = fpuMemory(o);
        } else {
            y = operandOf(st(o.rm));
        }
        const bool single = s.single && y.single;
        if (!single)
            y = widen(s, y);
        const uint8_t prefix = single ? 0 : 0x66; // ucomiss, ucomisd
        if (y.xmm < 0)
            fpuIns(prefix, 0x2e, s.xmm, y.mem);
        else
            fpuIns(prefix, 0x2e, s.xmm, y.xmm);
        w.u8(0x9f); // lahf
        takeFlags(kZf | kPf | kCf);
        shift(4, kRcx, 8);
        w.ins(0, {0x0f, 0xb7}, kRdx, field(layout.fpuStatus));
        w.ins(0, {0x81}, 4, kRdx), w.u32(~0x4700u);
        w.ins(0, {0x0b}, kRdx, kRcx);
        w.ins(0x66, {0x89}, kRdx, field(layout.fpuStatus));
        for (int n = 0; n < o.cc; ++n)
            pop();
    }
    /** The sign turned over, or cleared. */
    void fpuSign(bool clear) {
        Slot &s = st(0);
        // xmm0 <- the sign's bit, or all but it.
        w.ins(0x66, {0x0f, 0x76}, 0, 0); // pcmpeqd
        const uint8_t shiftBits = s.single ? 0x72 : 0x73;
        w.ins(0x66, {0x0f, shiftBits}, clear ? 2 : 6, 0), w.u8(clear ? 1 : s.single ? 31 : 63); // psrl, psll
        w.ins(0, {0x0f, uint8_t(clear ? 0x54 : 0x57)}, s.xmm, 0);                               // andps, xorps
        s.dirty = true;
    }
    void fpuRoot() {
        Slot &s = st(0);
        const bool single = precision == Precision::kSingle && s.single; // as operate()
        if (!single)
            widen(s);
        w.ins(single ? 0xf3 : 0xf2, {0x0f, 0x51}, s.xmm, s.xmm);
        s.dirty = true;
        s.raw = false;
        if (!single)
            round(s);
    }

    // Instructions.

    bool eipSet = false;     // by the last: a handler sets it, and the start
    bool flagsInEax = false; // by the one before

    void arithmetic(const Op &o, int i) {
        const int size = o.size;
        const bool bytes = size == 1;
        const uint8_t wide = bytes ? 0 : 1; // the opcodes' low bit
        const uint8_t prefix = size == 2 ? 0x66 : 0;
        const bool test = o.alu == 8;
        const bool incDec = o.alu == 9 || o.alu == 10;
        const bool isShift = o.alu >= 11 && o.alu <= 13;
        const bool writes = o.alu != 7 && !test;
        const bool setsFlags = o.alu != 15 && flagsRead(i);
        const bool memFirst = o.mem && (o.form == 0 || o.form == 3);
        // The first operand is changed where it is, unless it's AH to BH's.
        const int first = o.form == 1 ? o.reg : o.form == 2 ? 0 : o.rm;
        const bool aside = !memFirst && bytes && first >= 4;
        int second = -1;
        if (o.form == 0)
            second = value(o.reg, size, kRdx);
        else if (o.form == 1 && !o.mem)
            second = value(o.rm, size, kRdx);
        int a = -1;
        Mem m{0};
        if (!memFirst)
            a = aside ? value(first, size, kR11) : writes ? modify(first) : use(first);
        if (memFirst)
            m = writes ? writeBackTo(o, size) : read(o, size);
        else if (o.form == 1 && o.mem)
            m = read(o, size);
        if (o.alu == 2 || o.alu == 3)
            w.ins(0, {0x0f, 0xba}, 4, field(layout.eflags)), w.u8(0); // bt dword [eflags], 0: CF in
        // ModRM's register field `r` with the first operand.
        const auto onFirst = [&](uint8_t op, int r) {
            if (memFirst)
                w.ins(prefix, {op}, r, m, false, bytes);
            else
                w.ins(prefix, {op}, r, a, false, bytes);
        };
        if (isShift) {
            if (setsFlags && o.alu == 12) { // the value before
                if (memFirst)
                    loadTo(kR11, m, 4);
                else
                    w.mov(kR11, a);
            }
            static constexpr uint8_t kShift[3] = {4, 5, 7};
            onFirst(0xc1, kShift[o.alu - 11]), w.u8(uint8_t(o.imm));
            if (setsFlags)
                shiftFlags(o.alu);
            return;
        }
        if (incDec)
            onFirst(uint8_t(0xfe | wide), o.alu == 9 ? 0 : 1);
        else if (o.alu >= 14)
            onFirst(uint8_t(0xf6 | wide), o.alu == 14 ? 3 : 2);
        else if (o.form >= 2 && test)
            onFirst(uint8_t(0xf6 | wide), 0), immediate(o.imm, size);
        else if (o.form >= 2) {
            const int32_t v = size == 2 ? int16_t(o.imm) : int32_t(o.imm);
            if (!bytes && v == int8_t(v))
                onFirst(0x83, o.alu), w.u8(uint8_t(v));
            else
                onFirst(uint8_t(0x80 | wide), o.alu), immediate(o.imm, size);
        } else if (second >= 0)
            onFirst(uint8_t((test ? 0x84 : o.alu << 3) | wide), second);
        else
            w.ins(prefix, {uint8_t(o.alu << 3 | 2 | wide)}, a, m, false, bytes);
        if (setsFlags) {
            if (incDec)
                mergeFlags(kPf | kAf | kZf | kSf, kAllFlags & ~kCf, true); // CF kept
            else if (o.alu == 1 || o.alu == 4 || o.alu == 6 || test)
                mergeFlags(kPf | kZf | kSf, kAllFlags, false); // AF cleared, as the interpreter has it
            else
                mergeFlags(kAllFlags & ~kOf, kAllFlags, true);
            flagsInEax = true;
        }
        if (aside && writes)
            assign(first, kR11, 1);
    }
    /** An operand read and written back: its read's check is its write's too. */
    Mem writeBackTo(const Op &o, int size) {
        const Address a = address(o, size);
        check(o, a, size, false);
        mark(a);
        return at(a);
    }
    /**
     * A shift's by 1 to 31: CF, ZF, SF and PF the host's; AF cleared; OF as
     * Cpu::shift has it: SF ^ CF (SHL), the value's top bit before (SHR, in
     * r11d), clear (SAR).
     */
    void shiftFlags(int alu) {
        w.u8(0x9f); // lahf
        takeFlags(kCf | kPf | kZf | kSf);
        if (alu == 11) {
            w.mov(kRax, kRcx);
            shift(5, kRax, 7); // SF to bit 0
            w.ins(0, {0x33}, kRax, kRcx);
            w.ins(0, {0x83}, 4, kRax), w.u8(1);
            shift(4, kRax, 11);
            w.ins(0, {0x0b}, kRcx, kRax);
        } else if (alu == 12) {
            shift(5, kR11, 31);
            shift(4, kR11, 11);
            w.ins(0, {0x0b}, kRcx, kR11);
        }
        setFlags(kAllFlags);
        flagsInEax = true;
    }
    void doubleShift(const Op &o, int i) {
        const int from = use(o.reg);
        const bool flags = flagsRead(i);
        const std::initializer_list<uint8_t> op = {0x0f, uint8_t(o.cc ? 0xac : 0xa4)};
        // r11d <- the value before, edx after.
        if (o.mem) {
            const Mem m = writeBackTo(o, 4);
            loadTo(kR11, m, 4);
            w.ins(0, op, from, m), w.u8(uint8_t(o.imm));
            loadTo(kRdx, m, 4);
        } else {
            const int to = modify(o.rm);
            w.mov(kR11, to);
            w.ins(0, op, from, to), w.u8(uint8_t(o.imm));
            w.mov(kRdx, to);
        }
        if (!flags)
            return;
        // CF, ZF, SF and PF the host's; AF cleared; OF set if the sign
        // changed, as Cpu::doubleShift has it.
        w.u8(0x9f); // lahf
        takeFlags(kCf | kPf | kZf | kSf);
        w.ins(0, {0x33}, kR11, kRdx);
        shift(5, kR11, 31);
        shift(4, kR11, 11);
        w.ins(0, {0x0b}, kRcx, kR11);
        setFlags(kAllFlags);
        flagsInEax = true;
    }
    void multiply(const Op &o, int i) { // IMUL to a register
        const uint8_t prefix = o.size == 2 ? 0x66 : 0;
        const bool byImmediate = o.form == 3;
        const auto by = [&](const auto &from) {
            const int to = o.size == 4 && byImmediate ? define(o.reg) : modify(o.reg);
            if (byImmediate)
                w.ins(prefix, {0x69}, to, from), immediate(o.imm, o.size);
            else
                w.ins(prefix, {0x0f, 0xaf}, to, from);
        };
        if (o.mem)
            by(read(o, o.size));
        else
            by(use(o.rm));
        if (flagsRead(i))
            mergeOverflow();
    }
    void multiplyWide(const Op &o, int i) {
        const int eax = use(0);
        if (o.mem)
            loadTo(kRcx, read(o, 4), 4);
        else
            w.mov(kRcx, use(o.rm));
        w.mov(kRax, eax);
        w.ins(0, {0xf7}, o.cc ? 5 : 4, kRcx);
        if (flagsRead(i))
            mergeOverflow();
        w.mov(define(0), kRax);
        w.mov(define(2), kRdx);
    }
    void moveFromRm(const Op &o) {
        if (!o.mem) {
            assign(o.reg, value(o.rm, o.size, kRdx), o.size);
            return;
        }
        const Mem m = read(o, o.size);
        if (o.size == 1 && o.reg >= 4) {
            loadTo(kRdx, m, 1);
            assign(o.reg, kRdx, 1);
        } else {
            w.ins(o.size == 2 ? 0x66 : 0, {uint8_t(o.size == 1 ? 0x8a : 0x8b)},
                  o.size == 4 ? define(o.reg) : modify(o.reg), m, false, o.size == 1);
        }
    }
    void moveImmediate(const Op &o) { // to r/m
        const uint8_t prefix = o.size == 2 ? 0x66 : 0;
        const uint8_t op = o.size == 1 ? 0xc6 : 0xc7;
        if (o.mem) {
            w.ins(prefix, {op}, 0, write(o, o.size)), immediate(o.imm, o.size);
        } else if (o.size == 4) {
            w.movImm(define(o.rm), o.imm);
        } else if (o.size == 1 && o.rm >= 4) {
            w.movImm(kRdx, o.imm);
            assign(o.rm, kRdx, 1);
        } else {
            w.ins(prefix, {op}, 0, modify(o.rm), false, o.size == 1), immediate(o.imm, o.size);
        }
    }
    void moveExtended(const Op &o) { // to cc bytes
        const std::initializer_list<uint8_t> op = {0x0f, uint8_t((o.alu ? 0xbe : 0xb6) | (o.size == 2 ? 1 : 0))};
        const auto from = [&](const auto &rm) {
            const int to = o.cc == 4 ? define(o.reg) : kRdx;
            w.ins(0, op, to, rm, false, o.size == 1);
            if (o.cc != 4)
                assign(o.reg, kRdx, o.cc);
        };
        if (o.mem)
            from(read(o, o.size));
        else
            from(value(o.rm, o.size, kRdx));
    }
    /** eip <- `host`, and the instruction's start with it. */
    void goTo(const Op &o, int host) {
        w.ins(0, {0x89}, host, field(layout.eip));
        storeImm(w, field(layout.start), o.start);
        eipSet = true;
    }

    void instruction(const Op &o, int i) {
        const bool flagsLoaded = flagsInEax;
        flagsInEax = false;
        eipSet = false;
        switch (o.kind) {
        case Kind::kAlu:
            arithmetic(o, i);
            break;
        case Kind::kFLoad:
            fpuLoad(o);
            break;
        case Kind::kFLoadSt: {
            const Slot from = st(o.rm); // before the push, which may take its place
            Slot &to = push();
            moveXmm(to.xmm, from.xmm);
            to.single = from.single, to.raw = from.raw;
            break;
        }
        case Kind::kFStore:
            fpuStore(o);
            break;
        case Kind::kFStoreInteger:
            fpuStoreInteger(o);
            break;
        case Kind::kFStoreSt:
            if (o.rm) {
                const Slot &from = st(0);
                Slot &to = slots[size_t(slotOf(o.rm))];
                if (to.xmm < 0)
                    to.xmm = int8_t(freeXmm());
                moveXmm(to.xmm, from.xmm);
                to.dirty = true;
                to.single = from.single, to.raw = from.raw;
            }
            if (o.cc)
                pop();
            break;
        case Kind::kFxch:
            if (o.rm) {
                Slot &a = st(0);
                Slot &b = st(o.rm);
                std::swap(a, b);
                a.dirty = b.dirty = true;
            }
            break;
        case Kind::kFArith: {
            Slot &s = st(0); // (first: an address may be where loading it works)
            operate(o.alu, s, fpuMemory(o));
            break;
        }
        case Kind::kFArithSt0: {
            Slot &s = st(0);
            operate(o.alu, s, operandOf(st(o.rm)));
            break;
        }
        case Kind::kFArithSti: {
            static constexpr int kSwap[8] = {0, 1, 2, 3, 5, 4, 7, 6};
            const Slot &y = st(0);
            operate(kSwap[o.alu], st(o.rm), operandOf(y));
            if (o.cc)
                pop();
            break;
        }
        case Kind::kFCom:
            fpuCompare(o);
            break;
        case Kind::kFSign:
            fpuSign(o.alu != 0);
            break;
        case Kind::kFRoot:
            fpuRoot();
            break;
        case Kind::kFConstant: {
            Slot &s = push();
            if (o.alu) {
                w.movImm(kRax, 0x3f800000); // 1 as a float
                w.ins(0x66, {0x0f, 0x6e}, s.xmm, kRax);
            } else {
                w.ins(0, {0x0f, 0x57}, s.xmm, s.xmm);
            }
            s.single = true;
            break;
        }
        case Kind::kFldcw:
            loadTo(kRdx, read(o, 2), 2);
            w.ins(0x66, {0x89}, kRdx, field(layout.fpuControl));
            precision = Precision::kUnknown;
            break;
        case Kind::kFnstcw:
            loadTo(kRdx, field(layout.fpuControl), 2);
            storeFrom(kRdx, write(o, 2), 2);
            break;
        case Kind::kFnstswAx:
            // AX <- (status & ~(7 << 11)) | top << 11.
            loadTo(kRdx, field(layout.fpuStatus), 2);
            w.ins(0, {0x81}, 4, kRdx), w.u32(~0x3800u);
            loadTo(kRcx, field(layout.fpuTop), 1);
            if (top) {
                w.ins(0, {0x83}, 0, kRcx), w.u8(uint8_t(top));
                w.ins(0, {0x83}, 4, kRcx), w.u8(7);
            }
            shift(4, kRcx, 11);
            w.ins(0, {0x0b}, kRdx, kRcx);
            assign(0, kRdx, 2);
            break;
        case Kind::kJcc: // where the block goes on, see finish()
            flagsInEax = flagsLoaded;
            break;
        case Kind::kSetcc:
            testCondition(o.cc, flagsLoaded);
            w.ins(0, {0x0f, uint8_t((o.cc & 1) ? 0x94 : 0x95)}, 0, kRdx, false, true); // setz/setnz dl
            if (o.mem)
                storeFrom(kRdx, write(o, 1), 1);
            else
                assign(o.rm, kRdx, 1);
            break;
        case Kind::kJmp:
            break;
        case Kind::kCallRel: {
            const Mem m = pushPlace(o);
            storeImm(w, m, o.start + o.length); // the return address
            break;
        }
        case Kind::kJmpRm:
        case Kind::kCallRm: {
            int to = kRdx;
            if (o.mem)
                loadTo(kRdx, read(o, 4), 4);
            else if (o.rm == 4) // (ESP, which the push moves)
                w.mov(kRdx, use(4));
            else
                to = use(o.rm);
            if (o.kind == Kind::kCallRm) {
                const Mem m = pushPlace(o);
                storeImm(w, m, o.start + o.length);
            }
            goTo(o, to);
            break;
        }
        case Kind::kRet:
            loadTo(kRdx, popPlace(o), 4);
            raiseEsp(4 + o.imm);
            goTo(o, kRdx);
            break;
        case Kind::kMovRegRm:
            moveFromRm(o);
            break;
        case Kind::kMovRmReg: {
            const int from = value(o.reg, o.size, kRdx);
            if (o.mem)
                storeFrom(from, write(o, o.size), o.size);
            else
                assign(o.rm, from, o.size);
            break;
        }
        case Kind::kMovRmImm:
            moveImmediate(o);
            break;
        case Kind::kMovRegImm:
            w.movImm(define(o.rm), o.imm);
            break;
        case Kind::kMovExtend:
            moveExtended(o);
            break;
        case Kind::kLea:
            parts(o); // loaded before the register, which may be one of them, is given its value
            addressTo(define(o.reg), o);
            break;
        case Kind::kImul:
            multiply(o, i);
            break;
        case Kind::kMulWide:
            multiplyWide(o, i);
            break;
        case Kind::kDoubleShift:
            doubleShift(o, i);
            break;
        case Kind::kNop:
            break;
        case Kind::kCdq: {
            const int from = use(0);
            const int to = define(2);
            w.mov(to, from);
            shift(7, to, 31);
            break;
        }
        case Kind::kPushReg:
        case Kind::kPushRm: {
            int from = kRdx;
            if (o.kind == Kind::kPushRm && o.mem)
                loadTo(kRdx, read(o, 4), 4);
            else if (o.rm == 4)
                w.mov(kRdx, use(4));
            else
                from = use(o.rm);
            storeFrom(from, pushPlace(o), 4);
            break;
        }
        case Kind::kPushImm: {
            const Mem m = pushPlace(o);
            storeImm(w, m, o.imm);
            break;
        }
        case Kind::kPopReg:
            loadTo(kRdx, popPlace(o), 4);
            raiseEsp(4);
            w.mov(define(o.rm), kRdx);
            break;
        case Kind::kLeave: {
            // As the handler: ESP first, then Cpu::pop.
            const int ebp = use(5);
            w.mov(define(4), ebp);
            loadTo(define(5), popPlace(o), 4);
            raiseEsp(4);
            break;
        }
        case Kind::kCall:
            flush();
            storeImm(w, field(layout.eip), o.start);
            storeImm(w, field(layout.start), o.start);
            w.bytes(kFirstArgCpu);
            w.bytes(kSecondArgImm64), w.u64(reinterpret_cast<uint64_t>(copies + size_t(i) * entrySize));
            w.call(o.handler);
            eipSet = true;
            if (!o.keepsControl)
                precision = Precision::kUnknown;
            break;
        }
    }

    // The block.

    /**
     * On to the next block: straight to its code by a link where its address
     * is known (the code the dispatch last found for it there, if the code
     * epoch hasn't moved since: none of the code's bytes written), else by
     * the dispatch, which reads eip: stored only then, and the last
     * instruction's start with it. (Jumps within the buffer: unwinding from
     * the call before doesn't take them for an epilogue.)
     */
    void link(Link *l, uint32_t target) {
        w.u8(0x48), w.u8(0xb8), w.u64(reinterpret_cast<uint64_t>(l)); // mov rax, link
        w.ins(0, {0x8b}, kRcx, field(layout.epoch));
        w.ins(0, {0x39}, kRcx, Mem{kRax, int32_t(offsetof(Link, epoch))});
        uint8_t *misses[3] = {w.jump(kNotEqual)};
        w.ins(0, {0x80}, 7, field(layout.stop)), w.u8(0);
        misses[1] = w.jump(kNotEqual);
        w.ins(0, {0x8b}, kRdx, Mem{kRax, int32_t(offsetof(Link, code))}, true);
        w.ins(0, {0x8b}, kR8, Mem{kRdx, int32_t(offsetof(Header, count)) - int32_t(sizeof(Header))});
        w.ins(0, {0x03}, kR8, field(layout.executed), true);
        w.ins(0, {0x3b}, kR8, field(layout.runEnd), true);
        misses[2] = w.jump(kAbove);
        w.ins(0, {0x89}, kR8, field(layout.executed), true);
        w.ins(0, {0x89}, kRdx, field(layout.countingCode), true);
        w.u8(0xff), w.u8(0xe2); // jmp rdx
        for (uint8_t *miss : misses)
            Emitter::patch(miss, cold.at);
        storeImm(cold, field(layout.eip), target);
        storeImm(cold, field(layout.start), ops[count - 1].start);
        cold.ins(0, {0x8b}, kR10, kRax, true); // the link, to fill
        cold.u8(0xe9), Emitter::patch(cold.rel32(), dispatch);
    }
    void finish() {
        const Op &last = ops[count - 1];
        const uint32_t after = last.start + last.length;
        if (last.kind == Kind::kJcc) {
            // The x87 unit's writing back takes eax, so after it the flags
            // are read again.
            const uint8_t *const before = w.at;
            writeBackFpu(w);
            testCondition(last.cc, flagsInEax && w.at == before);
            slots = {}, tags = {}, top = 0;
            writeBack(w); // (moves only: the condition stays)
            uint8_t *taken = w.jump((last.cc & 1) ? kEqual : kNotEqual);
            link(&links[0], after);
            Emitter::patch(taken, w.at);
            link(&links[1], after + last.imm);
            return;
        }
        flush();
        if (last.kind == Kind::kJmp || last.kind == Kind::kCallRel) {
            link(&links[0], after + last.imm);
        } else if (!eipSet) {
            link(&links[0], end);
        } else {
            w.ins(0, {0x33}, kR10, kR10); // no link
            w.u8(0xe9), Emitter::patch(w.rel32(), dispatch);
        }
    }
    void body(Precision p) {
        loaded = dirty = 0;
        slots = {};
        tags = {};
        top = 0;
        precision = p;
        flagsInEax = false;
        for (int i = 0; i < count; ++i)
            instruction(ops[i], i);
        finish();
    }
    /** Whether anything in the block rounds as precision control says. */
    bool rounds() const {
        for (int i = 0; i < count; ++i)
            switch (ops[i].kind) {
            case Kind::kFArith:
            case Kind::kFArithSt0:
            case Kind::kFArithSti:
            case Kind::kFRoot:
                return true;
            default:
                break;
            }
        return false;
    }
    void block() {
        if (!rounds()) {
            body(Precision::kUnknown);
            return;
        }
        // One for each precision, by what it is as the block starts.
        testPrecision();
        uint8_t *toDouble = w.jump(kNotEqual);
        body(Precision::kSingle);
        Emitter::patch(toDouble, w.at);
        body(Precision::kDouble);
    }
};

const uint8_t *Jit::compile(const Op *ops, int count, uint32_t end, const void *entries, size_t entrySize) {
    if (!_base)
        return nullptr;
    // More than any instruction takes, in both its block's versions.
    const size_t most = size_t(count) * 640 + 1024;
    const size_t mostCold = size_t(count) * 2048 + 1024;
    const size_t data = (size_t(count) * entrySize + 15) / 16 * 16 + 2 * sizeof(Link);
    if (_used + most > _coldStart || _coldUsed + mostCold > _size || _dataUsed + data > _data.size())
        return nullptr;
    // The entries' copy, then the exits' links.
    uint8_t *copies = _data.data() + _dataUsed;
    std::memcpy(copies, entries, size_t(count) * entrySize);
    Link *links = reinterpret_cast<Link *>(copies + (size_t(count) * entrySize + 15) / 16 * 16);
    links[0] = links[1] = Link{};
    _dataUsed += data;
    // The header, then the code.
    uint8_t *header = _base + _used;
    const Header counted{copies, uint32_t(count), ops[0].start};
    std::memcpy(header, &counted, sizeof counted);
    uint8_t *code = header + sizeof counted;
    BlockCompiler block{_layout, _dispatch, links, copies, entrySize, ops, count, end, {code}, {_base + _coldUsed}};
    block.block();
    _used = (size_t(block.w.at - _base) + 15) & ~size_t(15);
    _coldUsed = size_t(block.cold.at - _base);
#if defined(RELUVA_JIT_WINDOWS)
    FlushInstructionCache(GetCurrentProcess(), code, size_t(block.w.at - code));
#endif
    return code;
}

} // namespace reluva::x86
