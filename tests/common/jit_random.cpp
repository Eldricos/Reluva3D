// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The x86 emulator's native code against its interpreter: random runs of
// x87 and integer instructions, on floats of every sort, with precision
// and rounding control changed on the way and some that fault, each
// leaving the same registers, x87 unit, memory and instruction count.
//
//   reluva-tests common.unit.jit_random

#include "emulation/x86/cpu.h"
#include "tests/support/test.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kMemory = 1u << 20;
constexpr uint32_t kData = 0x10000;
constexpr uint32_t kDataSize = 0x200;
constexpr uint32_t kControls = kDataSize - 16; // control words, from here in the data
constexpr uint32_t kCode = 0x3000;
constexpr uint32_t kStack = 0x80000;

class Generator {
public:
    /** @param exact Whether it may load 64-bit integers, as Cpu::exactX87 keeps them. */
    Generator(uint32_t seed, bool exact) : _random(seed), _exact(exact) {}
    uint32_t pick(uint32_t n) { return uint32_t(_random() % n); }
    uint32_t any() { return uint32_t(_random()); }
    template<size_t N>
    uint8_t of(const uint8_t (&from)[N]) {
        return from[pick(uint32_t(N))];
    }

    /** A float of any sort: often an ordinary one. */
    float number() {
        switch (pick(12)) {
        case 0:
            return pick(2) ? 0.0f : -0.0f;
        case 1:
            return std::numeric_limits<float>::infinity() * (pick(2) ? 1.0f : -1.0f);
        case 2:
            return fromBits(0x7fc00000u | any()); // a NaN
        case 3:
            return fromBits(0x7f800001u | (any() & 0x803fffffu)); // a signalling one
        case 4:
            return fromBits(any() & 0x807fffffu); // too small to be normal
        case 5:
            return fromBits(any());
        default:
            return float(int32_t(any()) >> pick(24)) / 256.0f;
        }
    }

