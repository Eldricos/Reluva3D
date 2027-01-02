// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/jit.h"
#include "emulation/x86/jit_emitter.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <new>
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
constexpr int kEsp = 4; // the program's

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
constexpr uint8_t kSign = 0x8;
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

/** An operation that gives its first operand a value (Kind::kAlu: all but CMP and TEST). */
bool givesResult(const Jit::Op &o) {
    return o.alu != 7 && o.alu != 8;
}

/** Bytes, from a register's value: [from, to). */
struct Span {
    int32_t from = 0;
    int32_t to = 0;
    bool covers(int32_t at, int size) const { return at >= from && at + size <= to; }
    void add(int32_t at, int size) {
        from = from == to ? at : std::min(from, at);
        to = std::max(to, at + size);
    }
    void move(int32_t by) { from += by, to += by; }
};

// How far from a register's value an access may be to be checked with
// others by it: addresses wrap at 4 GB, and one that did by going up would
// come out in the first page, which the check refuses, as it does one far
// past memory's end, where going down below 0 comes out.
constexpr int32_t kFarthestUp = 4095;
constexpr int32_t kFarthestDown = -(1 << 20);

/** What an instruction reads or writes in memory through its operand. */
struct Access {
    int size = 0; // 0: nothing
    bool write = false;
};
Access accessOf(const Jit::Op &o) {
    using K = Jit::Kind;
    switch (o.kind) {
    case K::kFStore:
    case K::kFStoreInteger:
        return {o.size, true};
    case K::kFnstcw:
        return {2, true};
    case K::kFldcw:
        return {2, false};
    case K::kFLoad:
    case K::kFArith:
        return {o.size, false};
    case K::kLea:
    case K::kCall:
        return {};
    default:
        break;
    }
    if (!o.mem)
        return {};
    switch (o.kind) {
    case K::kMovRmReg:
    case K::kMovRmImm:
    case K::kSetcc:
    case K::kDoubleShift:
        return {o.size, true};
    case K::kAlu:
        return {o.size, (o.form == 0 || o.form == 3) && givesResult(o)};
    default:
        return {o.size, false};
    }
}

/** What an instruction does to one of the program's registers: moves it by a fixed amount, or gives it another value. */
struct Change {
    bool other = false;
    int32_t by = 0;
};
Change changeOf(const Jit::Op &o, int r) {
    using K = Jit::Kind;
    const auto is = [&](int reg, int size) { return (size == 1 ? reg & 3 : reg) == r; };
    switch (o.kind) {
    case K::kCall:
        return {true};
    case K::kMovRegRm:
        return {is(o.reg, o.size)};
    case K::kMovRmReg:
    case K::kMovRmImm:
    case K::kSetcc:
    case K::kDoubleShift:
        return {!o.mem && is(o.rm, o.size)};
    case K::kMovRegImm:
        return {o.rm == r};
    case K::kMovExtend:
    case K::kLea:
    case K::kImul:
        return {o.reg == r};
    case K::kPushReg:
    case K::kPushImm:
    case K::kPushRm:
    case K::kCallRel:
    case K::kCallRm:
        return {false, r == kEsp ? -4 : 0};
    case K::kPopReg:
        return {o.rm == r, r == kEsp ? 4 : 0};
    case K::kLeave:
        return {r == kEsp || r == 5};
    case K::kRet:
        return {r == kEsp};
    case K::kCdq:
        return {r == 2};
    case K::kMulWide:
        return {r == 0 || r == 2};
    case K::kFnstswAx:
        return {r == 0};
    case K::kAlu: {
        if (!givesResult(o) || (o.mem && o.form != 1))
            return {};
        const int first = o.form == 1 ? o.reg : o.form == 2 ? 0 : o.rm;
        if (!is(first, o.size))
            return {};
        if (o.size == 4 && o.form >= 2 && (o.alu == 0 || o.alu == 5))
            return {false, int32_t(o.alu ? 0u - o.imm : o.imm)};
        if (o.size == 4 && (o.alu == 9 || o.alu == 10))
            return {false, o.alu == 9 ? 1 : -1};
        return {true};
    }
    default:
        return {};
    }
}

} // namespace

