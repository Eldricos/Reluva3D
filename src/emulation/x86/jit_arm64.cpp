// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/jit.h"

// The AArch64 back end (jit.cpp is x86-64's): the same dispatch, links,
// guessed returns and faults, in A64 instructions (Arm's Architecture
// Reference Manual for A-profile, C6). Made here: the moves, LEA, PUSH,
// POP, LEAVE, CDQ, the jumps, calls and returns, kAlu with the flags
// worked out from the operands, IMUL and SETcc; every other kind (the
// x87 unit's, SIMD) calls its handler.

#if defined(RELUVA_JIT_ARM64)

#include <cstdint>
#include <cstring>
#include <vector>

#include <sys/mman.h>
#if defined(__APPLE__)
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#endif

extern "C" void __register_frame(void *);
extern "C" void __deregister_frame(void *);

namespace reluva::x86 {

namespace {

constexpr size_t kBufferSize = size_t(32) << 20;
constexpr size_t kDataSize = size_t(16) << 20;
// The .eh_frame's CIE, its length and ID with it: the FDE follows.
constexpr size_t kCieBytes = 20;
// A branch's reach, BL's: +-128 MB.
constexpr intptr_t kBranchReach = intptr_t(1) << 27;

// The registers the made code keeps: the Cpu, its memory, the code pages'
// marks; the link the dispatch fills (0 none); x16 and x17 for far
// addresses and calls.
enum : int {
    kCpu = 19,
    kMemory = 20,
    kPages = 21,
    kFill = 15,
    kFar = 16,
    kFarOffset = 17,
    kZr = 31,
};
// In a block: the memory operand's address, the value, the second
// operand, an address kept, and the scratch ones.
enum : int { kAddr = 9, kVal = 10, kSrc = 11, kKept = 12, kT1 = 13, kT2 = 14 };
// Conditions (C1.2.4).
enum : uint32_t { kEq = 0, kNe = 1, kHs = 2, kLo = 3, kVs = 6, kVc = 7, kHi = 8, kLt = 11 };

// Executable memory, near this program's code if it can be (calls to the
// handlers then take BL). On macOS the system allows code to be written
// on Apple's processors only in a MAP_JIT mapping, each thread switching
// it between writing and running.
uint8_t *allocate(size_t size) {
    const auto map = [size](void *hint) {
        int flags = MAP_PRIVATE | MAP_ANON;
#if defined(__APPLE__)
        flags |= MAP_JIT;
#endif
        return mmap(hint, size, PROT_READ | PROT_WRITE | PROT_EXEC, flags, -1, 0);
    };
    const uintptr_t here = reinterpret_cast<uintptr_t>(&allocate);
    const uintptr_t step = 16 << 20;
    for (uintptr_t d = step; d < uintptr_t(kBranchReach) - size; d += step)
        for (const uintptr_t at : {here - d, here + d}) {
            void *p = map(reinterpret_cast<void *>(at & ~uintptr_t(0xffff)));
            if (p == MAP_FAILED)
                return nullptr;
            const intptr_t off = intptr_t(reinterpret_cast<uintptr_t>(p) - here);
            if (off > -kBranchReach + intptr_t(size) && off < kBranchReach - intptr_t(size))
                return static_cast<uint8_t *>(p);
            munmap(p, size); // the hint not taken
        }
    void *p = map(nullptr);
    return p == MAP_FAILED ? nullptr : static_cast<uint8_t *>(p);
}

// The buffer writable (and not to be run) on this thread, or the other way.
void writable(bool on) {
#if defined(__APPLE__)
    pthread_jit_write_protect_np(on ? 0 : 1);
#else
    (void)on;
#endif
}

// What was written made visible to the instruction fetch (B2.4.4).
void flush(uint8_t *from, uint8_t *to) {
#if defined(__APPLE__)
    sys_icache_invalidate(from, size_t(to - from));
#else
    __builtin___clear_cache(reinterpret_cast<char *>(from), reinterpret_cast<char *>(to));
#endif
}

// What __register_frame takes: libgcc's (Linux) a whole .eh_frame, from its
// first CIE; macOS's libunwind one FDE.
void *unwindEntry(uint8_t *frame) {
#if defined(__APPLE__)
    return frame + kCieBytes;
#else
    return frame;
#endif
}

// Writes A64 instructions. `w` names are 32-bit operations, `x` 64-bit.
struct Emitter {
    uint8_t *at;
    void op(uint32_t i) {
        std::memcpy(at, &i, 4);
        at += 4;
    }
    uint8_t *here() const { return at; }
    // Moves of immediates (MOVZ, MOVN, MOVK).
    void movw(int rd, uint32_t v) {
        if ((v >> 16) == 0xffff) {
            op(0x12800000 | (~v & 0xffff) << 5 | uint32_t(rd)); // movn
            return;
        }
        if ((v & 0xffff) == 0 && v) {
            op(0x52a00000 | (v >> 16) << 5 | uint32_t(rd)); // movz, lsl 16
            return;
        }
        op(0x52800000 | (v & 0xffff) << 5 | uint32_t(rd));
        if (v >> 16)
            op(0x72a00000 | (v >> 16) << 5 | uint32_t(rd)); // movk, lsl 16
    }
    void movx(int rd, uint64_t v) {
        op(0xd2800000 | uint32_t(v & 0xffff) << 5 | uint32_t(rd));
        for (uint32_t hw = 1; hw < 4; ++hw)
            if (const uint32_t part = uint32_t(v >> (16 * hw)) & 0xffff)
                op(0xf2800000 | hw << 21 | part << 5 | uint32_t(rd));
    }
    // A load or store `immOp` (its unsigned-offset form) at [rn + off],
    // the access 1 << scale bytes; past the immediate's reach, by x17.
    void ldst(uint32_t immOp, int scale, int rt, int rn, size_t off) {
        if (off % (size_t(1) << scale) == 0 && (off >> scale) < 4096) {
            op(immOp | uint32_t(off >> scale) << 10 | uint32_t(rn) << 5 | uint32_t(rt));
            return;
        }
        movx(kFarOffset, off);
        op(regForm(immOp, kFarOffset, 3) | uint32_t(rn) << 5 | uint32_t(rt)); // [rn, x17]
    }
    // The register-offset form of an unsigned-offset load or store, the
    // index extended by `option` (2 UXTW, 3 LSL).
    static uint32_t regForm(uint32_t immOp, int rm, uint32_t option) {
        return (immOp & ~(1u << 24)) | 1u << 21 | option << 13 | 1u << 11 | uint32_t(rm) << 16;
    }
    // [rn + wm, UXTW]: the emulated memory at a 32-bit address.
    void ldstIndexed(uint32_t immOp, int rt, int rn, int rm) {
        op(regForm(immOp, rm, 2) | uint32_t(rn) << 5 | uint32_t(rt));
    }
    // Register operations: ADD, SUB, AND, ORR, EOR, SUBS and the like with
    // a shifted register (`shift` 0 LSL, 1 LSR, 2 ASR).
    void rrr(uint32_t base, int rd, int rn, int rm, uint32_t shift = 0, uint32_t amount = 0) {
        op(base | shift << 22 | uint32_t(rm) << 16 | amount << 10 | uint32_t(rn) << 5 | uint32_t(rd));
    }
    void addw(int rd, int rn, int rm, uint32_t lsl = 0) { rrr(0x0b000000, rd, rn, rm, 0, lsl); }
    void addx(int rd, int rn, int rm, uint32_t lsl = 0) { rrr(0x8b000000, rd, rn, rm, 0, lsl); }
    void subx(int rd, int rn, int rm) { rrr(0xcb000000, rd, rn, rm); }
    void andw(int rd, int rn, int rm) { rrr(0x0a000000, rd, rn, rm); }
    void orrw(int rd, int rn, int rm, uint32_t lsl = 0) { rrr(0x2a000000, rd, rn, rm, 0, lsl); }
    void eorw(int rd, int rn, int rm, uint32_t shift = 0, uint32_t amount = 0) {
        rrr(0x4a000000, rd, rn, rm, shift, amount);
    }
    void bicw(int rd, int rn, int rm) { rrr(0x0a200000, rd, rn, rm); }
    void cmpw(int rn, int rm) { rrr(0x6b000000, kZr, rn, rm); }
    void cmpx(int rn, int rm) { rrr(0xeb000000, kZr, rn, rm); }
    void tstw(int rn, int rm) { rrr(0x6a000000, kZr, rn, rm); }
    void movwr(int rd, int rm) { orrw(rd, kZr, rm); }
    void movxr(int rd, int rm) { rrr(0xaa000000, rd, kZr, rm); }
    // Immediates of 12 bits.
    void addwi(int rd, int rn, uint32_t imm) { op(0x11000000 | imm << 10 | uint32_t(rn) << 5 | uint32_t(rd)); }
    void subwi(int rd, int rn, uint32_t imm) { op(0x51000000 | imm << 10 | uint32_t(rn) << 5 | uint32_t(rd)); }
    void addxi(int rd, int rn, uint32_t imm) { op(0x91000000 | imm << 10 | uint32_t(rn) << 5 | uint32_t(rd)); }
    void subxi(int rd, int rn, uint32_t imm) { op(0xd1000000 | imm << 10 | uint32_t(rn) << 5 | uint32_t(rd)); }
    void cmpwi(int rn, uint32_t imm) { op(0x7100001f | imm << 10 | uint32_t(rn) << 5); }
    // AND and EOR with the low `ones` bits (a logical immediate: N 0, immr 0).
    void andLow(int rd, int rn, uint32_t ones) { op(0x12000000 | (ones - 1) << 10 | uint32_t(rn) << 5 | uint32_t(rd)); }
    void eorLow(int rd, int rn, uint32_t ones) { op(0x52000000 | (ones - 1) << 10 | uint32_t(rn) << 5 | uint32_t(rd)); }
    // Bitfield moves: UBFM and SBFM, of 32 and 64 bits.
    void ubfmw(int rd, int rn, uint32_t immr, uint32_t imms) {
        op(0x53000000 | immr << 16 | imms << 10 | uint32_t(rn) << 5 | uint32_t(rd));
    }
    void ubfmx(int rd, int rn, uint32_t immr, uint32_t imms) {
        op(0xd3400000 | immr << 16 | imms << 10 | uint32_t(rn) << 5 | uint32_t(rd));
    }
    void sbfmw(int rd, int rn, uint32_t immr, uint32_t imms) {
        op(0x13000000 | immr << 16 | imms << 10 | uint32_t(rn) << 5 | uint32_t(rd));
    }
    void lsrwi(int rd, int rn, uint32_t s) { ubfmw(rd, rn, s, 31); }
    void lslwi(int rd, int rn, uint32_t s) { ubfmw(rd, rn, (32 - s) & 31, 31 - s); }
    void ubfxw(int rd, int rn, uint32_t lsb, uint32_t width) { ubfmw(rd, rn, lsb, lsb + width - 1); }
    void ubfxx(int rd, int rn, uint32_t lsb, uint32_t width) { ubfmx(rd, rn, lsb, lsb + width - 1); }
    // Shifts by a register (LSLV, LSRV, ASRV).
    void shiftv(int which, int rd, int rn, int rm) {
        static constexpr uint32_t kOp[3] = {0x1ac02000, 0x1ac02400, 0x1ac02800};
        op(kOp[which] | uint32_t(rm) << 16 | uint32_t(rn) << 5 | uint32_t(rd));
    }
    void smull(int rd, int rn, int rm) { op(0x9b207c00 | uint32_t(rm) << 16 | uint32_t(rn) << 5 | uint32_t(rd)); }
    void cselw(int rd, int rn, int rm, uint32_t cond) {
        op(0x1a800000 | uint32_t(rm) << 16 | cond << 12 | uint32_t(rn) << 5 | uint32_t(rd));
    }
    void csetw(int rd, uint32_t cond) { op(0x1a9f07e0 | (cond ^ 1) << 12 | uint32_t(rd)); }
    // The scalar floating-point and SIMD operations (C7): `base` with its
    // registers, rm 0 where it has none.
    void fp(uint32_t base, int rd, int rn, int rm = 0) {
        op(base | uint32_t(rm) << 16 | uint32_t(rn) << 5 | uint32_t(rd));
    }
    // Branches, the offset written later (patch).
    uint8_t *b() {
        uint8_t *p = at;
        op(0x14000000);
        return p;
    }
    uint8_t *bcond(uint32_t cond) {
        uint8_t *p = at;
        op(0x54000000 | cond);
        return p;
    }
    uint8_t *cbzw(int rt) {
        uint8_t *p = at;
        op(0x34000000 | uint32_t(rt));
        return p;
    }
    uint8_t *cbnzw(int rt) {
        uint8_t *p = at;
        op(0x35000000 | uint32_t(rt));
        return p;
    }
    uint8_t *cbzx(int rt) {
        uint8_t *p = at;
        op(0xb4000000 | uint32_t(rt));
        return p;
    }
    static void patch(uint8_t *branch, const uint8_t *target) {
        uint32_t i;
        std::memcpy(&i, branch, 4);
        const int32_t words = int32_t((target - branch) / 4);
        if ((i & 0x7c000000) == 0x14000000) // B, BL: 26 bits
            i = (i & 0xfc000000) | (uint32_t(words) & 0x3ffffff);
        else // B.cond, CBZ, CBNZ: 19 bits
            i = (i & 0xff00001f) | (uint32_t(words) & 0x7ffff) << 5;
        std::memcpy(branch, &i, 4);
    }
    void jump(const uint8_t *target) { patch(b(), target); }
    void br(int rn) { op(0xd61f0000 | uint32_t(rn) << 5); }
    void call(const void *fn) {
        const intptr_t rel = intptr_t(reinterpret_cast<uintptr_t>(fn)) - intptr_t(reinterpret_cast<uintptr_t>(at));
        if (rel > -kBranchReach && rel < kBranchReach) {
            op(0x94000000 | (uint32_t(rel / 4) & 0x3ffffff)); // bl
        } else {
            movx(kFar, reinterpret_cast<uint64_t>(fn));
            op(0xd63f0000 | uint32_t(kFar) << 5); // blr x16
        }
    }
};

// The unsigned-offset loads and stores (C6.2): byte, halfword, word, the
// sign-extending ones to 32 bits, doubleword.
constexpr uint32_t kLdrb = 0x39400000;
constexpr uint32_t kLdrh = 0x79400000;
constexpr uint32_t kLdrw = 0xb9400000;
constexpr uint32_t kLdrsb = 0x39c00000;
constexpr uint32_t kLdrsh = 0x79c00000;
constexpr uint32_t kLdrx = 0xf9400000;
constexpr uint32_t kStrb = 0x39000000;
constexpr uint32_t kStrh = 0x79000000;
constexpr uint32_t kStrw = 0xb9000000;
constexpr uint32_t kStrx = 0xf9000000;
constexpr uint32_t kLdrd = 0xfd400000;
constexpr uint32_t kStrd = 0xfd000000;
constexpr uint32_t kLdrs = 0xbd400000;
constexpr uint32_t kLdrq = 0x3dc00000;
constexpr uint32_t kStrq = 0x3d800000;

// The vector logic on 16 bytes (C7.2: AND, BIC, ORR, EOR); without bit 30,
// on 8. ADD and SUB of 8 bytes' lanes, the lanes' size at bit 22.
constexpr uint32_t kVand = 0x4e201c00;
constexpr uint32_t kVbic = 0x4e601c00;
constexpr uint32_t kVorr = 0x4ea01c00;
constexpr uint32_t kVeor = 0x6e201c00;
constexpr uint32_t kVhalf = 0x40000000;
constexpr uint32_t kVadd = 0x0e208400;
constexpr uint32_t kVsub = 0x2e208400;

// Scalar doubles (C7.2): the arithmetic, the compare, the conversions to
// and from a float and from a 32-bit integer, and the moves to and from
// a general register (FMOV) and between them.
constexpr uint32_t kFadd = 0x1e602800;
constexpr uint32_t kFsub = 0x1e603800;
constexpr uint32_t kFmul = 0x1e600800;
constexpr uint32_t kFdiv = 0x1e601800;
constexpr uint32_t kFcmp = 0x1e602000;
constexpr uint32_t kFcvtToSingle = 0x1e624000;
constexpr uint32_t kFcvtToDouble = 0x1e22c000;
constexpr uint32_t kScvtf = 0x1e620000;
constexpr uint32_t kFmovToD = 0x9e670000;
constexpr uint32_t kFmovFromD = 0x9e660000;
constexpr uint32_t kFmovToS = 0x1e270000;
constexpr uint32_t kFmovFromS = 0x1e260000;
constexpr uint32_t kFmov = 0x1e604000;

uint32_t loadOp(int size) {
    return size == 1 ? kLdrb : size == 2 ? kLdrh : kLdrw;
}
uint32_t storeOp(int size) {
    return size == 1 ? kStrb : size == 2 ? kStrh : kStrw;
}
int scaleOf(int size) {
    return size == 1 ? 0 : size == 2 ? 1 : 2;
}

} // namespace

bool Jit::flagsOps() {
    return true;
}

bool Jit::simdArithmetic() {
    return false;
}

bool Jit::translated() {
    return false; // this is Arm's own code
}

bool Jit::supported() {
    return true;
}

Jit::Jit(const Layout &layout) : _layout(layout), _index(size_t(layout.blockMask) + 1), _data(kDataSize) {
    _base = allocate(kBufferSize);
    if (!_base)
        return;
    _size = kBufferSize;
    writable(true);
    Emitter w{_base};
    // .eh_frame: a CIE (code in 4-byte steps, data in -8, the return
    // address in x30, the CFA sp on entry) and an FDE for the whole
    // buffer: stp x29, x30 down 48 leaves the CFA at sp + 48, the two at
    // its bottom; x19 to x22 above them.
    std::vector<uint8_t> eh;
    auto u32 = [&](uint32_t v) {
        eh.insert(eh.end(), reinterpret_cast<uint8_t *>(&v), reinterpret_cast<uint8_t *>(&v) + 4);
    };
    auto u64 = [&](uint64_t v) {
        eh.insert(eh.end(), reinterpret_cast<uint8_t *>(&v), reinterpret_cast<uint8_t *>(&v) + 8);
    };
    const uint8_t cie[] = {0x01, 0x00, 0x04, 0x78, 0x1e, 0x0c, 0x1f, 0x00, 0x00, 0x00, 0x00, 0x00};
    static_assert(4 + 4 + sizeof cie == kCieBytes, "unwindEntry's FDE");
    u32(4 + sizeof cie);
    u32(0); // a CIE
    eh.insert(eh.end(), cie, cie + sizeof cie);
    const size_t fdeAt = eh.size();
    const uint8_t fde[] = {0x41, 0x0e, 0x30, 0x9d, 0x06, 0x9e, 0x05, // stp x29, x30, [sp, -48]!
                           0x42, 0x93, 0x04, 0x94, 0x03,             // stp x19, x20, [sp, 16]
                           0x41, 0x95, 0x02, 0x96, 0x01,             // stp x21, x22, [sp, 32]
                           0x00, 0x00, 0x00};
    u32(4 + 16 + sizeof fde);
    u32(uint32_t(fdeAt + 4)); // back to the CIE, from this field
    u64(reinterpret_cast<uint64_t>(_base));
    u64(kBufferSize);
    eh.insert(eh.end(), fde, fde + sizeof fde);
    u32(0); // the end
    // The entry (cpu in x0, the code in x1), at the buffer's start as the
    // FDE has it.
    _entry = reinterpret_cast<void (*)(void *, const uint8_t *)>(w.at);
    w.op(0xa9bd7bfd); // stp x29, x30, [sp, -48]!
    w.op(0x910003fd); // mov x29, sp
    w.op(0xa90153f3); // stp x19, x20, [sp, 16]
    w.op(0xa9025bf5); // stp x21, x22, [sp, 32]
    w.movxr(kCpu, 0);
    w.movx(kMemory, reinterpret_cast<uint64_t>(_layout.memory));
    w.movx(kPages, reinterpret_cast<uint64_t>(_layout.pages));
    w.movx(kFill, 0); // no link
    w.br(1);
    // The dispatch (see jit.h): eip in w0.
    w.at = _base + ((size_t(w.at - _base) + 15) & ~size_t(15));
    _dispatch = w.at;
    {
        const Layout &L = _layout;
        uint8_t *exits[16];
        int n = 0;
        auto exitIf = [&](uint32_t cond) { exits[n++] = w.bcond(cond); };
        w.ldst(kLdrw, 2, 0, kCpu, L.eip);
        w.ldst(kLdrw, 2, 1, kCpu, L.runReturn), w.cmpw(0, 1), exitIf(kEq);
        w.movw(1, L.nativeBase), w.cmpw(0, 1);
        uint8_t *toNative = w.bcond(kHs);
        w.ldst(kLdrw, 2, 1, kCpu, L.runNative), w.cmpw(0, 1), exitIf(kHs);
        w.ldst(kLdrb, 0, 1, kCpu, L.stop);
        exits[n++] = w.cbnzw(1);
        // The slot: Cpu::slotOf, the top bits of eip * 0x9e3779b1; the
        // pair's (16 bytes a slot, so 32 a pair).
        uint32_t bits = 0;
        while ((uint64_t(1) << bits) <= L.blockMask)
            ++bits;
        w.movw(1, 0x9e3779b1u);
        w.op(0x1b017c01);             // mul w1, w0, w1
        w.lsrwi(1, 1, 32 - bits + 1); // the pair's number
        w.movx(2, reinterpret_cast<uint64_t>(_index.data()));
        w.addx(1, 2, 1, 5);
        // Either of the pair.
        w.ldst(kLdrw, 2, 3, 1, 0), w.cmpw(3, 0);
        uint8_t *found = w.bcond(kEq);
        w.addxi(1, 1, 16);
        w.ldst(kLdrw, 2, 3, 1, 0), w.cmpw(3, 0), exitIf(kNe);
        Emitter::patch(found, w.at);
        w.ldst(kLdrw, 2, 3, kCpu, L.epoch);
        w.ldst(kLdrw, 2, 4, 1, 4), w.cmpw(4, 3), exitIf(kNe);
        w.ldst(kLdrw, 2, 4, 1, 8); // the code's offset
        exits[n++] = w.cbzw(4);
        w.ldst(kLdrw, 2, 5, 1, 12); // its count
        w.ldst(kLdrx, 3, 6, kCpu, L.executed);
        w.addx(6, 6, 5);
        w.ldst(kLdrx, 3, 7, kCpu, L.runEnd);
        w.cmpx(6, 7), exitIf(kHi);
        w.ldst(kStrx, 3, 6, kCpu, L.executed);
        w.movx(2, reinterpret_cast<uint64_t>(_base));
        w.addx(2, 2, 4); // the code
        // The block counted: its entries (the code's header), count, start.
        w.op(0xf85f0046); // ldur x6, [x2, -16]
        w.ldst(kStrx, 3, 6, kCpu, L.countingOps);
        w.ldst(kStrw, 2, 5, kCpu, L.countingCount);
        w.ldst(kStrw, 2, 0, kCpu, L.countingStart);
        // A link that missed (x15): it goes here from now, in this epoch.
        uint8_t *past = w.cbzx(kFill);
        w.ldst(kLdrw, 2, 3, kCpu, L.epoch);
        w.ldst(kStrw, 2, 3, kFill, 0);
        w.ldst(kStrw, 2, 0, kFill, 4);
        w.ldst(kStrx, 3, 2, kFill, 8);
        Emitter::patch(past, w.at);
        w.br(2);
        // A native: called, then on to the next block, or out.
        Emitter::patch(toNative, w.at);
        w.movxr(0, kCpu);
        w.call(reinterpret_cast<const void *>(L.callNative));
        exits[n++] = w.cbzw(0);
        // A native returns as no RET does: the call to it (or to a stub
        // that jumps to it) is taken off the returns if it's on top.
        w.movx(1, reinterpret_cast<uint64_t>(&_returns));
        w.ldst(kLdrw, 2, 2, 1, 0); // top
        w.addx(3, 1, 2, 4);
        w.ldst(kLdrw, 2, 4, 3, 16);
        w.ldst(kLdrw, 2, 5, kCpu, L.eip);
        w.cmpw(4, 5);
        uint8_t *notTop = w.bcond(kNe);
        w.subwi(2, 2, 1);
        w.andLow(2, 2, 5); // kReturns - 1
        w.ldst(kStrw, 2, 2, 1, 0);
        Emitter::patch(notTop, w.at);
        w.movx(kFill, 0);
        w.jump(_dispatch);
        static_assert(kReturns == 32, "the mask above");
        for (int i = 0; i < n; ++i)
            Emitter::patch(exits[i], w.at);
        // The epilogue, back to runCached.
        w.op(0xa9425bf5); // ldp x21, x22, [sp, 32]
        w.op(0xa94153f3); // ldp x19, x20, [sp, 16]
        w.op(0xa8c37bfd); // ldp x29, x30, [sp], 48
        w.op(0xd65f03c0); // ret
    }
    _bodyStart = _used = (size_t(w.at - _base) + 15) & ~size_t(15);
    writable(false);
    flush(_base, w.at);
    uint8_t *frame = new uint8_t[eh.size()];
    std::memcpy(frame, eh.data(), eh.size());
    __register_frame(unwindEntry(frame));
    _unwind = frame;
}

Jit::~Jit() {
    if (_unwind) {
        __deregister_frame(unwindEntry(static_cast<uint8_t *>(_unwind)));
        delete[] static_cast<uint8_t *>(_unwind);
    }
    if (_base)
        munmap(_base, _size);
}

const uint8_t *Jit::compile(const Op *ops, int count, uint32_t end, const void *entries, size_t entrySize) {
    if (!_base)
        return nullptr;
    const size_t most = size_t(count) * 640 + 1024;
    const size_t data = (size_t(count) * entrySize + 15) / 16 * 16 + 2 * sizeof(Link);
    if (_used + most > _size || _dataUsed + data > _data.size())
        return nullptr;
    const Layout &L = _layout;
    // The entries' copy, then the exits' links.
    uint8_t *copies = _data.data() + _dataUsed;
    std::memcpy(copies, entries, size_t(count) * entrySize);
    Link *links = reinterpret_cast<Link *>(copies + (size_t(count) * entrySize + 15) / 16 * 16);
    links[0] = links[1] = Link{};
    _dataUsed += data;
    writable(true);
    // The header, then the code.
    uint8_t *header = _base + _used;
    const uint64_t copiesAt = reinterpret_cast<uint64_t>(copies);
    const uint64_t counted = uint64_t(uint32_t(count));
    std::memcpy(header, &copiesAt, 8);
    std::memcpy(header + 8, &counted, 8);
    uint8_t *code = header + 16;
    Emitter w{code};
    auto regAt = [&](int r) { return L.reg + 4 * size_t(r); };
    // A register of `size` bytes' place: AL..BL the low bytes, AH..BH the next.
    auto reg8At = [&](int r) { return L.reg + 4 * size_t(r & 3) + size_t(r >> 2); };
    auto placeOf = [&](int r, int size) { return size == 1 ? reg8At(r) : regAt(r); };
    auto loadReg = [&](int dst, int r, int size) { // dst <- the register (zero-extended)
        w.ldst(loadOp(size), scaleOf(size), dst, kCpu, placeOf(r, size));
    };
    auto storeReg = [&](int r, int src, int size) { // the register <- src's low bytes
        w.ldst(storeOp(size), scaleOf(size), src, kCpu, placeOf(r, size));
    };
    auto loadCpu = [&](int dst, size_t off) { w.ldst(kLdrw, 2, dst, kCpu, off); };
    auto storeCpu = [&](int src, size_t off) { w.ldst(kStrw, 2, src, kCpu, off); };
    auto storeImm32 = [&](size_t off, uint32_t v) {
        w.movw(kT1, v);
        storeCpu(kT1, off);
    };
    // w9 <- the memory operand's address, as CachedOps::address (LEA's
    // leaves FS's base out, as CachedOps::lea does).
    auto address = [&](const Op &o, bool withFs = true) {
        w.movw(kAddr, o.disp);
        if (o.base >= 0)
            loadCpu(kT1, regAt(o.base)), w.addw(kAddr, kAddr, kT1);
        if (o.index >= 0)
            loadCpu(kT1, regAt(o.index)), w.addw(kAddr, kAddr, kT1, o.scale);
        if (o.fs && withFs)
            loadCpu(kT1, L.fsBase), w.addw(kAddr, kAddr, kT1);
    };
    struct Fault {
        uint8_t *from;
        const Op *op;
        uint32_t access;
    };
    struct Mark {
        uint8_t *from;
        uint8_t *back;
    };
    Fault faults[64];
    Mark marks[64];
    int nFaults = 0;
    int nMarks = 0;
    // Cpu::valid(w9, size), else the fault: (address - low) above span - size.
    auto check = [&](const Op &o, int size, uint32_t writing) {
        int at = kAddr;
        if (L.low) {
            w.movw(kT1, L.low);
            w.rrr(0x4b000000, kT1, kAddr, kT1); // sub w13, w9, w13
            at = kT1;
        }
        w.movw(kT2, L.span - uint32_t(size));
        w.cmpw(at, kT2);
        faults[nFaults++] = {w.bcond(kHi), &o, uint32_t(size) | writing};
    };
    auto load = [&](const Op &o, int dst, int size) { // dst <- memory at w9
        check(o, size, 0);
        w.ldstIndexed(loadOp(size), dst, kMemory, kAddr);
    };
    auto store = [&](const Op &o, int src, int size) { // memory at w9 <- src
        check(o, size, kWriting);
        // Cpu::notePageWrite: the page's mark, and if set the epoch on.
        w.lsrwi(kT1, kAddr, 12);
        w.ldstIndexed(kLdrb, kT1, kPages, kT1);
        marks[nMarks++] = {w.cbnzw(kT1), nullptr};
        marks[nMarks - 1].back = w.at;
        w.ldstIndexed(storeOp(size), src, kMemory, kAddr);
    };
    // Whether the flags an instruction sets are read (as jit.cpp has it).
    auto flagsRead = [&](int i) {
        for (int j = i + 1; j < count; ++j) {
            const Op &n = ops[j];
            switch (n.kind) {
            case Kind::kMovRegRm:
            case Kind::kMovRmReg:
            case Kind::kMovRmImm:
            case Kind::kMovRegImm:
            case Kind::kLea:
            case Kind::kPushReg:
            case Kind::kPushImm:
            case Kind::kPopReg:
            case Kind::kFLoad:
            case Kind::kFLoadInt:
            case Kind::kFLoadSt:
            case Kind::kFStore:
            case Kind::kFStoreSt:
            case Kind::kFArith:
            case Kind::kFArithSt0:
            case Kind::kFArithSti:
            case Kind::kFxch:
            case Kind::kFCom:
            case Kind::kFnstswAx:
            case Kind::kMovExtend:
            case Kind::kLeave:
            case Kind::kCdq:
            case Kind::kFchs:
            case Kind::kFabs:
                continue;
            case Kind::kAlu: // all but ADC and SBB (CF in), INC and DEC (CF kept) and by CL set them all
                return n.alu == 2 || n.alu == 3 || n.alu == 9 || n.alu == 10 || n.form == 4;
            default:
                return true;
            }
        }
        return true;
    };
    // ZF, SF and PF of the result in w4 (`bits` wide) into w5, with w6.
    auto zeroSignParity = [&](uint32_t bits) {
        w.cmpwi(4, 0), w.csetw(6, kEq), w.orrw(5, 5, 6, 6);
        w.ubfxw(6, 4, bits - 1, 1), w.orrw(5, 5, 6, 7);
        // The low byte's bits folded to one: even parity sets PF.
        w.eorw(6, 4, 4, 1, 4), w.eorw(6, 6, 6, 1, 2), w.eorw(6, 6, 6, 1, 1);
        w.andLow(6, 6, 1), w.eorLow(6, 6, 1), w.orrw(5, 5, 6, 2);
    };
    // eflags <- eflags without `clear`, with w5.
    auto mergeFlags = [&](uint32_t clear) {
        loadCpu(6, L.eflags);
        w.movw(7, clear);
        w.bicw(6, 6, 7);
        w.orrw(6, 6, 5);
        storeCpu(6, L.eflags);
    };
    // Cpu::push of w10: ESP down, then the store.
    auto pushValue = [&](const Op &o) {
        loadCpu(kAddr, regAt(4));
        w.subwi(kAddr, kAddr, 4);
        storeCpu(kAddr, regAt(4));
        store(o, kVal, 4);
    };
    // condition<cc>'s test of eflags: the A64 condition under which it holds.
    auto conditionTest = [&](uint8_t cc) {
        loadCpu(1, L.eflags);
        static constexpr uint32_t kMask[6] = {0x800, 0x1, 0x40, 0x41, 0x80, 0x4};
        const int c = cc >> 1;
        if (c < 6) {
            w.movw(2, kMask[c]);
            w.tstw(1, 2);
        } else {
            w.eorw(2, 1, 1, 1, 4); // SF ^ OF, in SF's place
            if (c == 7)
                w.orrw(2, 2, 1, 1); // and ZF, moved to SF's place
            w.movw(3, 0x80);
            w.tstw(2, 3);
        }
        return (cc & 1) ? uint32_t(kEq) : uint32_t(kNe);
    };
    // A handler, called for the instruction as the loop would: eip and its
    // start stored, the Cpu and the instruction's copy its arguments.
    auto callHandler = [&](const Op &o, int i) {
        storeImm32(L.eip, o.start);
        storeImm32(L.start, o.start);
        w.movxr(0, kCpu);
        w.movx(1, reinterpret_cast<uint64_t>(copies + size_t(i) * entrySize));
        w.call(o.handler);
    };
    // The x87 unit, as jit.cpp has it. st(i) is regs[(top + i) & 7]: its
    // index in w2 (st(0)) or w3 (st(i)), and d0 or d1 to or from it.
    auto st0Index = [&] { w.ldst(kLdrb, 0, 2, kCpu, L.fpuTop); };
    auto stIndex = [&](int i) { w.addwi(3, 2, uint32_t(i)), w.andLow(3, 3, 3); };
    auto fpuReg = [&](uint32_t ldst, int d, int index) {
        w.addx(kT1, kCpu, index, 3);
        w.ldst(ldst, 3, d, kT1, L.fpuRegs);
    };
    auto round = [&] { // Cpu::fpuRound on d0: through float when precision control is 0
        w.ldst(kLdrh, 1, 4, kCpu, L.fpuControl);
        w.movw(5, 0x300);
        w.tstw(4, 5);
        uint8_t *past = w.bcond(kNe);
        w.fp(kFcvtToSingle, 0, 0), w.fp(kFcvtToDouble, 0, 0);
        Emitter::patch(past, w.at);
    };
    // d0 <- d0 op d1, for arith's R (0 ADD, 1 MUL, 4 SUB, 5 SUBR, 6 DIV, 7
    // DIVR), the operands in the handlers' order. An invalid operation's
    // NaN, where neither operand was one, is the x87's negative one, as
    // x87Result makes it: Arm's own is positive.
    auto fpuOp = [&](int r) {
        static constexpr uint32_t kOp[8] = {kFadd, kFmul, 0, 0, kFsub, kFsub, kFdiv, kFdiv};
        if (r == 5 || r == 7)
            w.fp(kOp[r], 2, 1, 0);
        else
            w.fp(kOp[r], 2, 0, 1);
        w.fp(kFcmp, 0, 2, 2);
        uint8_t *number = w.bcond(kVc);
        w.fp(kFcmp, 0, 0, 1);
        uint8_t *nanIn = w.bcond(kVs);
        w.movx(4, 0xfff8000000000000ull);
        w.fp(kFmovToD, 2, 4);
        Emitter::patch(number, w.at);
        Emitter::patch(nanIn, w.at);
        w.fp(kFmov, 0, 2);
        round();
    };
    // d`d` <- the memory operand as a double (Cpu's loadReal: a double as
    // two 32-bit loads, or a float widened).
    auto loadRealTo = [&](const Op &o, int d) {
        address(o);
        load(o, kVal, 4);
        if (o.size == 8) {
            w.addwi(kAddr, kAddr, 4);
            load(o, kSrc, 4);
            w.rrr(0xaa000000, kVal, kVal, kSrc, 0, 32); // orr x10, x10, x11, lsl 32
            w.fp(kFmovToD, d, kVal);
        } else {
            w.fp(kFmovToS, d, kVal);
            w.fp(kFcvtToDouble, d, d);
        }
    };
    // A tag's bit (1 << w2) in w5, the tags in w4.
    auto tagBit = [&] {
        w.ldst(kLdrb, 0, 4, kCpu, L.fpuTags);
        w.movw(5, 1);
        w.shiftv(0, 5, 5, 2);
    };
    auto push = [&] { // Cpu::fpuPush of d0: top down, the register, its tag cleared
        st0Index();
        w.subwi(2, 2, 1), w.andLow(2, 2, 3);
        w.ldst(kStrb, 0, 2, kCpu, L.fpuTop);
        fpuReg(kStrd, 0, 2);
        tagBit();
        w.bicw(4, 4, 5);
        w.ldst(kStrb, 0, 4, kCpu, L.fpuTags);
    };
    auto pop = [&] { // Cpu::fpuPop (w2 st(0)'s index): its tag set, top up
        tagBit();
        w.orrw(4, 4, 5);
        w.ldst(kStrb, 0, 4, kCpu, L.fpuTags);
        w.addwi(2, 2, 1), w.andLow(2, 2, 3);
        w.ldst(kStrb, 0, 2, kCpu, L.fpuTop);
    };
    bool eipSet = false; // by the last: a handler sets it
    Kind lastMade = Kind::kCall;
    for (int i = 0; i < count; ++i) {
        const Op &o = ops[i];
        eipSet = false;
        lastMade = o.kind;
        switch (o.kind) {
        case Kind::kAlu: {
            const int size = o.size;
            const uint32_t bits = uint32_t(size) * 8;
            const bool test = o.alu == 8;
            const bool incDec = o.alu >= 9 && o.alu <= 10;
            const bool writes = o.alu != 7 && !test;
            const bool memA = o.mem && (o.form == 0 || o.form >= 3);
            // The first operand into w10 (its address kept in w12), the
            // second into w11.
            if (memA) {
                address(o);
                load(o, kVal, size);
                w.movwr(kKept, kAddr);
            } else if (o.form == 2)
                loadReg(kVal, 0, size);
            else
                loadReg(kVal, o.form == 1 ? o.reg : o.rm, size);
            auto put = [&](int src) { // the result back where the first operand was
                if (memA) {
                    w.movwr(kAddr, kKept);
                    store(o, src, size);
                } else
                    storeReg(o.form == 1 ? o.reg : o.form == 2 ? 0 : o.rm, src, size);
            };
            if (o.alu >= 11) {
                // Cpu::shift's SHL, SHR and SAR of 32 bits, by 1 to 31: CF
                // the last bit out, ZF, SF and PF the result's, AF clear; OF
                // SF ^ CF (SHL), the value's top bit before (SHR), clear
                // (SAR). By CL: its count & 31, and with none, the value
                // stored back and the flags kept.
                uint8_t *none = nullptr;
                if (o.form == 4) {
                    loadCpu(2, regAt(1));
                    w.andLow(2, 2, 5);
                    none = w.cbzw(2);
                } else
                    w.movw(2, o.imm);
                const int which = o.alu - 11;
                w.shiftv(which, 4, kVal, 2);
                if (flagsRead(i)) {
                    if (which == 0) {
                        w.movw(3, 32);
                        w.rrr(0x4b000000, 3, 3, 2); // sub w3, w3, w2
                        w.shiftv(1, 3, kVal, 3);
                    } else {
                        w.subwi(3, 2, 1);
                        w.shiftv(which, 3, kVal, 3);
                    }
                    w.andLow(5, 3, 1); // CF
                    zeroSignParity(32);
                    if (which == 0) {
                        // SF ^ CF, CF bit 0 of w5
                        w.ubfxw(6, 4, 31, 1), w.eorw(6, 6, 5), w.andLow(6, 6, 1), w.orrw(5, 5, 6, 11);
                    } else if (which == 1) {
                        w.lsrwi(6, kVal, 31), w.orrw(5, 5, 6, 11);
                    }
                    mergeFlags(0x8d5);
                }
                w.movwr(kVal, 4);
                if (none)
                    Emitter::patch(none, w.at);
                put(kVal);
                break;
            }
            if (o.form == 0)
                loadReg(kSrc, o.reg, size);
            else if (o.form == 1) {
                if (o.mem) {
                    address(o);
                    load(o, kSrc, size);
                } else
                    loadReg(kSrc, o.rm, size);
            } else if (incDec)
                w.movw(kSrc, 1);
            else
                w.movw(kSrc, size == 4 ? o.imm : o.imm & ((1u << bits) - 1));
            // The operation, of 64 bits on the zero-extended operands where
            // it carries: CF is then the bit above the result's.
            const bool adds = o.alu == 0 || o.alu == 2 || o.alu == 9;
            const bool subs = o.alu == 3 || o.alu == 5 || o.alu == 7 || o.alu == 10;
            if (o.alu == 2 || o.alu == 3)
                loadCpu(1, L.eflags), w.andLow(1, 1, 1); // CF in
            if (adds) {
                w.addx(kT1, kVal, kSrc);
                if (o.alu == 2)
                    w.addx(kT1, kT1, 1);
            } else if (subs) {
                w.subx(kT1, kVal, kSrc);
                if (o.alu == 3)
                    w.subx(kT1, kT1, 1);
            } else if (o.alu == 1)
                w.orrw(kT1, kVal, kSrc);
            else if (o.alu == 6)
                w.eorw(kT1, kVal, kSrc);
            else
                w.andw(kT1, kVal, kSrc); // AND, TEST
            if (size == 4)
                w.movwr(4, kT1);
            else
                w.andLow(4, kT1, bits);
            if (flagsRead(i)) {
                if (adds || subs) {
                    if (incDec)
                        w.movw(5, 0);
                    else
                        w.ubfxx(5, kT1, bits, 1); // CF
                    // OF: the operands' signs alike (ADD; unlike, SUB) and
                    // the result's not the first's.
                    if (adds)
                        w.eorw(6, kVal, 4), w.eorw(7, kSrc, 4);
                    else
                        w.eorw(6, kVal, kSrc), w.eorw(7, kVal, 4);
                    w.andw(6, 6, 7), w.ubfxw(6, 6, bits - 1, 1), w.orrw(5, 5, 6, 11);
                    // AF: the carry out of bit 3.
                    w.eorw(6, kVal, kSrc), w.eorw(6, 6, 4), w.ubfxw(6, 6, 4, 1), w.orrw(5, 5, 6, 4);
                } else
                    w.movw(5, 0); // CF, OF and AF clear, as the interpreter has them
                zeroSignParity(bits);
                mergeFlags(incDec ? 0x8d4 : 0x8d5);
            }
            if (writes)
                put(4);
            break;
        }
        case Kind::kImul:
            // CachedOps::imul<4>: the product's low half, CF and OF where it
            // doesn't fit, the other flags kept.
            if (o.mem) {
                address(o);
                load(o, kVal, 4);
            } else
                loadReg(kVal, o.rm, 4);
            if (o.form)
                w.movw(kSrc, o.imm);
            else
                loadReg(kSrc, o.reg, 4);
            w.smull(kT1, kVal, kSrc);
            if (flagsRead(i)) {
                w.op(0xeb20c01f | uint32_t(kT1) << 16 | uint32_t(kT1) << 5); // cmp x13, w13, sxtw
                w.csetw(5, kNe);
                w.orrw(5, 5, 5, 11);
                mergeFlags(0x801);
            }
            storeReg(o.reg, kT1, 4);
            break;
        case Kind::kSetcc: { // the condition, as Jcc tests it, then the store
            const uint32_t holds = conditionTest(o.cc);
            w.csetw(kVal, holds);
            if (o.mem) {
                address(o);
                store(o, kVal, 1);
            } else
                storeReg(o.rm, kVal, 1);
            break;
        }
        case Kind::kMovExtend: {
            const uint32_t op = o.cc ? (o.size == 2 ? kLdrsh : kLdrsb) : (o.size == 2 ? kLdrh : kLdrb);
            if (o.mem) {
                address(o);
                check(o, o.size, 0);
                w.ldstIndexed(op, kVal, kMemory, kAddr);
            } else
                w.ldst(op, scaleOf(o.size), kVal, kCpu, placeOf(o.rm, o.size));
            storeReg(o.reg, kVal, o.form);
            break;
        }
        case Kind::kLeave:
            // ESP <- EBP, then Cpu::pop into EBP: a fault leaves ESP so.
            loadCpu(kAddr, regAt(5));
            storeCpu(kAddr, regAt(4));
            load(o, kVal, 4);
            w.addwi(kT1, kAddr, 4);
            storeCpu(kT1, regAt(4));
            storeReg(5, kVal, 4);
            break;
        case Kind::kCdq:
            loadCpu(kVal, regAt(0));
            w.sbfmw(kVal, kVal, 31, 31); // asr w10, w10, 31
            storeReg(2, kVal, 4);
            break;
        case Kind::kJcc: {
            const uint32_t holds = conditionTest(o.cc);
            const uint32_t after = o.start + o.length;
            w.movw(kVal, after);
            w.movw(kSrc, after + o.imm);
            w.cselw(kVal, kSrc, kVal, holds);
            storeCpu(kVal, L.eip);
            storeImm32(L.start, o.start);
            eipSet = true;
            break;
        }
        case Kind::kJmp:
            storeImm32(L.eip, o.start + o.length + o.imm);
            storeImm32(L.start, o.start);
            eipSet = true;
            break;
        case Kind::kCallRel:
            w.movw(kVal, o.start + o.length); // the return address
            pushValue(o);
            storeImm32(L.eip, o.start + o.length + o.imm);
            storeImm32(L.start, o.start);
            eipSet = true;
            break;
        case Kind::kJmpRm:
        case Kind::kCallRm:
            if (o.mem) {
                address(o);
                load(o, kVal, 4);
            } else
                loadReg(kVal, o.rm, 4);
            if (o.kind == Kind::kCallRm) {
                w.movwr(kKept, kVal); // the target
                w.movw(kVal, o.start + o.length);
                pushValue(o);
                storeCpu(kKept, L.eip);
            } else
                storeCpu(kVal, L.eip);
            storeImm32(L.start, o.start);
            eipSet = true;
            break;
        case Kind::kRet:
            // Cpu::pop, then ESP past the immediate.
            loadCpu(kAddr, regAt(4));
            load(o, kVal, 4);
            w.movw(kT1, 4 + o.imm);
            w.addw(kT1, kAddr, kT1);
            storeCpu(kT1, regAt(4));
            storeCpu(kVal, L.eip);
            storeImm32(L.start, o.start);
            eipSet = true;
            break;
        case Kind::kMovRegRm:
            if (o.mem) {
                address(o);
                load(o, kVal, o.size);
            } else
                loadReg(kVal, o.rm, o.size);
            storeReg(o.reg, kVal, o.size);
            break;
        case Kind::kMovRmReg:
            loadReg(kVal, o.reg, o.size);
            if (o.mem) {
                address(o);
                store(o, kVal, o.size);
            } else
                storeReg(o.rm, kVal, o.size);
            break;
        case Kind::kMovRmImm:
            w.movw(kVal, o.imm);
            if (o.mem) {
                address(o);
                store(o, kVal, o.size);
            } else
                storeReg(o.rm, kVal, o.size);
            break;
        case Kind::kMovRegImm:
            w.movw(kVal, o.size == 1 ? o.imm & 0xff : o.imm);
            storeReg(o.rm, kVal, o.size);
            break;
        case Kind::kLea:
            address(o, false);
            storeReg(o.reg, kAddr, 4);
            break;
        case Kind::kPushReg:
        case Kind::kPushImm:
            // Cpu::push: the value first, then ESP down, then the store.
            if (o.kind == Kind::kPushReg)
                loadReg(kVal, o.rm, 4);
            else
                w.movw(kVal, o.imm);
            pushValue(o);
            break;
        case Kind::kPopReg:
            // Cpu::pop: the load, then ESP up, then the register.
            loadCpu(kAddr, regAt(4));
            load(o, kVal, 4);
            w.addwi(kT1, kAddr, 4);
            storeCpu(kT1, regAt(4));
            storeReg(o.rm, kVal, 4);
            break;
        case Kind::kFchs:
        case Kind::kFabs:
            // st(0)'s sign flipped or cleared in its bits, as negation and
            // std::fabs do, NaNs too.
            st0Index();
            w.addx(kT1, kCpu, 2, 3);
            w.ldst(kLdrx, 3, 4, kT1, L.fpuRegs);
            if (o.kind == Kind::kFchs)
                w.op(0xd2410084); // eor x4, x4, 1 << 63
            else
                w.op(0x9240f884); // and x4, x4, ~(1 << 63)
            w.ldst(kStrx, 3, 4, kT1, L.fpuRegs);
            break;
        case Kind::kFLoad:
            loadRealTo(o, 0);
            push();
            break;
        case Kind::kFLoadInt:
            address(o);
            load(o, kVal, 4);
            w.fp(kScvtf, 0, kVal);
            push();
            break;
        case Kind::kFLoadSt:
            st0Index(), stIndex(o.rm), fpuReg(kLdrd, 0, 3); // st(i), before the push
            push();
            break;
        case Kind::kFStore:
            // storeReal of st(0), popped first if it's to be, as jit.cpp has it.
            st0Index(), fpuReg(kLdrd, 0, 2);
            if (o.cc)
                pop();
            if (o.size == 8)
                w.fp(kFmovFromD, kVal, 0);
            else
                w.fp(kFcvtToSingle, 0, 0), w.fp(kFmovFromS, kVal, 0);
            address(o);
            store(o, kVal, 4);
            if (o.size == 8) {
                w.ubfxx(kVal, kVal, 32, 32);
                w.addwi(kAddr, kAddr, 4);
                store(o, kVal, 4);
            }
            break;
        case Kind::kFStoreSt:
            st0Index(), fpuReg(kLdrd, 0, 2);
            stIndex(o.rm), fpuReg(kStrd, 0, 3);
            if (o.cc)
                pop();
            break;
        case Kind::kFxch:
            st0Index(), stIndex(o.rm);
            fpuReg(kLdrd, 0, 2), fpuReg(kLdrd, 1, 3);
            fpuReg(kStrd, 1, 2), fpuReg(kStrd, 0, 3);
            break;
        case Kind::kFArith:
            loadRealTo(o, 1);
            st0Index(), fpuReg(kLdrd, 0, 2);
            fpuOp(o.alu);
            fpuReg(kStrd, 0, 2);
            break;
        case Kind::kFArithSt0:
            st0Index(), stIndex(o.rm);
            fpuReg(kLdrd, 0, 2), fpuReg(kLdrd, 1, 3);
            fpuOp(o.alu);
            fpuReg(kStrd, 0, 2);
            break;
        case Kind::kFArithSti: {
            static constexpr int kSwap[8] = {0, 1, 2, 3, 5, 4, 7, 6};
            st0Index(), stIndex(o.rm);
            fpuReg(kLdrd, 0, 3), fpuReg(kLdrd, 1, 2); // st(i) op st(0)
            fpuOp(kSwap[o.alu]);
            fpuReg(kStrd, 0, 3);
            if (o.cc)
                pop();
            break;
        }
        case Kind::kFCom:
            // Cpu::fpuCompare into the status word: C0 where less or
            // unordered (Arm's LT), C2 unordered (VS), C3 equal or
            // unordered; C1 cleared; then pop for FCOMP.
            if (o.mem)
                loadRealTo(o, 1);
            st0Index(), fpuReg(kLdrd, 0, 2);
            if (!o.mem)
                stIndex(o.rm), fpuReg(kLdrd, 1, 3);
            w.fp(kFcmp, 0, 0, 1);
            w.csetw(4, kLt), w.csetw(5, kVs), w.csetw(6, kEq);
            w.orrw(6, 6, 5);
            w.lslwi(7, 4, 8), w.orrw(7, 7, 5, 10), w.orrw(7, 7, 6, 14);
            w.ldst(kLdrh, 1, 4, kCpu, L.fpuStatus);
            w.movw(5, 0x4700);
            w.bicw(4, 4, 5), w.orrw(4, 4, 7);
            w.ldst(kStrh, 1, 4, kCpu, L.fpuStatus);
            if (o.cc)
                pop();
            break;
        case Kind::kSimd: {
            // As jit.cpp makes them, but SSE's arithmetic (Jit::simdArithmetic):
            // the jumps to the handler's call, for what isn't run here.
            uint8_t *slow[12];
            int nSlow = 0;
            const auto op = SimdOp(o.alu);
            const uint8_t form = o.form;
            const int size = o.size;
            // The processor runs the instruction (Cpu::runsSse, runsSse2).
            if (op != kMmx) {
                w.ldst(kLdrb, 0, 4, kCpu, L.simdLevel);
                w.cmpwi(4, o.cc & 2 ? 2 : 1);
                slow[nSlow++] = w.bcond(kLo);
            }
            // An MMX register an MMX instruction wrote, so its 64 bits are
            // in fpu.mm (Cpu::mmRead's first case).
            auto mmHeld = [&](int r) {
                w.ldst(kLdrb, 0, 4, kCpu, L.fpuMmValid);
                w.movw(5, 1u << r);
                w.tstw(4, 5);
                slow[nSlow++] = w.bcond(kEq);
                w.ldst(kLdrx, 3, 4, kCpu, L.fpuRegs + 8 * size_t(r));
                w.ldst(kLdrx, 3, 5, kCpu, L.fpuMmDouble + 8 * size_t(r));
                w.cmpx(4, 5);
                slow[nSlow++] = w.bcond(kNe);
            };
            const bool storing =
                op == kXmmFromReg || (op == kMovss && form == 0x11) || (op == kMmx && (form == 0x7e || form == 0x7f));
            if (op == kMmx) {
                const bool readsDst = form != 0x6e && form != 0x6f;
                if (readsDst)
                    mmHeld(o.reg);
                if (!o.mem && form != 0x6e && form != 0x7e && (readsDst || form == 0x6f) && !storing)
                    mmHeld(o.rm);
            }
            // The memory operand: in memory, and aligned where it must be,
            // else the handler, which faults as it does.
            if (o.mem) {
                address(o);
                int at = kAddr;
                if (L.low) {
                    w.movw(kT1, L.low);
                    w.rrr(0x4b000000, kT1, kAddr, kT1); // sub w13, w9, w13
                    at = kT1;
                }
                w.movw(kT2, L.span - uint32_t(size));
                w.cmpw(at, kT2);
                slow[nSlow++] = w.bcond(kHi);
                if (o.cc & 1) {
                    w.andLow(4, kAddr, 4);
                    slow[nSlow++] = w.cbnzw(4);
                }
            }
            // A write's pages: the first and the last byte's (marks as for
            // a store).
            auto markPages = [&] {
                for (int k = 0; k < 2; ++k) {
                    if (k == 0)
                        w.lsrwi(kT1, kAddr, 12);
                    else
                        w.addwi(kT1, kAddr, uint32_t(size - 1)), w.lsrwi(kT1, kT1, 12);
                    w.ldstIndexed(kLdrb, kT1, kPages, kT1);
                    marks[nMarks++] = {w.cbnzw(kT1), nullptr};
                    marks[nMarks - 1].back = w.at;
                }
            };
            auto xmmAt = [&](int r) { return L.xmm + 16 * size_t(r); };
            auto mmAt = [&](int r) { return L.fpuMm + 8 * size_t(r); };
            switch (op) {
            case kXmmToReg:
                if (o.mem)
                    w.ldstIndexed(kLdrq, 1, kMemory, kAddr);
                else
                    w.ldst(kLdrq, 4, 1, kCpu, xmmAt(o.rm));
                if (form) {
                    // The bits' logic: ANDPS, ANDNPS (BIC's operands the
                    // other way round), ORPS, XORPS and PXOR.
                    w.ldst(kLdrq, 4, 0, kCpu, xmmAt(o.reg));
                    if (form == 0x55)
                        w.fp(kVbic, 1, 1, 0);
                    else
                        w.fp(form == 0x54 ? kVand : form == 0x56 ? kVorr : kVeor, 1, 0, 1);
                }
                w.ldst(kStrq, 4, 1, kCpu, xmmAt(o.reg));
                break;
            case kXmmFromReg:
                w.ldst(kLdrq, 4, 0, kCpu, xmmAt(o.reg));
                if (o.mem) {
                    markPages();
                    w.ldstIndexed(kStrq, 0, kMemory, kAddr);
                } else
                    w.ldst(kStrq, 4, 0, kCpu, xmmAt(o.rm));
                break;
            case kMovss:
                if (form == 0x10 && o.mem) {
                    w.ldstIndexed(kLdrs, 0, kMemory, kAddr); // the others zeroed
                    w.ldst(kStrq, 4, 0, kCpu, xmmAt(o.reg));
                } else if (form == 0x11 && o.mem) {
                    loadCpu(kVal, xmmAt(o.reg));
                    markPages();
                    w.ldstIndexed(kStrw, kVal, kMemory, kAddr);
                } else {
                    loadCpu(kVal, xmmAt(form == 0x10 ? o.rm : o.reg));
                    storeCpu(kVal, xmmAt(form == 0x10 ? o.reg : o.rm));
                }
                break;
            case kXmmArith:
                break; // never chosen here: simdArithmetic() is false
            case kMmx: {
                // Cpu::mmx's order: the stack top and tags, then the
                // operands, then the result.
                w.ldst(kStrb, 0, kZr, kCpu, L.fpuTop);
                w.ldst(kStrb, 0, kZr, kCpu, L.fpuTags);
                // Cpu::mmWrite of x10: the NaN in the double, the 64 bits
                // beside it, the register marked so.
                auto mmWrite = [&](int r) {
                    w.movx(4, 0xfff84d4d58000000ull | uint64_t(r));
                    w.ldst(kStrx, 3, 4, kCpu, L.fpuRegs + 8 * size_t(r));
                    w.ldst(kStrx, 3, 4, kCpu, L.fpuMmDouble + 8 * size_t(r));
                    w.ldst(kStrx, 3, kVal, kCpu, mmAt(r));
                    w.movw(5, 1u << r);
                    w.ldst(kLdrb, 0, 4, kCpu, L.fpuMmValid);
                    w.orrw(4, 4, 5);
                    w.ldst(kStrb, 0, 4, kCpu, L.fpuMmValid);
                    w.ldst(kLdrb, 0, 4, kCpu, L.fpuExactValid);
                    w.bicw(4, 4, 5);
                    w.ldst(kStrb, 0, 4, kCpu, L.fpuExactValid);
                };
                if (form == 0x7e || form == 0x7f) {
                    w.ldst(kLdrx, 3, kVal, kCpu, mmAt(o.reg));
                    if (!o.mem && form == 0x7e)
                        storeCpu(kVal, regAt(o.rm));
                    else if (!o.mem)
                        mmWrite(o.rm);
                    else {
                        markPages();
                        w.ldstIndexed(form == 0x7f ? kStrx : kStrw, kVal, kMemory, kAddr);
                    }
                    break;
                }
                // The source into x10.
                if (o.mem)
                    w.ldstIndexed(form == 0x6e ? kLdrw : kLdrx, kVal, kMemory, kAddr);
                else if (form == 0x6e)
                    loadCpu(kVal, regAt(o.rm));
                else
                    w.ldst(kLdrx, 3, kVal, kCpu, mmAt(o.rm));
                if (form != 0x6e && form != 0x6f) {
                    // The operation on the destination's 64 bits: the logic
                    // (PANDN BIC's operands the other way round), or the
                    // lanes' wrapping adds and subtracts.
                    w.ldst(kLdrd, 3, 0, kCpu, mmAt(o.reg));
                    w.fp(kFmovToD, 1, kVal);
                    if (form == 0xdf)
                        w.fp(kVbic & ~kVhalf, 0, 1, 0);
                    else if (form == 0xdb || form == 0xeb || form == 0xef)
                        w.fp((form == 0xdb ? kVand : form == 0xeb ? kVorr : kVeor) & ~kVhalf, 0, 0, 1);
                    else
                        w.fp((form >= 0xfc ? kVadd : kVsub) | uint32_t(form & 3) << 22, 0, 0, 1);
                    w.fp(kFmovFromD, kVal, 0);
                }
                mmWrite(o.reg);
                break;
            }
            }
            uint8_t *done = w.b();
            // The handler, called as for kCall.
            for (int k = 0; k < nSlow; ++k)
                Emitter::patch(slow[k], w.at);
            callHandler(o, i);
            Emitter::patch(done, w.at);
            break;
        }
        case Kind::kFnstswAx:
            // AX <- (status & ~(7 << 11)) | top << 11.
            w.ldst(kLdrh, 1, 4, kCpu, L.fpuStatus);
            w.movw(5, 0x3800);
            w.bicw(4, 4, 5);
            st0Index();
            w.orrw(4, 4, 2, 11);
            w.ldst(kStrh, 1, 4, kCpu, regAt(0));
            break;
        default: // kCall, and the kinds not made here
            callHandler(o, i);
            eipSet = true;
            lastMade = Kind::kCall;
            break;
        }
    }
    if (!eipSet) { // the last instruction made here: where it goes on, and its start
        storeImm32(L.eip, end);
        storeImm32(L.start, ops[count - 1].start);
    }
    // On to the next block: straight to its code by a link (the code the
    // dispatch last found for it there, if the code epoch hasn't moved
    // since), else by the dispatch, x15 the link to fill. The link in x0;
    // `target` the address, or kIndirect for w10's, which the link's must
    // match.
    constexpr uint32_t kIndirect = 0xffffffffu;
    auto linkAt = [&](uint32_t target) {
        const bool indirect = target == kIndirect;
        uint8_t *miss[5];
        int nMiss = 0;
        loadCpu(1, L.epoch);
        w.ldst(kLdrw, 2, 2, 0, 0), w.cmpw(2, 1), miss[nMiss++] = w.bcond(kNe);
        if (indirect)
            w.ldst(kLdrw, 2, 2, 0, 4), w.cmpw(2, kVal), miss[nMiss++] = w.bcond(kNe);
        w.ldst(kLdrb, 0, 1, kCpu, L.stop);
        miss[nMiss++] = w.cbnzw(1);
        w.ldst(kLdrx, 3, 2, 0, 8); // the code
        w.op(0xb85f8044);          // ldur w4, [x2, -8]: its count
        w.ldst(kLdrx, 3, 5, kCpu, L.executed);
        w.addx(5, 5, 4);
        w.ldst(kLdrx, 3, 6, kCpu, L.runEnd);
        w.cmpx(5, 6), miss[nMiss++] = w.bcond(kHi);
        w.ldst(kStrx, 3, 5, kCpu, L.executed);
        w.op(0xf85f0046); // ldur x6, [x2, -16]: its entries
        w.ldst(kStrx, 3, 6, kCpu, L.countingOps);
        storeCpu(4, L.countingCount);
        if (indirect)
            storeCpu(kVal, L.countingStart);
        else
            w.movw(1, target), storeCpu(1, L.countingStart);
        w.br(2);
        for (int k = 0; k < nMiss; ++k)
            Emitter::patch(miss[k], w.at);
        w.movxr(kFill, 0);
        w.jump(_dispatch);
    };
    auto link = [&](Link *l, uint32_t target) {
        w.movx(0, reinterpret_cast<uint64_t>(l));
        linkAt(target);
    };
    // A call's return address onto the returns, with the link to the code
    // after it (links[1]).
    auto pushReturn = [&](uint32_t address) {
        w.movx(0, reinterpret_cast<uint64_t>(&_returns));
        w.ldst(kLdrw, 2, 1, 0, 0);
        w.addwi(1, 1, 1);
        w.andLow(1, 1, 5);
        w.ldst(kStrw, 2, 1, 0, 0);
        w.addx(2, 0, 1, 4);
        w.movw(3, address);
        w.ldst(kStrw, 2, 3, 2, 16);
        w.movx(3, reinterpret_cast<uint64_t>(&links[1]));
        w.ldst(kStrx, 3, 3, 2, 24);
    };
    const Op &last = ops[count - 1];
    if (!eipSet) {
        link(&links[0], end);
    } else if (lastMade == Kind::kJmp || lastMade == Kind::kCallRel) {
        if (lastMade == Kind::kCallRel)
            pushReturn(last.start + last.length);
        link(&links[0], last.start + last.length + last.imm);
    } else if (lastMade == Kind::kJmpRm || lastMade == Kind::kCallRm) {
        if (lastMade == Kind::kCallRm) {
            pushReturn(last.start + last.length);
            w.movwr(kVal, kKept); // the target
        }
        link(&links[0], kIndirect);
    } else if (lastMade == Kind::kRet) {
        // The address on top of the returns, if it's the one taken (w10),
        // by its link; else this RET's own, the last it went to.
        w.movx(0, reinterpret_cast<uint64_t>(&_returns));
        w.ldst(kLdrw, 2, 1, 0, 0);
        w.movwr(4, 1);
        w.subwi(1, 1, 1);
        w.andLow(1, 1, 5);
        w.ldst(kStrw, 2, 1, 0, 0); // popped
        w.addx(2, 0, 4, 4);
        w.ldst(kLdrw, 2, 3, 2, 16);
        w.cmpw(3, kVal);
        uint8_t *own1 = w.bcond(kNe);
        w.ldst(kLdrx, 3, 0, 2, 24); // its link
        uint8_t *own2 = w.cbzx(0);
        linkAt(kIndirect);
        Emitter::patch(own1, w.at), Emitter::patch(own2, w.at);
        link(&links[0], kIndirect);
    } else if (lastMade == Kind::kJcc) {
        const uint32_t after = last.start + last.length;
        const uint32_t taken = after + last.imm;
        w.movw(1, taken);
        w.cmpw(kVal, 1); // eip, as the condition made it
        uint8_t *toTaken = w.bcond(kEq);
        link(&links[0], after);
        Emitter::patch(toTaken, w.at);
        link(&links[1], taken);
    } else {
        w.movx(kFill, 0);
        w.jump(_dispatch);
    }
    // A write to a page holding cached code: _codeEpoch on, then back.
    for (int i = 0; i < nMarks; ++i) {
        Emitter::patch(marks[i].from, w.at);
        loadCpu(kT1, L.epoch);
        w.addwi(kT1, kT1, 1);
        storeCpu(kT1, L.epoch);
        w.jump(marks[i].back);
    }
    // Faults: eip and the start as the handler would have had them, then
    // Cpu::memoryFault (which throws; BRK after it, never reached).
    for (int i = 0; i < nFaults; ++i) {
        Emitter::patch(faults[i].from, w.at);
        storeImm32(L.eip, faults[i].op->start + faults[i].op->length);
        storeImm32(L.start, faults[i].op->start);
        w.movxr(0, kCpu);
        w.movwr(1, kAddr);
        w.movw(2, faults[i].access);
        w.call(reinterpret_cast<const void *>(L.memoryFault));
        w.op(0xd4200000); // brk 0
    }
    _used = (size_t(w.at - _base) + 15) & ~size_t(15);
    writable(false);
    flush(header, w.at);
    return code;
}

} // namespace reluva::x86

#endif
