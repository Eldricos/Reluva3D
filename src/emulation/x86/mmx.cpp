// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The MMX instructions of the Pentium MMX, from Intel's instruction set
// reference. The eight 64-bit registers are the x87 registers' mantissas
// (MMi is physical register i, whatever the stack top): every MMX
// instruction but EMMS sets the stack top to 0 and tags all eight valid,
// one that writes MMi sets its exponent and sign to all ones (a NaN to the
// x87), and EMMS tags them all empty. Cpu::Fpu says how the 64 bits are
// kept beside the doubles.

#include "emulation/x86/cpu.h"

#include <cmath>
#include <cstring>
#include <string>

namespace reluva::x86 {

namespace {

uint64_t bitsOf(double v) {
    uint64_t b;
    std::memcpy(&b, &v, 8);
    return b;
}

// What an MMX write leaves in the double: a NaN (exponent all ones, sign
// set, as the 80-bit register gets), one for each register so that a copy
// of it elsewhere on the stack is not taken for that register's own.
double mmxNaN(int i) {
    const uint64_t b = 0xfff84d4d58000000ull | uint64_t(i);
    double v;
    std::memcpy(&v, &b, 8);
    return v;
}

// The 64-bit mantissa of a double as the 80-bit format holds it.
uint64_t mantissaOf(double v) {
    if (std::isnan(v))
        return 0xc000000000000000ull;
    if (std::isinf(v))
        return 0x8000000000000000ull;
    if (v == 0.0)
        return 0;
    int e;
    const double f = std::frexp(std::fabs(v), &e); // [0.5, 1)
    return uint64_t(std::ldexp(f, 64));
}

// The same for a 64-bit integer, exactly.
uint64_t mantissaOf(int64_t v) {
    uint64_t m = v < 0 ? uint64_t(0) - uint64_t(v) : uint64_t(v);
    if (m)
        while (!(m & 0x8000000000000000ull))
            m <<= 1;
    return m;
}

// Lanes of `bits` bits (8, 16, 32): f applied to each pair.
template<int Bits, typename F>
uint64_t lanes(uint64_t a, uint64_t b, F f) {
    constexpr uint64_t kM = Bits == 64 ? ~0ull : (uint64_t(1) << Bits) - 1;
    uint64_t r = 0;
    for (int i = 0; i < 64; i += Bits)
        r |= (uint64_t(f((a >> i) & kM, (b >> i) & kM)) & kM) << i;
    return r;
}

template<int Bits>
int64_t sx(uint64_t v) {
    return int64_t(v << (64 - Bits)) >> (64 - Bits);
}

int64_t clampTo(int64_t v, int64_t lo, int64_t hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

uint64_t unpack(uint64_t a, uint64_t b, int bits, bool high) {
    // Interleaves the low (or high) halves of a and b: a's lane first.
    const uint64_t m = bits == 32 ? 0xffffffffull : (uint64_t(1) << bits) - 1;
    const int n = 32 / bits;
    const int from = high ? 32 : 0;
    uint64_t r = 0;
    for (int i = 0; i < n; ++i) {
        r |= ((a >> (from + i * bits)) & m) << (2 * i * bits);
        r |= ((b >> (from + i * bits)) & m) << ((2 * i + 1) * bits);
    }
    return r;
}

// Each lane shifted by `count` (the whole 64-bit count: past the lane's
// width a logical shift gives 0, an arithmetic one the sign).
template<int Bits>
uint64_t shiftLanes(uint64_t v, uint64_t count, int kind) { // kind 0 left, 1 logical right, 2 arithmetic right
    if (count >= uint64_t(Bits)) {
        if (kind != 2)
            return 0;
        count = Bits - 1;
    }
    const int c = int(count);
    return lanes<Bits>(v, 0, [&](uint64_t x, uint64_t) -> uint64_t {
        if (kind == 0)
            return x << c;
        if (kind == 1)
            return x >> c;
        return uint64_t(sx<Bits>(x) >> c);
    });
}

uint64_t shiftBy(uint64_t v, uint64_t count, int bits, int kind) {
    if (bits == 16)
        return shiftLanes<16>(v, count, kind);
    if (bits == 32)
        return shiftLanes<32>(v, count, kind);
    if (count >= 64)
        return 0;
    return kind == 0 ? v << count : v >> count;
}

// The operations done in each 64 bits alone, the same on an MMX register as
// on each half of an XMM one: their result, or false for another.
bool laneWise(uint8_t op, uint64_t dst, uint64_t src, uint64_t &result) {
    switch (op) {
    case 0x64:
        result = lanes<8>(dst, src, [](uint64_t a, uint64_t b) { return sx<8>(a) > sx<8>(b) ? ~0ull : 0; });
        return true; // PCMPGTB
    case 0x65:
        result = lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return sx<16>(a) > sx<16>(b) ? ~0ull : 0; });
        return true; // PCMPGTW
    case 0x66:
        result = lanes<32>(dst, src, [](uint64_t a, uint64_t b) { return sx<32>(a) > sx<32>(b) ? ~0ull : 0; });
        return true; // PCMPGTD
    case 0x74:
        result = lanes<8>(dst, src, [](uint64_t a, uint64_t b) { return a == b ? ~0ull : 0; });
        return true; // PCMPEQB
    case 0x75:
        result = lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return a == b ? ~0ull : 0; });
        return true; // PCMPEQW
    case 0x76:
        result = lanes<32>(dst, src, [](uint64_t a, uint64_t b) { return a == b ? ~0ull : 0; });
        return true; // PCMPEQD
    case 0xd4:
        result = dst + src;
        return true; // PADDQ
    case 0xfb:
        result = dst - src;
        return true; // PSUBQ
    case 0xf4:
        result = (dst & 0xffffffffull) * (src & 0xffffffffull);
        return true; // PMULUDQ: the low doublewords' product
    case 0xd5:
        result = lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return uint64_t(sx<16>(a) * sx<16>(b)); });
        return true; // PMULLW
    case 0xe5:
        result = lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return uint64_t((sx<16>(a) * sx<16>(b)) >> 16); });
        return true; // PMULHW
    case 0xf5: // PMADDWD: two products of words summed into each dword (0x8000 * 0x8000 twice wraps to 0x80000000)
        result = lanes<32>(dst, src, [](uint64_t a, uint64_t b) {
            return uint64_t(sx<16>(a) * sx<16>(b) + sx<16>(a >> 16) * sx<16>(b >> 16));
        });
        return true;
    case 0xdb:
        result = dst & src;
        return true; // PAND
    case 0xdf:
        result = ~dst & src;
        return true; // PANDN
    case 0xeb:
        result = dst | src;
        return true; // POR
    case 0xef:
        result = dst ^ src;
        return true; // PXOR
    case 0xfc:
        result = lanes<8>(dst, src, [](uint64_t a, uint64_t b) { return a + b; });
        return true; // PADDB
    case 0xfd:
        result = lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return a + b; });
        return true; // PADDW
    case 0xfe:
        result = lanes<32>(dst, src, [](uint64_t a, uint64_t b) { return a + b; });
        return true; // PADDD
    case 0xf8:
        result = lanes<8>(dst, src, [](uint64_t a, uint64_t b) { return a - b; });
        return true; // PSUBB
    case 0xf9:
        result = lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return a - b; });
        return true; // PSUBW
    case 0xfa:
        result = lanes<32>(dst, src, [](uint64_t a, uint64_t b) { return a - b; });
        return true; // PSUBD
    case 0xec:
        result = lanes<8>(dst, src,
                          [](uint64_t a, uint64_t b) { return uint64_t(clampTo(sx<8>(a) + sx<8>(b), -128, 127)); });
        return true; // PADDSB
    case 0xed:
        result = lanes<16>(
            dst, src, [](uint64_t a, uint64_t b) { return uint64_t(clampTo(sx<16>(a) + sx<16>(b), -32768, 32767)); });
        return true; // PADDSW
    case 0xe8:
        result = lanes<8>(dst, src,
                          [](uint64_t a, uint64_t b) { return uint64_t(clampTo(sx<8>(a) - sx<8>(b), -128, 127)); });
        return true; // PSUBSB
    case 0xe9:
        result = lanes<16>(
            dst, src, [](uint64_t a, uint64_t b) { return uint64_t(clampTo(sx<16>(a) - sx<16>(b), -32768, 32767)); });
        return true; // PSUBSW
    case 0xdc:
        result = lanes<8>(dst, src, [](uint64_t a, uint64_t b) { return uint64_t(clampTo(int64_t(a + b), 0, 255)); });
        return true; // PADDUSB
    case 0xdd:
        result =
            lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return uint64_t(clampTo(int64_t(a + b), 0, 65535)); });
        return true; // PADDUSW
    case 0xd8:
        result = lanes<8>(dst, src,
                          [](uint64_t a, uint64_t b) { return uint64_t(clampTo(int64_t(a) - int64_t(b), 0, 255)); });
        return true; // PSUBUSB
    case 0xd9:
        result = lanes<16>(dst, src,
                           [](uint64_t a, uint64_t b) { return uint64_t(clampTo(int64_t(a) - int64_t(b), 0, 65535)); });
        return true; // PSUBUSW
    case 0xda:
        result = lanes<8>(dst, src, [](uint64_t a, uint64_t b) { return a < b ? a : b; });
        return true; // PMINUB
    case 0xde:
        result = lanes<8>(dst, src, [](uint64_t a, uint64_t b) { return a > b ? a : b; });
        return true; // PMAXUB
    case 0xea:
        result = lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return sx<16>(a) < sx<16>(b) ? a : b; });
        return true; // PMINSW
    case 0xee:
        result = lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return sx<16>(a) > sx<16>(b) ? a : b; });
        return true; // PMAXSW
    case 0xe0:
        result = lanes<8>(dst, src, [](uint64_t a, uint64_t b) { return (a + b + 1) >> 1; });
        return true; // PAVGB
    case 0xe3:
        result = lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return (a + b + 1) >> 1; });
        return true; // PAVGW
    case 0xe4:
        result = lanes<16>(dst, src, [](uint64_t a, uint64_t b) { return (a * b) >> 16; });
        return true; // PMULHUW
    case 0xf6: {     // PSADBW: the bytes' absolute differences summed, in the low word
        uint64_t sum = 0;
        for (int i = 0; i < 64; i += 8) {
            const int64_t d = int64_t((dst >> i) & 0xff) - int64_t((src >> i) & 0xff);
            sum += uint64_t(d < 0 ? -d : d);
        }
        result = sum;
        return true;
    }
    default:
        return false;
    }
}