/**
 * Makes one block's code. Within it the program's registers and the x87
 * stack are in the host's, loaded when first read and written back where
 * something else may read them: before a handler, at the block's end, and
 * before an instruction that's to be run from its bytes (by code of its
 * own, out of the way in the cold part of the buffer, for what had changed
 * by then).
 *
 * Accesses through the same register are checked together, by the first of
 * them: all are sure to be made if nothing faults, and if the check fails
 * the first is run from its bytes, and what's after it is another block.
 * ESP's moves are added up, and made where its value is wanted.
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
    const uint8_t *leave;
    const uint8_t *fromBytes;
    Header *header;
    Link *links;
    const uint8_t *copies;
    size_t entrySize;
    const Op *ops;
    int count;
    uint32_t end;
    Emitter w;
    Emitter cold;
    Emitter other; // for the version that knows less
    uint8_t firstTop;
    uint16_t control;

    // Each bit a register's.
    uint32_t loaded = 0;
    uint32_t dirty = 0;
    std::array<Slot, 8> slots{};
    std::array<Tag, 8> tags{};
    int top = 0;    // from the block's first, 0 to 7
    int known = -1; // the unit's top where `top` counts from; -1: only the Cpu knows
    Precision precision = Precision::kUnknown;
    int32_t espBy = 0;            // what ESP is past its host register's value
    std::array<Span, 8> valid{};  // from each host register's value, what's been checked
    std::array<Span, 8> marked{}; // and been marked as written (mark())

    static constexpr int kCpu = kRbx;
    Mem field(size_t offset) const { return {kCpu, int32_t(offset) - layout.base()}; }
    Mem regField(int r) const { return field(layout.reg + 4 * size_t(r)); }
    static void storeImm(Emitter &e, const Mem &m, uint32_t v) { e.ins(0, {0xc7}, 0, m), e.u32(v); }

    // The program's registers.

    /** In its host register, which for ESP is espBy short of it. */
    int load(int r) {
        if (!(loaded >> r & 1)) {
            w.ins(0, {0x8b}, kHost[r], regField(r));
            loaded |= 1u << r;
        }
        return kHost[r];
    }
    int use(int r) {
        load(r);
        if (r == kEsp && espBy) {
            w.ins(0, {0x8d}, kHost[r], Mem{kHost[r], espBy}); // lea: the host's flags stay
            moved(r, std::exchange(espBy, 0));
        }
        return kHost[r];
    }
    /** To be written whole. */
    int define(int r) {
        loaded |= 1u << r;
        dirty |= 1u << r;
        if (r == kEsp)
            espBy = 0;
        valid[size_t(r)] = marked[size_t(r)] = {};
        return kHost[r];
    }
    int modify(int r) {
        use(r);
        return define(r);
    }
    /** The host register's value is now `by` more. */
    void moved(int r, int32_t by) {
        for (auto *spans : {&valid, &marked}) {
            Span &s = (*spans)[size_t(r)];
            if (by > kFarthestUp || by < kFarthestDown)
                s = {};
            s.move(-by);
        }
    }
    void moveEsp(int32_t by) {
        load(kEsp);
        dirty |= 1u << kEsp;
        espBy += by;
        if (espBy > kFarthestUp || espBy < kFarthestDown)
            use(kEsp);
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
        writeBackRegisters(e);
        writeBackFpu(e);
    }
    /** Of these, rcx alone, and no flag. */
    void writeBackRegisters(Emitter &e) const {
        for (int r = 0; r < 8; ++r)
            if (dirty >> r & 1) {
                int from = kHost[r];
                if (r == kEsp && espBy) {
                    from = kRcx;
                    e.ins(0, {0x8d}, from, Mem{kHost[r], espBy}); // lea
                }
                e.ins(0, {0x89}, from, regField(r));
            }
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
        if (known < 0)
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
        if (known >= 0) {
            const auto turned = [&](uint32_t mask) { return uint8_t(mask << known | mask >> (8 - known)); };
            if (filled)
                e.ins(0, {0x80}, 4, field(layout.fpuTags)), e.u8(uint8_t(~turned(filled)));
            if (emptied)
                e.ins(0, {0x80}, 1, field(layout.fpuTags)), e.u8(turned(emptied));
            if (top)
                e.ins(0, {0xc6}, 0, field(layout.fpuTop)), e.u8(uint8_t((known + top) & 7));
            return;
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
    /** Slot k's place in Cpu::fpu; unless the top's known, with the block's first in ecx, and eax goes. */
    Mem fpuHome(Emitter &e, int k) const {
        const Mem first = field(layout.fpuRegs);
        if (known >= 0)
            return {kCpu, first.disp + 8 * ((known + k) & 7)};
        if (!k)
            return {kCpu, first.disp, kRcx, 3};
        e.ins(0, {0x8d}, kRax, Mem{kRcx, k}); // lea eax, [rcx + k]
        e.ins(0, {0x83}, 4, kRax), e.u8(7);   // and eax, 7
        return {kCpu, first.disp, kRax, 3};
    }
    /** Everything back in the Cpu, and only there. */
    void flush() {
        writeBack(w);
        loaded = dirty = 0;
        espBy = 0;
        valid = marked = {};
        if (known >= 0)
            known = (known + top) & 7;
        slots = {};
        tags = {};
        top = 0;
    }

    // Memory.

    /** The parts of an address, as [base + index * scale + disp] of the host's registers. */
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
    /**
     * Instruction i's operand in memory, checked, and marked if it's
     * written. To be asked for before the instruction changes anything, as
     * it's run from its bytes if the check fails; eax and ecx go.
     */
    Mem place(const Op &o, int i) {
        const Access access = accessOf(o);
        const int size = access.size;
        if (o.reg == kEsp && espBy) // (wanted itself: its host register isn't to move after)
            use(kEsp);
        if (o.index < 0 && !o.fs) {
            if (o.base < 0) {
                if (o.disp - 4096u <= layout.span - uint32_t(size) && o.disp <= 0x7fffffffu) {
                    if (access.write)
                        markFixed(o.disp, size);
                    return {kR12, int32_t(o.disp)};
                }
            } else if (isJustBy(o, o.base))
                return through(o.base, int32_t(o.disp), size, access.write, i);
        }
        addressTo(kRax, o);
        if (o.fs)
            w.ins(0, {0x03}, kRax, field(layout.fsBase));
        check(kRax, {0, size}, i);
        if (access.write)
            mark(kRax, {0, size});
        return {kR12, 0, kRax};
    }
    /** Whether an operand is at r's value and a little. */
    static bool isJustBy(const Op &o, int r) {
        return o.base == r && o.index < 0 && !o.fs && int32_t(o.disp) <= kFarthestUp &&
               int32_t(o.disp) >= kFarthestDown;
    }
    /** What's at register r's value and `at`. */
    Mem through(int r, int32_t at, int size, bool write, int i) {
        const int host = load(r);
        if (r == kEsp) {
            if (at + espBy > kFarthestUp || at + espBy < kFarthestDown)
                use(r);
            at += espBy;
        }
        Span &checked = valid[size_t(r)];
        Span &written = marked[size_t(r)];
        const bool checks = !checked.covers(at, size);
        const bool marks = write && !written.covers(at, size);
        if (checks || marks) {
            Span all;
            Span writes;
            ahead(r, i, at, size, write, all, writes);
            if (checks) {
                check(host, all, i);
                checked = all;
            }
            if (marks) {
                mark(host, writes);
                written = writes;
            }
        }
        return {kR12, at, host};
    }
    /**
     * From r's host register's value, what instruction i, which is at `at`,
     * and those after it read and write through r before it has another.
     */
    void ahead(int r, int i, int32_t at, int size, bool write, Span &all, Span &writes) const {
        const auto add = [&](int32_t a, int bytes, bool w) {
            // (A page's marks are looked up at both ends of what's written.)
            if (a > kFarthestUp || a < kFarthestDown || std::max(all.to, a + bytes) - std::min(all.from, a) > 4096)
                return;
            all.add(a, bytes);
            if (w)
                writes.add(a, bytes);
        };
        all.add(at, size);
        if (write)
            writes.add(at, size);
        int32_t by = r == kEsp ? espBy : 0;
        for (int j = i; j < count; ++j) {
            const Op &o = ops[j];
            if (const Access a = accessOf(o); a.size && isJustBy(o, r))
                add(int32_t(o.disp) + by, a.size, a.write);
            switch (o.kind) {
            case Kind::kPushReg:
            case Kind::kPushImm:
            case Kind::kPushRm:
            case Kind::kCallRel:
            case Kind::kCallRm:
                if (r == kEsp)
                    add(by - 4, 4, true);
                break;
            case Kind::kPopReg:
            case Kind::kRet:
                if (r == kEsp)
                    add(by, 4, false);
                break;
            case Kind::kLeave:
                if (r == 5)
                    add(by, 4, false);
                break;
            default:
                break;
            }
            const Change c = changeOf(o, r);
            if (c.other || c.by > kFarthestUp || c.by < kFarthestDown)
                break;
            by += c.by;
            if (by > kFarthestUp || by < kFarthestDown)
                break;
        }
    }
    /** Cpu::valid of what's at the host register's value, else instruction i is run from its bytes. */
    void check(int host, const Span &s, int i) {
        w.ins(0, {0x8d}, kRcx, Mem{host, s.from - 4096});
        w.ins(0, {0x81}, 7, kRcx), w.u32(layout.span - uint32_t(s.to - s.from));
        Emitter::patch(w.jump(kAbove), cold.at);
        writeBack(cold);
        storeImm(cold, field(layout.start), ops[i].start);
        cold.relative({0x8d}, kRax, header, true); // lea rax, [header]
        cold.jumpTo(fromBytes);
    }
    /** Cpu::notePageWrite: the code epoch on if a page written to holds cached code. */
    void mark(int host, const Span &s) {
        markAt(Mem{host, s.from});
        if (s.to - s.from > 4)
            markAt(Mem{host, s.to - 1});
    }
    void markAt(const Mem &address) {
        if (address.disp)
            w.ins(0, {0x8d}, kRcx, address);
        else
            w.mov(kRcx, address.base);
        shift(5, kRcx, 12);
        markPage(Mem{kR13, 0, kRcx});
    }
    void markFixed(uint32_t address, int size) {
        markPage(Mem{kR13, int32_t(address >> 12)});
        if (size == 8 && (address + 4) >> 12 != address >> 12)
            markPage(Mem{kR13, int32_t((address + 4) >> 12)});
    }
    void markPage(const Mem &page) {
        w.ins(0, {0x80}, 7, page), w.u8(0);
        Emitter::patch(w.jump(kNotEqual), cold.at);
        cold.ins(0, {0xff}, 0, field(layout.epoch)); // inc dword [codeEpoch]
        cold.jumpTo(w.at);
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
    /** Where a push puts its word, with ESP moved there. */
    Mem pushed(int i) {
        const Mem m = through(kEsp, -4, 4, true, i);
        moveEsp(-4);
        return m;
    }
    /** What ESP points at. */
    Mem popped(int i) { return through(kEsp, 0, 4, false, i); }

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
    // EFLAGS' low byte is as LAHF gives the host's, and OF is in the next.
    Mem lowFlags() const { return field(layout.eflags); }
    Mem highFlags() const { return field(layout.eflags + 1); }
    static constexpr uint8_t kHighOf = kOf >> 8;

    /** What of the host's flags AH (SAHF) and AL (OF, as kHighOf) still have of the program's. */
    enum class Held { kNone, kLow, kAll };
    Held held = Held::kNone; // from the instruction before
    Held holds = Held::kNone;

    /** AH's flags and OF, in AL as kHighOf if `of`, else clear, into eflags. */
    void storeFlags(bool of) {
        w.ins(0, {0x88}, 4, lowFlags()); // mov [], ah
        w.ins(0, {0x80}, 4, highFlags()), w.u8(uint8_t(~kHighOf));
        if (of)
            w.ins(0, {0x08}, kRax, highFlags());
        holds = of ? Held::kAll : Held::kLow;
    }
    void lahf() { w.u8(0x9f); }
    void andAh(uint8_t with) { w.u8(0x80), w.u8(0xe4), w.u8(with); }
    /** AL <- the host's OF, and AH the others'. */
    void takeFlags() {
        lahf();
        w.ins(0, {0x0f, 0x90}, 0, kRax, false, true); // seto al
        w.ins(0, {0xc0}, 4, kRax), w.u8(3);           // shl al, 3
    }
    /** A multiplication's: CF and OF set if it overflowed (the host's OF), or cleared. ecx goes. */
    void mergeOverflow() {
        w.ins(0, {0x0f, 0x90}, 0, kRcx, false, true); // seto cl
        w.ins(0, {0x80}, 4, lowFlags()), w.u8(uint8_t(~kCf));
        w.ins(0, {0x08}, kRcx, lowFlags());
        w.ins(0, {0xc0}, 4, kRcx), w.u8(3);
        w.ins(0, {0x80}, 4, highFlags()), w.u8(uint8_t(~kHighOf));
        w.ins(0, {0x08}, kRcx, highFlags());
    }
    /**
     * The program's condition `cc` as one of the host's, which it gives:
     * of its own flags, if `from` has them, else worked out. ecx goes, and
     * eax unless it has them.
     */
    uint8_t condition(int cc, Held from) {
        const int c = cc >> 1;
        if (from != Held::kNone) {
            if (from == Held::kAll && (!c || c >= 6))
                w.u8(0x04), w.u8(0x80 - kHighOf); // add al: OF if it's there
            else if (!c || c >= 6)
                w.ins(0, {0x84}, kRax, kRax); // test al, al: none
            w.u8(0x9e);                       // sahf
            return uint8_t(cc);
        }
        const auto holdsIf = [&](uint8_t host) { return uint8_t(host ^ (cc & 1)); };
        static constexpr uint32_t kMask[6] = {kOf >> 8, kCf, kZf, kCf | kZf, kSf, kPf};
        if (c < 6) {
            w.ins(0, {0xf6}, 0, c ? lowFlags() : highFlags()), w.u8(uint8_t(kMask[c]));
            return holdsIf(kNotEqual);
        }
        w.ins(0, {0x0f, 0xb6}, kRcx, highFlags());
        shift(4, kRcx, 4);                  // OF to SF's place
        w.ins(0, {0x32}, kRcx, lowFlags()); // SF != OF
        if (c == 7) {
            w.ins(0, {0x0f, 0xb6}, kRax, lowFlags());
            shift(4, kRax, 1); // ZF to SF's place
            w.ins(0, {0x0b}, kRcx, kRax);
        }
        w.ins(0, {0x84}, kRcx, kRcx); // test cl, cl
        return holdsIf(kSign);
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
    /** st(i), in a register; eax and ecx go, unless the top's known. */
    Slot &st(int i) {
        const int k = slotOf(i);
        Slot &s = slots[size_t(k)];
        if (s.xmm < 0) {
            s = {int8_t(freeXmm()), false, false, false};
            if (known < 0)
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
    Operand fpuMemory(const Op &o, int i) {
        if (o.form == 1) {
            const Mem m = place(o, i);
            if (o.size == 2)
                w.ins(0, {0x0f, 0xbf}, kRdx, m); // movsx edx, word
            else
                w.ins(0, {0x8b}, kRdx, m);
            w.ins(0, {0x0f, 0x57}, 0, 0);       // xorps: what's in it isn't waited for
            w.ins(0xf2, {0x0f, 0x2a}, 0, kRdx); // cvtsi2sd
            return {0};
        }
        return {-1, place(o, i), o.size == 4};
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

    void fpuLoad(const Op &o, int i) {
        const Operand y = fpuMemory(o, i);
        Slot &s = push();
        if (y.xmm >= 0) {
            moveXmm(s.xmm, y.xmm);
            return;
        }
        fpuIns(y.single ? 0xf3 : 0xf2, 0x10, s.xmm, y.mem);
        s.single = s.raw = y.single;
    }
    void fpuStore(const Op &o, int i) {
        const Slot s = st(0);
        int from = s.xmm;
        if (o.size == 8 ? s.single : !s.single || s.raw) {
            doubleTo0(s);
            if (o.size == 4)
                w.ins(0xf2, {0x0f, 0x5a}, 0, 0); // (a signalling NaN is quiet after)
            from = 0;
        }
        const Mem m = place(o, i);
        if (o.cc)
            pop();
        fpuIns(o.size == 8 ? 0xf2 : 0xf3, 0x11, from, m);
    }
    /** Cpu::fpuInteger of 32 bits, stored, then popped. */
    void fpuStoreInteger(const Op &o, int i) {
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

        storeFrom(kRdx, place(o, i), 4);
        if (o.cc)
            pop();
    }
    /**
     * Cpu::fpuCompare into the status word: C0, C2, C3 where UCOMISD sets
     * CF, PF and ZF (all three unordered), C1 cleared.
     */
    void fpuCompare(const Op &o, int i) {
        Slot &s = st(0); // (first: an address may be where loading it works)
        Operand y;
        if (o.alu) { // FTST
            w.ins(0, {0x0f, 0x57}, 0, 0);
            y = {0, {0}, s.single};
        } else if (o.mem) {
            y = fpuMemory(o, i);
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
        // The three are where LAHF has the host's, in the word's high byte.
        lahf();
        andAh(kZf | kPf | kCf);
        const Mem high = field(layout.fpuStatus + 1);
        w.ins(0, {0x80}, 4, high), w.u8(uint8_t(~0x47u));
        w.ins(0, {0x08}, 4, high); // or [], ah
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

    bool eipSet = false; // by the last: a handler sets it, and the start

    void arithmetic(const Op &o, int i) {
        const int size = o.size;
        const bool bytes = size == 1;
        const uint8_t wide = bytes ? 0 : 1; // the opcodes' low bit
        const uint8_t prefix = size == 2 ? 0x66 : 0;
        const bool test = o.alu == 8;
        const bool incDec = o.alu == 9 || o.alu == 10;
        const bool isShift = o.alu >= 11 && o.alu <= 13;
        const bool writes = givesResult(o);
        const bool setsFlags = o.alu != 15 && flagsRead(i);
        const bool memFirst = o.mem && (o.form == 0 || o.form == 3);
        // The first operand is changed where it is, unless it's AH to BH's.
        const int first = o.form == 1 ? o.reg : o.form == 2 ? 0 : o.rm;
        const Change change = o.mem && o.form != 1 ? Change{} : changeOf(o, size == 1 ? first & 3 : first);
        if (change.by && !setsFlags && first == kEsp) {
            moveEsp(change.by);
            return;
        }
        const Mem m = o.mem ? place(o, i) : Mem{0}; // (first: it may be by a register that's then changed)
        const bool aside = !memFirst && bytes && first >= 4;
        int second = -1;
        if (o.form == 0)
            second = value(o.reg, size, kRdx);
        else if (o.form == 1 && !o.mem)
            second = value(o.rm, size, kRdx);
        int a = -1;
        if (!memFirst) {
            a = aside ? value(first, size, kR11) : use(first);
            if (writes && !aside) {
                const size_t k = size_t(size == 1 ? first & 3 : first);
                const std::pair<Span, Span> spans{valid[k], marked[k]};
                define(int(k));
                if (change.by) { // what's known of addresses by it still is
                    valid[k] = spans.first, marked[k] = spans.second;
                    moved(int(k), change.by);
                }
            }
        }
        if (o.alu == 2 || o.alu == 3) { // CF in
            w.ins(0, {0x0f, 0xb6}, kRcx, lowFlags());
            shift(5, kRcx, 1);
        }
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
            const bool logic = o.alu == 1 || o.alu == 4 || o.alu == 6 || test;
            if (logic) {
                lahf();
                andAh(uint8_t(~kAf)); // cleared, as the interpreter has it
            } else {
                takeFlags();
            }
            if (incDec) { // CF kept
                w.ins(0, {0x0f, 0xb6}, kRcx, lowFlags());
                w.ins(0, {0x83}, 4, kRcx), w.u8(kCf);
                andAh(uint8_t(~kCf));
                w.ins(0, {0x08}, kRcx, 4); // or ah, cl
            }
            storeFlags(!logic);
        }
        if (aside && writes)
            assign(first, kR11, 1);
    }
    /**
     * A shift's by 1 to 31: CF, ZF, SF and PF the host's; AF cleared; OF as
     * Cpu::shift has it: SF ^ CF (SHL), the value's top bit before (SHR, in
     * r11d), clear (SAR).
     */
    void shiftFlags(int alu) {
        lahf();
        andAh(uint8_t(~kAf));
        if (alu == 11) {
            w.ins(0, {0x0f, 0xb6}, kRcx, 4); // movzx ecx, ah
            w.ins(0, {0x8b}, kR11, kRcx);
            shift(5, kR11, 7); // SF to bit 0
            w.ins(0, {0x33}, kR11, kRcx);
            w.ins(0, {0x83}, 4, kR11), w.u8(1);
        } else if (alu == 12) {
            shift(5, kR11, 31);
        } else {
            storeFlags(false);
            return;
        }
        storeOverflow();
    }
    /** AH's flags, and OF if r11d is 1 (0 otherwise). */
    void storeOverflow() {
        shift(4, kR11, 3);
        w.ins(0, {0x8a}, kRax, kR11, false, true); // mov al, r11b
        storeFlags(true);
    }
    void doubleShift(const Op &o, int i) {
        const int from = use(o.reg);
        const bool flags = flagsRead(i);
        const std::initializer_list<uint8_t> op = {0x0f, uint8_t(o.cc ? 0xac : 0xa4)};
        // r11d <- the value before, edx after.
        if (o.mem) {
            const Mem m = place(o, i);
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
        lahf();
        andAh(uint8_t(~kAf));
        w.ins(0, {0x33}, kR11, kRdx);
        shift(5, kR11, 31);
        storeOverflow();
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
            by(place(o, i));
        else
            by(use(o.rm));
        if (flagsRead(i))
            mergeOverflow();
    }
    void multiplyWide(const Op &o, int i) {
        const int eax = use(0);
        if (o.mem)
            loadTo(kRcx, place(o, i), 4);
        else
            w.mov(kRcx, use(o.rm));
        w.mov(kRax, eax);
        w.ins(0, {0xf7}, o.cc ? 5 : 4, kRcx);
        if (flagsRead(i))
            mergeOverflow();
        w.mov(define(0), kRax);
        w.mov(define(2), kRdx);
    }
    void moveFromRm(const Op &o, int i) {
        if (!o.mem) {
            assign(o.reg, value(o.rm, o.size, kRdx), o.size);
            return;
        }
        const Mem m = place(o, i);
        if (o.size == 1 && o.reg >= 4) {
            loadTo(kRdx, m, 1);
            assign(o.reg, kRdx, 1);
        } else {
            w.ins(o.size == 2 ? 0x66 : 0, {uint8_t(o.size == 1 ? 0x8a : 0x8b)},
                  o.size == 4 ? define(o.reg) : modify(o.reg), m, false, o.size == 1);
        }
    }
    void moveImmediate(const Op &o, int i) { // to r/m
        const uint8_t prefix = o.size == 2 ? 0x66 : 0;
        const uint8_t op = o.size == 1 ? 0xc6 : 0xc7;
        if (o.mem) {
            w.ins(prefix, {op}, 0, place(o, i)), immediate(o.imm, o.size);
        } else if (o.size == 4) {
            w.movImm(define(o.rm), o.imm);
        } else if (o.size == 1 && o.rm >= 4) {
            w.movImm(kRdx, o.imm);
            assign(o.rm, kRdx, 1);
        } else {
            w.ins(prefix, {op}, 0, modify(o.rm), false, o.size == 1), immediate(o.imm, o.size);
        }
    }
    void moveExtended(const Op &o, int i) { // to cc bytes
        const std::initializer_list<uint8_t> op = {0x0f, uint8_t((o.alu ? 0xbe : 0xb6) | (o.size == 2 ? 1 : 0))};
        const auto from = [&](const auto &rm) {
            const int to = o.cc == 4 ? define(o.reg) : kRdx;
            w.ins(0, op, to, rm, false, o.size == 1);
            if (o.cc != 4)
                assign(o.reg, kRdx, o.cc);
        };
        if (o.mem)
            from(place(o, i));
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
        held = std::exchange(holds, Held::kNone);
        eipSet = false;
        switch (o.kind) {
        case Kind::kAlu:
            arithmetic(o, i);
            break;
        case Kind::kFLoad:
            fpuLoad(o, i);
            break;
        case Kind::kFLoadSt: {
            const Slot from = st(o.rm); // before the push, which may take its place
            Slot &to = push();
            moveXmm(to.xmm, from.xmm);
            to.single = from.single, to.raw = from.raw;
            break;
        }
        case Kind::kFStore:
            fpuStore(o, i);
            break;
        case Kind::kFStoreInteger:
            fpuStoreInteger(o, i);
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
            operate(o.alu, s, fpuMemory(o, i));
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
            fpuCompare(o, i);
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
            loadTo(kRdx, place(o, i), 2);
            w.ins(0x66, {0x89}, kRdx, field(layout.fpuControl));
            precision = Precision::kUnknown;
            break;
        case Kind::kFnstcw:
            loadTo(kRdx, field(layout.fpuControl), 2);
            storeFrom(kRdx, place(o, i), 2);
            break;
        case Kind::kFnstswAx:
            // AX <- (status & ~(7 << 11)) | top << 11.
            loadTo(kRdx, field(layout.fpuStatus), 2);
            w.ins(0, {0x81}, 4, kRdx), w.u32(~0x3800u);
            if (known >= 0) {
                if (const int now = (known + top) & 7)
                    w.ins(0, {0x81}, 1, kRdx), w.u32(uint32_t(now) << 11);
                assign(0, kRdx, 2);
                break;
            }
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
            holds = held;
            break;
        case Kind::kSetcc:
            if (o.mem) { // (which takes eax)
                const uint8_t cc = condition(o.cc, Held::kNone);
                w.ins(0, {0x0f, uint8_t(0x90 | cc)}, 0, kRdx, false, true); // setcc dl
                storeFrom(kRdx, place(o, i), 1);
            } else {
                const uint8_t cc = condition(o.cc, held);
                w.ins(0, {0x0f, uint8_t(0x90 | cc)}, 0, kRdx, false, true);
                assign(o.rm, kRdx, 1);
            }
            break;
        case Kind::kJmp:
            break;
        case Kind::kCallRel: {
            storeImm(w, pushed(i), o.start + o.length); // the return address
            break;
        }
        case Kind::kJmpRm:
        case Kind::kCallRm: {
            int to = kRdx;
            if (o.mem)
                loadTo(kRdx, place(o, i), 4);
            else if (o.rm == 4) // (ESP, which the push moves)
                w.mov(kRdx, use(4));
            else
                to = use(o.rm);
            if (o.kind == Kind::kCallRm) {
                storeImm(w, pushed(i), o.start + o.length);
            }
            goTo(o, to);
            break;
        }
        case Kind::kRet:
            loadTo(kRdx, popped(i), 4);
            moveEsp(int32_t(4 + o.imm));
            goTo(o, kRdx);
            break;
        case Kind::kMovRegRm:
            moveFromRm(o, i);
            break;
        case Kind::kMovRmReg: {
            const int from = value(o.reg, o.size, kRdx);
            if (o.mem)
                storeFrom(from, place(o, i), o.size);
            else
                assign(o.rm, from, o.size);
            break;
        }
        case Kind::kMovRmImm:
            moveImmediate(o, i);
            break;
        case Kind::kMovRegImm:
            w.movImm(define(o.rm), o.imm);
            break;
        case Kind::kMovExtend:
            moveExtended(o, i);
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
                loadTo(kRdx, place(o, i), 4);
            else if (o.rm == 4)
                w.mov(kRdx, use(4));
            else
                from = use(o.rm);
            storeFrom(from, pushed(i), 4);
            break;
        }
        case Kind::kPushImm: {
            storeImm(w, pushed(i), o.imm);
            break;
        }
        case Kind::kPopReg: {
            const Mem m = popped(i);
            if (o.rm == kEsp) {
                loadTo(define(kEsp), m, 4);
                break;
            }
            moveEsp(4);
            loadTo(define(o.rm), m, 4);
            break;
        }
        case Kind::kLeave: {
            const Mem m = through(5, 0, 4, false, i);
            const int ebp = use(5);
            const Span checked = valid[5];
            const Span written = marked[5];
            w.mov(define(kEsp), ebp);
            valid[kEsp] = checked, marked[kEsp] = written;
            loadTo(define(5), m, 4);
            moveEsp(4);
            break;
        }
        case Kind::kCall:
            flush();
            storeImm(w, field(layout.eip), o.start);
            storeImm(w, field(layout.start), o.start);
            w.relative({0x8d}, kRax, header, true); // lea rax, [header]
            w.ins(0, {0x89}, kRax, field(layout.counting), true);
            w.ins(0, {0x8d}, kFirstArg, Mem{kCpu, -layout.base()}, true);
            w.relative({0x8d}, kSecondArg, copies + size_t(i) * entrySize, true);
            w.call(o.handler);
            eipSet = true;
            if (!o.keepsControl)
                precision = Precision::kUnknown;
            if (!o.keepsTop)
                known = -1;
            break;
        }
    }

    // The block.

    /**
     * On to the next block, whose address is known, by a link: `jump` (a
     * jump just written) goes to code that has the dispatch find it, and
     * then straight to it, until its bytes change (Jit::forget).
     */
    void link(Link *l, uint8_t *jump, uint32_t target) {
        Emitter::patch(jump, cold.at);
        *l = {jump, cold.at, 0, 0};
        storeImm(cold, field(layout.eip), target);
        storeImm(cold, field(layout.start), ops[count - 1].start);
        cold.relative({0x8d}, kR10, l, true); // lea r10, [link]
        cold.jumpTo(dispatch);
    }
    void link(Link *l, uint32_t target) {
        w.u8(0xe9);
        link(l, w.rel32(), target);
    }
    /** @param exits Its links: of two, for a Jcc. */
    void finish(Link *exits) {
        const Op &last = ops[count - 1];
        const uint32_t after = last.start + last.length;
        if (last.kind == Kind::kJcc) {
            if (known < 0 && (top || std::any_of(slots.begin(), slots.end(), [](const Slot &s) { return s.dirty; })))
                holds = Held::kNone; // (writing back takes eax)
            writeBackFpu(w);
            writeBackRegisters(w);
            const uint8_t taken = condition(last.cc, holds);
            link(&exits[1], w.jump(taken), after + last.imm);
            link(&exits[0], after);
            return;
        }
        flush();
        if (last.kind == Kind::kJmp || last.kind == Kind::kCallRel) {
            link(&exits[0], after + last.imm);
        } else if (!eipSet) {
            link(&exits[0], end);
        } else {
            w.ins(0, {0x33}, kR10, kR10); // no link
            w.jumpTo(dispatch);
        }
    }
    void body(int unitTop, Precision p, Link *exits) {
        loaded = dirty = 0;
        espBy = 0;
        valid = marked = {};
        slots = {};
        tags = {};
        top = 0;
        known = unitTop;
        precision = p;
        holds = Held::kNone;
        for (int i = 0; i < count; ++i)
            instruction(ops[i], i);
        finish(exits);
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
    /** Whether anything in it is the x87 unit's. */
    bool usesUnit() const {
        return std::any_of(ops, ops + count, [](const Op &o) { return o.kind >= Kind::kFLoad; });
    }
    void block() {
        // The bytes it's made from are as they were if the code epoch is
        // what it was when they were checked; the count of instructions
        // has room for it, and is moved on. Otherwise runCached sees to it.
        w.ins(0, {0x8b}, kRax, field(layout.epoch));
        w.relative({0x3b}, kRax, &header->epoch); // cmp eax, [header's]
        Emitter::patch(w.jump(kNotEqual), cold.at);
        w.ins(0, {0x8b}, kRax, field(layout.executed), true);
        w.ins(0, {0x83}, 0, kRax, true), w.u8(uint8_t(count));
        w.ins(0, {0x3b}, kRax, field(layout.runEnd), true);
        Emitter::patch(w.jump(kAbove), cold.at);
        w.ins(0, {0x89}, kRax, field(layout.executed), true);
        storeImm(cold, field(layout.eip), ops[0].start);
        cold.jumpTo(leave);
        if (!usesUnit()) {
            body(-1, Precision::kUnknown, links);
            return;
        }
        // For the unit as it is now, its top and its precision, with one
        // for any other out of the way.
        w.ins(0, {0x80}, 7, field(layout.fpuTop)), w.u8(firstTop);
        Emitter::patch(w.jump(kNotEqual), other.at);
        Precision now = Precision::kUnknown;
        if (rounds()) {
            const bool single = (control & 0x300) == 0;
            now = single ? Precision::kSingle : Precision::kDouble;
            testPrecision();
            Emitter::patch(w.jump(single ? kNotEqual : kEqual), other.at);
        }
        body(firstTop, now, links);
        std::swap(w, other);
        body(-1, Precision::kUnknown, links + 2);
        std::swap(w, other);
    }
};

const uint8_t *Jit::compile(const Op *ops, int count, uint32_t end, const void *entries, size_t entrySize, uint8_t top,
                            uint16_t control) {
    if (!_base)
        return nullptr;
    // More than any instructions take.
    const size_t most = size_t(count) * 320 + 1024;
    const size_t mostCold = size_t(count) * 2048 + 1024;
    const size_t copied = size_t(count) * entrySize;
    const size_t data = (sizeof(Header) + 4 * sizeof(Link) + copied + 7) / 8 * 8;
    if (_used + most > _otherStart || _otherUsed + most > _coldStart || _coldUsed + mostCold > kBufferSize ||
        _dataUsed + data > kDataSize)
        return nullptr;
    Header *header = new (_data + _dataUsed) Header{nullptr, uint32_t(count), ops[0].start, 0, 0};
    Link *links = new (header + 1) Link[4]{};
    uint8_t *copies = reinterpret_cast<uint8_t *>(links + 4);
    std::memcpy(copies, entries, copied);
    header->entries = copies;
    // Where its header is, then the code.
    const uint32_t at = uint32_t(_dataUsed);
    std::memcpy(_base + _used, &at, 4);
    uint8_t *code = _base + _used + 4;
    _dataUsed += data;
    BlockCompiler block{_layout,
                        _dispatch,
                        _back,
                        _bytes,
                        header,
                        links,
                        copies,
                        entrySize,
                        ops,
                        count,
                        end,
                        {code},
                        {_base + _coldUsed},
                        {_base + _otherUsed},
                        uint8_t(top & 7),
                        control};
    block.block();
    _used = size_t(block.w.at - _base);
    _otherUsed = size_t(block.other.at - _base);
    _coldUsed = size_t(block.cold.at - _base);
#if defined(RELUVA_JIT_WINDOWS)
    FlushInstructionCache(GetCurrentProcess(), code, size_t(block.w.at - code));
#endif
    return code;
}

} // namespace reluva::x86