    /** One instruction. EBX, ECX, ESI and EDI address memory: the first two are only read, the others move a little. */
    std::vector<uint8_t> instruction(bool faults) {
        _bytes.clear();
        _faults = faults;
        if (pick(5) < 3)
            floating();
        else
            integer();
        return _bytes;
    }
    /** What puts ESP, ESI and EDI back as they were: the end of a program. */
    std::vector<uint8_t> end() {
        _bytes.clear();
        for (const uint8_t r : {4, 6, 7})
            if (_moved[r])
                move(r);
        return _bytes;
    }

private:
    /** Moves one of them up or down, or back. */
    void move(uint8_t r) {
        const int by = _moved[r] ? -_moved[r] : r == 4 ? -4 * int(1 + pick(8)) : 4 * int(pick(2)) * 2 - 4;
        _moved[r] += by;
        if (pick(2))
            put({0x83, uint8_t(0xc0 | r), uint8_t(by)}); // ADD
        else
            put({0x83, uint8_t(0xe8 | r), uint8_t(-by)}); // SUB
    }
    static float fromBits(uint32_t bits) {
        float f;
        std::memcpy(&f, &bits, 4);
        return f;
    }
    void put(std::initializer_list<uint8_t> bytes) { _bytes.insert(_bytes.end(), bytes); }
    void put32(uint32_t v) { put({uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)}); }
    /** A memory operand, of ModRM's register field `r`. */
    void memory(uint32_t r) {
        const auto modrm = [&](uint32_t mod, uint32_t rm) { put({uint8_t(mod << 6 | r << 3 | rm)}); };
        const uint8_t d = uint8_t(pick(0x70));
        if (_faults && pick(12) == 0) { // [edi], or past it
            modrm(1, 7), put({uint8_t(pick(12))});
            return;
        }
        switch (pick(7)) {
        case 6: // [esi + d8]
            modrm(1, 6), put({d});
            break;
        case 0: // [ebx]
            modrm(0, 3);
            break;
        case 1: // [ebx + d8]
            modrm(1, 3), put({d});
            break;
        case 2: // [esi + ecx * n + d8]
            modrm(1, 4), put({uint8_t(pick(4) << 6 | 0x0e), d});
            break;
        case 3: // [ecx * n + d32]
            modrm(0, 4), put({uint8_t(pick(4) << 6 | 0x0d)}), put32(kData + d);
            break;
        case 4: // [d32]
            modrm(0, 5), put32(kData + d);
            break;
        default: { // [esp + d8], above the return address or below it
            const uint32_t lowered = uint32_t(-_moved[4]);
            const uint32_t at = lowered >= 8 && pick(2) ? pick(lowered - 7) : lowered + 4 + pick(0x20);
            modrm(1, 4), put({0x24, uint8_t(at)});
            break;
        }
        }
    }
    void floating() {
        const uint8_t i = uint8_t(pick(8) < 6 ? pick(4) : pick(8)); // st(i), most often a near one
        switch (pick(14)) {
        case 0:
        case 1:
        case 2: // arithmetic on a float, and now and then on the others
            put({pick(3) ? uint8_t(0xd8) : of({0xda, 0xdc, 0xde})});
            memory(pick(8));
            break;
        case 3:
        case 4:
        case 5: // loads
            switch (pick(8)) {
            case 0:
                put({of({0xdd, 0xdb, 0xdf})}), memory(0);
                break;
            case 1:
                put({uint8_t(_exact ? 0xdf : 0xdd)}), memory(_exact ? 5 : 0);
                break;
            default:
                put({0xd9}), memory(0);
                break;
            }
            break;
        case 6:
        case 7: // stores
            switch (pick(8)) {
            case 0:
                put({of({0xdd, 0xdf})}), memory(2 + pick(2));
                break;
            case 1:
            case 2:
                put({0xdb}), memory(2 + pick(2));
                break;
            case 3:
                put({0xdf}), memory(7);
                break;
            default:
                put({0xd9}), memory(2 + pick(2));
                break;
            }
            break;
        case 8:
        case 9: { // arithmetic on the stack
            const uint8_t op = of({0xd8, 0xdc, 0xde});
            const uint8_t r = op == 0xd8 ? uint8_t(pick(8)) : of({0, 1, 4, 5, 6, 7});
            put({op, uint8_t(0xc0 | r << 3 | i)});
            break;
        }
        case 10: // moves on it
            put({0xd9, uint8_t((pick(2) ? 0xc0 : 0xc8) | i)});
            break;
        case 11:
            put({0xdd, uint8_t((pick(2) ? 0xd0 : 0xd8) | i)});
            break;
        case 12: // FCHS, FABS, FTST, FLD1, FLDZ, FSQRT, FNSTSW AX, FCOMPP, FINCSTP, FDECSTP
            switch (pick(8)) {
            case 0:
                put({0xdf, 0xe0});
                break;
            case 1:
                put({0xde, 0xd9});
                break;
            default:
                put({0xd9, of({0xe0, 0xe1, 0xe4, 0xe8, 0xee, 0xfa, 0xf6, 0xf7})});
                break;
            }
            break;
        default: // FLDCW of one of the words there, FNSTCW
            if (pick(3))
                put({0xd9, 0x2d}), put32(kData + kControls + 2 * pick(8));
            else
                put({0xd9}), memory(7);
            break;
        }
    }
    void integer() {
        static constexpr uint8_t kFree[] = {0, 2, 5};         // EAX, EDX, EBP
        static constexpr uint8_t kFreeBytes[] = {0, 2, 4, 6}; // AL, DL, AH, DH
        const bool byte = pick(3) == 0;
        const bool word = !byte && pick(6) == 0;
        const uint8_t to = byte ? of(kFreeBytes) : of(kFree);
        const uint8_t from = uint8_t(pick(8));
        const uint8_t wide = byte ? 0 : 1;
        const auto prefix = [&] {
            if (word)
                put({0x66});
        };
        const auto immediate = [&] {
            put({uint8_t(any())});
            if (!byte)
                put({uint8_t(any())});
            if (!byte && !word)
                put({uint8_t(any()), uint8_t(any())});
        };
        switch (pick(19)) {
        case 0: // ALU r, m
            prefix(), put({uint8_t(pick(8) << 3 | 2 | wide)}), memory(to);
            break;
        case 1: // m, r
            prefix(), put({uint8_t(pick(8) << 3 | wide)}), memory(from);
            break;
        case 2: // r, r
            prefix(), put({uint8_t(pick(8) << 3 | wide), uint8_t(0xc0 | from << 3 | to)});
            break;
        case 3: { // r/m, imm
            prefix(), put({uint8_t(0x80 | wide)});
            const uint8_t op = uint8_t(pick(8));
            if (pick(2))
                memory(op);
            else
                put({uint8_t(0xc0 | op << 3 | to)});
            immediate();
            break;
        }
        case 4: // MOV r, m
            prefix(), put({uint8_t(0x8a | wide)}), memory(to);
            break;
        case 5: // m, r
            prefix(), put({uint8_t(0x88 | wide)}), memory(from);
            break;
        case 6: // r, r
            prefix(), put({uint8_t(0x88 | wide), uint8_t(0xc0 | from << 3 | to)});
            break;
        case 7: // m or r, imm
            prefix(), put({uint8_t(0xc6 | wide)});
            if (pick(2))
                memory(0);
            else
                put({uint8_t(0xc0 | to)});
            immediate();
            break;
        case 8: { // MOVZX, MOVSX
            prefix();
            put({0x0f, of({0xb6, 0xb7, 0xbe, 0xbf})});
            if (pick(2))
                memory(of(kFree));
            else
                put({uint8_t(0xc0 | of(kFree) << 3 | from)});
            break;
        }
        case 9: // LEA
            put({0x8d}), memory(of(kFree));
            break;
        case 10: // INC, DEC, NOT, NEG
            prefix();
            put({uint8_t((pick(2) ? 0xfe : 0xf6) | wide)});
            put({uint8_t((_bytes.back() >= 0xfe ? 0xc0 | pick(2) << 3 : 0xd0 | pick(2) << 3) | to)});
            break;
        case 11: // shifts of a register or memory
            put({0xc1});
            if (pick(2))
                memory(4 + pick(4));
            else
                put({uint8_t(0xe0 | pick(4) << 3 | of(kFree))});
            put({uint8_t(1 + pick(31))});
            break;
        case 12: // PUSH r or m; POP r
            if (pick(2))
                put({uint8_t(0x50 | from)});
            else
                put({0xff}), memory(6);
            put({uint8_t(0x58 | of(kFree))});
            break;
        case 13: // IMUL
            prefix(), put({0x0f, 0xaf}), memory(of(kFree));
            break;
        case 14: // MUL, IMUL of EAX, SHLD, SHRD
            if (pick(2)) {
                put({0xf7}), memory(4 + pick(2));
            } else {
                put({0x0f, of({0xa4, 0xac})}), memory(from), put({uint8_t(1 + pick(31))});
            }
            break;
        case 15: // SETcc; CDQ
            if (pick(3))
                put({0x0f, uint8_t(0x90 | pick(16)), uint8_t(0xc0 | of(kFreeBytes))});
            else
                put({0x99});
            break;
        case 16: // ESP, ESI or EDI moved
            move(of({4, 6, 7}));
            break;
        case 17: // INC, DEC by their short forms
            put({uint8_t((pick(2) ? 0x40 : 0x48) | of(kFree))});
            break;
        default: // Jcc to the next instruction: the block's end
            put({uint8_t(0x70 | pick(16)), 0});
            break;
        }
    }

    std::mt19937 _random;
    bool _exact;
    std::vector<uint8_t> _bytes;
    bool _faults = false;
    std::array<int, 8> _moved{}; // how far each register is from where it began
};