// PACKSSWB, PACKUSWB and PACKSSDW: a's lanes narrowed, then b's.
uint64_t pack(uint8_t op, uint64_t a, uint64_t b) {
    const bool words = op == 0x6b;
    const int from = words ? 32 : 16;
    const int to = words ? 16 : 8;
    const int n = 64 / from;
    const int64_t lo = op == 0x67 ? 0 : words ? -32768 : -128;
    const int64_t hi = op == 0x67 ? 255 : words ? 32767 : 127;
    uint64_t result = 0;
    for (int i = 0; i < 2 * n; ++i) {
        const uint64_t v = ((i < n ? a : b) >> ((i % n) * from)) & (words ? 0xffffffffull : 0xffffull);
        const int64_t s = words ? sx<32>(v) : sx<16>(v);
        result |= (uint64_t(clampTo(s, lo, hi)) & ((uint64_t(1) << to) - 1)) << (i * to);
    }
    return result;
}

// The shift of 0f 71-73's /r: 0 left, 1 logical right, 2 arithmetic, -1
// none (73 /3 and /7 are the XMM registers' byte shifts).
int immediateShift(uint8_t op, int r) {
    return r == 6 ? 0 : r == 2 ? 1 : r == 4 && op != 0x73 ? 2 : -1;
}

// The shifts by a count in a register or memory, 0f d1-d3, e1-e2, f1-f3: the
// lane's width and the kind, or 0.
int shiftWidth(uint8_t op) {
    switch (op & 0x0f) {
    case 1:
        return 16;
    case 2:
        return 32;
    case 3:
        return op == 0xe3 ? 0 : 64;
    default:
        return 0;
    }
}

int shiftKind(uint8_t op) {
    return op >= 0xf0 ? 0 : op >= 0xe0 ? 2 : 1;
}

bool isShiftByRegister(uint8_t op) {
    return (op >= 0xd1 && op <= 0xd3) || op == 0xe1 || op == 0xe2 || (op >= 0xf1 && op <= 0xf3);
}

} // namespace

uint64_t Cpu::mmRead(int i) const {
    const unsigned bit = 1u << i;
    const double v = fpu.regs[size_t(i)];
    if ((fpu.mmValid & bit) && bitsOf(v) == fpu.mmDouble[size_t(i)])
        return fpu.mm[size_t(i)];
    if ((fpu.exactValid & bit) && double(fpu.exact[size_t(i)]) == v)
        return mantissaOf(fpu.exact[size_t(i)]);
    return mantissaOf(v);
}

void Cpu::mmWrite(int i, uint64_t v) {
    const unsigned bit = 1u << i;
    fpu.regs[size_t(i)] = mmxNaN(i);
    fpu.mm[size_t(i)] = v;
    fpu.mmDouble[size_t(i)] = bitsOf(fpu.regs[size_t(i)]);
    fpu.mmValid |= uint8_t(bit);
    fpu.exactValid &= uint8_t(~bit);
}