/** What a run leaves. */
struct After {
    bool ok = false;
    std::array<uint32_t, 8> reg{};
    uint32_t eip = 0;
    uint32_t eflags = 0;
    std::array<uint64_t, 8> fpu{};
    uint8_t top = 0;
    uint8_t tags = 0;
    uint16_t status = 0;
    uint16_t control = 0;
    uint64_t executed = 0;
    std::vector<uint8_t> memory;
    bool operator==(const After &) const = default;
};

void testAgreement(uint32_t seed, bool exact) {
    Generator g(seed, exact);
    x86::Cpu plain(kMemory);
    plain.cacheOn = false;
    x86::Cpu made(kMemory);
    made.exactX87 = exact;
    int faulted = 0;
    for (int run = 0; run < 4000; ++run) {
        const bool faults = g.pick(2) == 0;
        std::vector<uint8_t> code;
        for (int n = 0; n < 30; ++n) {
            const std::vector<uint8_t> one = g.instruction(faults);
            code.insert(code.end(), one.begin(), one.end());
        }
        const std::vector<uint8_t> end = g.end();
        code.insert(code.end(), end.begin(), end.end());
        code.push_back(0xc3);
        std::vector<uint8_t> data(kDataSize);
        for (uint32_t at = 0; at < kControls; at += 4) {
            const float f = g.number();
            std::memcpy(&data[at], &f, 4);
        }
        for (uint32_t at = kControls; at < kDataSize; at += 2) {
            const uint16_t control = uint16_t(0x7f | g.pick(4) << 10 | (g.pick(2) ? 2u : 0u) << 8);
            std::memcpy(&data[at], &control, 2);
        }
        std::array<uint32_t, 8> reg{};
        for (uint32_t &r : reg)
            r = g.any();
        reg[x86::Cpu::EBX] = kData;
        reg[x86::Cpu::ESI] = kData + 0x20;
        reg[x86::Cpu::ECX] = g.pick(16);
        reg[x86::Cpu::ESP] = kStack;
        // Where an operand, or its second half, may be outside memory.
        reg[x86::Cpu::EDI] = g.pick(2) ? kMemory - g.pick(16) : 4096 - g.pick(16);
        std::array<double, 8> fpu{};
        for (double &f : fpu)
            f = g.pick(3) ? double(g.number()) : double(g.number()) * 1.1;
        // The x87 unit as the code is made for it, and another way after.
        const std::array<uint8_t, 2> tops{uint8_t(g.pick(8)), uint8_t(g.pick(8))};
        const uint8_t tags = uint8_t(g.any());
        std::array<uint16_t, 2> controls{};
        for (uint16_t &control : controls) {
            const uint32_t rounding = g.pick(4);
            control = uint16_t(0x7f | rounding << 10 | (g.pick(3) ? 0u : 2u) << 8);
        }
        const uint32_t flags = 0x202 | (g.any() & 0x8d5);

        // The native code is made on a block's second run.
        constexpr int kOther = 4; // from here on, the other way
        constexpr int kRuns = 6;
        After after[kRuns];
        for (int k = 0; k < kRuns; ++k) {
            x86::Cpu &cpu = k % kOther == 0 ? plain : made;
            cpu.setInstructionLimit(10000);
            cpu.reg = reg;
            cpu.setStack(kStack);
            cpu.eflags = flags;
            cpu.fpu = {};
            cpu.fpu.regs = fpu;
            cpu.fpu.top = tops[k / kOther];
            cpu.fpu.tags = tags;
            cpu.fpu.control = controls[k / kOther];
            auto &&memory = cpu.memory();
            std::copy(data.begin(), data.end(), memory.begin() + kData);
            std::fill(memory.begin() + kStack - 0x100, memory.begin() + kStack + 0x40, uint8_t(0));
            std::fill(memory.end() - 32, memory.end(), uint8_t(0x41));
            std::fill(memory.begin() + 4096, memory.begin() + 4096 + 32, uint8_t(0x42));
            if (k < 2)
                std::copy(code.begin(), code.end(), memory.begin() + kCode);
            const uint64_t before = cpu.executed();
            uint32_t result = 0;
            After &a = after[k];
            a.ok = !cpu.call(kCode, {}, result);
            a.reg = a.ok ? cpu.reg : cpu.faultReg;
            a.eip = a.ok ? 0 : cpu.faultEip;
            a.eflags = a.ok ? cpu.eflags : 0; // (at a fault, those a later instruction sets are left out)
            std::memcpy(a.fpu.data(), cpu.fpu.regs.data(), sizeof a.fpu);
            a.top = cpu.fpu.top;
            a.tags = cpu.fpu.tags;
            a.status = cpu.fpu.status;
            a.control = cpu.fpu.control;
            a.executed = cpu.executed() - before;
            a.memory.assign(memory.begin() + kData, memory.begin() + kData + kDataSize);
            a.memory.insert(a.memory.end(), memory.begin() + kStack - 0x100, memory.begin() + kStack + 0x40);
            a.memory.insert(a.memory.end(), memory.end() - 32, memory.end());
            a.memory.insert(a.memory.end(), memory.begin() + 4096, memory.begin() + 4096 + 32);
        }
        faulted += !after[0].ok;
        for (int k = 1; k < kRuns; ++k) {
            const After &a = after[k / kOther * kOther];
            if (after[k] == a)
                continue;
            const After &b = after[k];
            std::fprintf(stderr,
                         "x86 native code disagrees on run %d, time %d: ok %d %d, eip %x %x, flags %x %x, top %d %d, "
                         "tags %x %x, status %x %x, control %x %x, memory %d, count %d %d, registers",
                         run, k, a.ok, b.ok, a.eip, b.eip, a.eflags, b.eflags, a.top, b.top, a.tags, b.tags, a.status,
                         b.status, a.control, b.control, a.memory != b.memory, int(a.executed), int(b.executed));
            for (size_t r = 0; r < 8; ++r)
                if (a.reg[r] != b.reg[r])
                    std::fprintf(stderr, " %d: %x %x", int(r), a.reg[r], b.reg[r]);
            for (size_t r = 0; r < 8; ++r)
                if (a.fpu[r] != b.fpu[r])
                    std::fprintf(stderr, " x87 %d: %llx %llx", int(r), static_cast<unsigned long long>(a.fpu[r]),
                                 static_cast<unsigned long long>(b.fpu[r]));
            std::fprintf(stderr, "\n  code");
            for (uint8_t c : code)
                std::fprintf(stderr, " %02x", c);
            std::fprintf(stderr, "\n");
            ++test::failures();
            return;
        }
    }
    CHECK(faulted > 200 && faulted < 3800);
}

const test::Suite
    kSuite("common.unit.jit_random",
           {
               {"native code and interpreter agree, 1", [](const std::filesystem::path &) { testAgreement(1, false); }},
               {"native code and interpreter agree, 2", [](const std::filesystem::path &) { testAgreement(2, false); }},
               {"native code and interpreter agree, integers exact",
                [](const std::filesystem::path &) { testAgreement(3, true); }},
           });

} // namespace