void Cpu::mmx(uint8_t op) {
    if (op == 0x77) { // EMMS
        fpu.tags = 0xff;
        return;
    }
    switch (op) {
    case 0x70:
    case 0xd7:
    case 0xda:
    case 0xde:
    case 0xe0:
    case 0xe3:
    case 0xe4:
    case 0xe7:
    case 0xea:
    case 0xee:
    case 0xf6:
    case 0xf7:
        if (!runsSse() && !runsAmdMmx())
            undefined("instruction 0f " + std::to_string(op) + " (SSE's MMX instructions): the processor hasn't it");
        mmxExtension(op);
        return;
    case 0xd4:
    case 0xf4:
    case 0xfb:
        if (!runsSse2())
            undefined("instruction 0f " + std::to_string(op) + " (SSE2's MMX instructions): the processor hasn't it");
        break;
    default:
        break;
    }
    decodeModrm();
    fpu.top = 0;
    fpu.tags = 0;
    const int r = _d.regField;
    // The source operand: an MMX register or 64 bits of memory.
    auto source = [&]() { return _d.memoryOperand ? loadQword(_d.address) : mmRead(_d.rm); };
    // The low unpacks read 32 bits of memory.
    auto sourceLow = [&]() { return _d.memoryOperand ? uint64_t(load(_d.address, 4)) : mmRead(_d.rm); };
    const uint64_t dst = mmRead(r);
    uint64_t result;
    switch (op) {
    case 0x60:
        result = unpack(dst, sourceLow(), 8, false);
        break; // PUNPCKLBW
    case 0x61:
        result = unpack(dst, sourceLow(), 16, false);
        break; // PUNPCKLWD
    case 0x62:
        result = unpack(dst, sourceLow(), 32, false);
        break; // PUNPCKLDQ
    case 0x68:
        result = unpack(dst, source(), 8, true);
        break; // PUNPCKHBW
    case 0x69:
        result = unpack(dst, source(), 16, true);
        break; // PUNPCKHWD
    case 0x6a:
        result = unpack(dst, source(), 32, true);
        break; // PUNPCKHDQ
    case 0x63: // PACKSSWB
    case 0x67: // PACKUSWB
    case 0x6b: // PACKSSDW
        result = pack(op, dst, source());
        break;
    case 0x6e: // MOVD mm, r/m32
        result = _d.memoryOperand ? load(_d.address, 4) : reg[_d.rm];
        break;
    case 0x6f:
        result = source();
        break; // MOVQ mm, mm/m64
    case 0x7e: // MOVD r/m32, mm
        if (_d.memoryOperand)
            store(_d.address, uint32_t(dst), 4);
        else
            reg[_d.rm] = uint32_t(dst);
        return;
    case 0x7f: // MOVQ mm/m64, mm
        if (_d.memoryOperand)
            storeQword(_d.address, dst);
        else
            mmWrite(_d.rm, dst);
        return;
    case 0x71:   // PSRLW/PSRAW/PSLLW mm, imm8
    case 0x72:   // PSRLD/PSRAD/PSLLD mm, imm8
    case 0x73: { // PSRLQ/PSLLQ mm, imm8
        if (_d.memoryOperand)
            undefined("undefined instruction 0f " + std::to_string(op) + " with a memory operand");
        const uint64_t count = fetch8();
        const int kind = immediateShift(op, r);
        if (kind < 0)
            undefined("undefined instruction 0f " + std::to_string(op) + " /" + std::to_string(r));
        mmWrite(_d.rm, shiftBy(mmRead(_d.rm), count, op == 0x71 ? 16 : op == 0x72 ? 32 : 64, kind));
        return;
    }
    default:
        if (isShiftByRegister(op)) {
            result = shiftBy(dst, source(), shiftWidth(op), shiftKind(op));
            break;
        }
        if (!laneWise(op, dst, source(), result))
            undefined("instruction 0f " + std::to_string(op) +
                      " not implemented (not an MMX instruction of the Pentium MMX)");
        break;
    }
    mmWrite(r, result);
}

void Cpu::mmxExtension(uint8_t op) {
    decodeModrm();
    fpu.top = 0;
    fpu.tags = 0;
    const int r = _d.regField;
    auto source = [&]() { return _d.memoryOperand ? loadQword(_d.address) : mmRead(_d.rm); };
    auto needsRegister = [&] {
        if (_d.memoryOperand)
            undefined("undefined instruction 0f " + std::to_string(op) + " with a memory operand");
    };
    const uint64_t dst = mmRead(r);
    uint64_t result;
    switch (op) {
    case 0x70: { // PSHUFW mm, mm/m64, imm8
        const uint64_t s = source();
        const unsigned order = fetch8();
        result = 0;
        for (int i = 0; i < 4; ++i)
            result |= ((s >> (16 * ((order >> (2 * i)) & 3))) & 0xffff) << (16 * i);
        break;
    }
    case 0xd7: { // PMOVMSKB r32, mm: each byte's top bit
        needsRegister();
        const uint64_t s = mmRead(_d.rm);
        uint32_t mask = 0;
        for (int i = 0; i < 8; ++i)
            mask |= uint32_t((s >> (8 * i + 7)) & 1) << i;
        reg[r] = mask;
        return;
    }
    case 0xe7: // MOVNTQ m64, mm
        if (!_d.memoryOperand)
            undefined("undefined instruction 0f e7 with a register operand");
        storeQword(_d.address, dst);
        return;
    case 0xf7: { // MASKMOVQ mm, mm: the bytes whose mask byte's top bit is set, to DS:EDI
        needsRegister();
        const uint64_t mask = mmRead(_d.rm);
        for (uint32_t i = 0; i < 8; ++i)
            if ((mask >> (8 * i + 7)) & 1)
                store(_d.segment + reg[EDI] + i, uint32_t(dst >> (8 * i)) & 0xff, 1);
        return;
    }
    default:
        laneWise(op, dst, source(), result);
        break;
    }
    mmWrite(r, result);
}

void Cpu::xmmInteger(uint8_t op, uint8_t form) {
    // Which forms there are: 66 for all, and F3 or F2 for a few moves and
    // shuffles; F2 F0 is SSE3's.
    const bool rep = form == 0xf3 && (op == 0x6f || op == 0x7e || op == 0x7f || op == 0x70 || op == 0xd6);
    const bool repne = form == 0xf2 && (op == 0x70 || op == 0xd6 || op == 0xf0);
    const bool defined = form == 0x66 ? op != 0x77 && op != 0xf0 && op != 0xff && op != 0x7c && op != 0x7d &&
                                            op != 0x78 && op != 0x79 && op != 0x7a && op != 0x7b && op != 0xd0
                                      : rep || repne;
    auto text = [&] {
        static const char kDigits[] = "0123456789abcdef";
        return std::string(form == 0x66   ? "66"
                           : form == 0xf3 ? "f3"
                                          : "f2") +
               " 0f " + kDigits[op >> 4] + kDigits[op & 15];
    };
    if (!defined)
        undefined("undefined instruction " + text());
    const bool sse3 = op == 0xf0;
    if (sse3 ? !runsSse3() : !runsSse2())
        undefined("instruction " + text() + (sse3 ? " (SSE3)" : " (SSE2)") + ": the processor hasn't it" +
                  (cpuProfile && !osSavesSse ? ", or the system doesn't keep it" : ""));
    decodeModrm();
    const bool memory = _d.memoryOperand;
    const uint32_t a = _d.address;
    const int r = _d.regField;
    using Xmm = std::array<uint32_t, 4>;
    auto low = [](const Xmm &x) { return x[0] | uint64_t(x[1]) << 32; };
    auto high = [](const Xmm &x) { return x[2] | uint64_t(x[3]) << 32; };
    auto halves = [](uint64_t lo, uint64_t hi) -> Xmm {
        return {uint32_t(lo), uint32_t(lo >> 32), uint32_t(hi), uint32_t(hi >> 32)};
    };
    auto needsMemory = [&] {
        if (!memory)
            undefined("undefined instruction " + text() + " with a register operand");
    };
    auto needsRegister = [&] {
        if (memory)
            undefined("undefined instruction " + text() + " with a memory operand");
    };
    Xmm &dst = sse.xmm[size_t(r)];
    // 128 bits, 16-aligned in memory but for MOVDQU and LDDQU.
    auto source = [&](bool aligned = true) -> Xmm {
        if (!memory)
            return sse.xmm[_d.rm];
        if (aligned && (a & 15))
            protectionFault("a 16-byte operand not 16-aligned");
        return loadXmm(a);
    };
    auto storeAligned = [&](const Xmm &v) {
        if (a & 15)
            protectionFault("a 16-byte store not 16-aligned");
        storeXmm(a, v);
    };
    const Xmm d = dst;
    switch (op) {
    case 0x60:   // PUNPCKLBW
    case 0x61:   // PUNPCKLWD
    case 0x62: { // PUNPCKLDQ: the low halves interleaved
        const int bits = 8 << (op - 0x60);
        const uint64_t s = low(source());
        dst = halves(unpack(low(d), s, bits, false), unpack(low(d), s, bits, true));
        return;
    }
    case 0x68:   // PUNPCKHBW
    case 0x69:   // PUNPCKHWD
    case 0x6a: { // PUNPCKHDQ: the high halves
        const int bits = 8 << (op - 0x68);
        const uint64_t s = high(source());
        dst = halves(unpack(high(d), s, bits, false), unpack(high(d), s, bits, true));
        return;
    }
    case 0x6c: // PUNPCKLQDQ
        dst = halves(low(d), low(source()));
        return;
    case 0x6d: // PUNPCKHQDQ
        dst = halves(high(d), high(source()));
        return;
    case 0x63:   // PACKSSWB
    case 0x67:   // PACKUSWB
    case 0x6b: { // PACKSSDW
        const Xmm s = source();
        dst = halves(pack(op, low(d), high(d)), pack(op, low(s), high(s)));
        return;
    }
    case 0x6e: // MOVD xmm, r/m32
        dst = {memory ? load(a, 4) : reg[_d.rm], 0, 0, 0};
        return;
    case 0x6f: // MOVDQA, MOVDQU (f3) xmm, xmm/m128
        dst = source(form == 0x66);
        return;
    case 0x7f: // MOVDQA, MOVDQU xmm/m128, xmm
        if (!memory)
            sse.xmm[_d.rm] = d;
        else if (form == 0x66)
            storeAligned(d);
        else
            storeXmm(a, d);
        return;
    case 0x7e:
        if (form == 0xf3) { // MOVQ xmm, xmm/m64
            dst = halves(memory ? loadQword(a) : low(sse.xmm[_d.rm]), 0);
        } else if (memory) { // MOVD r/m32, xmm
            store(a, d[0], 4);
        } else
            reg[_d.rm] = d[0];
        return;
    case 0x70: { // PSHUFD (66), PSHUFHW (f3), PSHUFLW (f2) xmm, xmm/m128, imm8
        const Xmm s = source();
        const unsigned order = fetch8();
        if (form == 0x66) {
            dst = {s[order & 3], s[(order >> 2) & 3], s[(order >> 4) & 3], s[order >> 6]};
            return;
        }
        auto words = [order](uint64_t v) {
            uint64_t w = 0;
            for (int i = 0; i < 4; ++i)
                w |= ((v >> (16 * ((order >> (2 * i)) & 3))) & 0xffff) << (16 * i);
            return w;
        };
        dst = form == 0xf3 ? halves(low(s), words(high(s))) : halves(words(low(s)), high(s));
        return;
    }
    case 0x71:
    case 0x72:
    case 0x73: { // the shifts by an immediate, each half; 73 /3 and /7 by bytes, all 128 bits
        needsRegister();
        const unsigned count = fetch8();
        Xmm &x = sse.xmm[_d.rm];
        if (op == 0x73 && (r == 3 || r == 7)) { // PSRLDQ, PSLLDQ
            uint8_t bytes[16];
            uint8_t out[16] = {};
            std::memcpy(bytes, x.data(), 16);
            for (unsigned i = 0; i < 16; ++i) {
                const unsigned from = r == 3 ? i + count : i - count;
                if (count < 16 && (r == 3 ? i + count < 16 : i >= count))
                    out[i] = bytes[from];
            }
            std::memcpy(x.data(), out, 16);
            return;
        }
        const int kind = immediateShift(op, r);
        if (kind < 0)
            undefined("undefined instruction " + text() + " /" + std::to_string(r));
        const int bits = op == 0x71 ? 16 : op == 0x72 ? 32 : 64;
        x = halves(shiftBy(low(x), count, bits, kind), shiftBy(high(x), count, bits, kind));
        return;
    }
    case 0xd6:
        if (form == 0x66) { // MOVQ xmm/m64, xmm: the low 64 bits, the rest zeroed in a register
            if (memory)
                storeQword(a, low(d));
            else
                sse.xmm[_d.rm] = halves(low(d), 0);
            return;
        }
        needsRegister();
        fpu.top = 0;
        fpu.tags = 0;
        if (form == 0xf3) // MOVQ2DQ xmm, mm
            dst = halves(mmRead(_d.rm), 0);
        else // MOVDQ2Q mm, xmm
            mmWrite(r & 7, low(sse.xmm[_d.rm]));
        return;
    case 0xd7: { // PMOVMSKB r32, xmm: each byte's top bit
        needsRegister();
        const Xmm s = sse.xmm[_d.rm];
        uint32_t mask = 0;
        for (int i = 0; i < 16; ++i)
            mask |= ((s[size_t(i / 4)] >> (8 * (i % 4) + 7)) & 1) << i;
        reg[r] = mask;
        return;
    }
    case 0xe7: // MOVNTDQ m128, xmm
        needsMemory();
        storeAligned(d);
        return;
    case 0xf0: // LDDQU xmm, m128: unaligned
        needsMemory();
        dst = loadXmm(a);
        return;
    case 0xf7: { // MASKMOVDQU xmm, xmm: the bytes whose mask byte's top bit is set, to DS:EDI
        needsRegister();
        const Xmm mask = sse.xmm[_d.rm];
        for (uint32_t i = 0; i < 16; ++i)
            if ((mask[i / 4] >> (8 * (i % 4) + 7)) & 1)
                store(_d.segment + reg[EDI] + i, (d[i / 4] >> (8 * (i % 4))) & 0xff, 1);
        return;
    }
    default: {
        const Xmm s = source();
        if (isShiftByRegister(op)) { // the count is the low 64 bits'
            const uint64_t count = low(s);
            dst = halves(shiftBy(low(d), count, shiftWidth(op), shiftKind(op)),
                         shiftBy(high(d), count, shiftWidth(op), shiftKind(op)));
            return;
        }
        uint64_t lo;
        uint64_t hi;
        if (!laneWise(op, low(d), low(s), lo) || !laneWise(op, high(d), high(s), hi))
            undefined("undefined instruction " + text());
        dst = halves(lo, hi);
        return;
    }
    }
}

} // namespace reluva::x86
