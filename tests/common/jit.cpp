// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The x86 emulator's decoded-instruction cache and its native code (JIT):
// the instructions with the cache and the JIT on and off, random
// instruction sequences compared between them, faults from native code,
// the ways out of a block by addresses known only as it runs, and the
// test DLL both ways.
//
//   reluva-tests common.unit.jit

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/win32.h"
#include "tests/common/data/x86_testdll.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
#include <random>
#include <string>
#include <vector>

#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#define RELUVA_HOST_SSE 1
#endif

using namespace reluva;

// Runs `code` (hand-encoded, ending in RET) as a function of no arguments.
static uint32_t runX86(x86::Cpu &cpu, std::vector<uint8_t> code, bool *ok = nullptr) {
    const uint32_t at = 0x2000;
    std::copy(code.begin(), code.end(), cpu.memory().begin() + at);
    uint32_t result = 0;
    const Error e = cpu.call(at, {}, result);
    if (ok)
        *ok = !e;
    else if (e)
        std::fprintf(stderr, "x86: %s\n", e.message.c_str());
    return result;
}

// Runs `code` with the registers and flags as they are, giving whether it
// failed.
static bool runX86Keeping(x86::Cpu &cpu, const std::vector<uint8_t> &code, uint32_t &result) {
    std::copy(code.begin(), code.end(), cpu.memory().begin() + 0x2000);
    return bool(cpu.call(0x2000, {}, result));
}

static void testX86Instructions(bool cached) {
    x86::Cpu cpu(16u << 20);
    cpu.cacheOn = cached;
    cpu.setStack(0x100000);
    // In memory: past the first page, up to the end.
    const uint32_t size = 16u << 20;
    CHECK(!cpu.valid(0, 1) && !cpu.valid(4095, 1) && !cpu.valid(4095, 2) && !cpu.valid(0xfffff000u, 0x2000));
    CHECK(cpu.valid(4096, 1) && cpu.valid(4096, size - 4096) && !cpu.valid(4096, size - 4095));
    CHECK(cpu.valid(size - 4, 4) && !cpu.valid(size - 3, 4) && cpu.valid(size, 0) && !cpu.valid(size, 1));
    CHECK(!cpu.valid(0xffffffffu, 2) && !cpu.valid(8192, 0xffffffffu));
    {
        // Moves, LEA, PUSH and POP (made native by the Jit where it can):
        // mov eax, 7; push eax; pop edx; lea eax, [edx + edx*2 + 1]; ret  (22)
        CHECK(runX86(cpu, {0xb8, 7, 0, 0, 0, 0x50, 0x5a, 0x8d, 0x44, 0x52, 0x01, 0xc3}) == 22);
        // mov eax, 0; mov ah, 5; mov dl, ah; mov ecx, 0x3000; mov [ecx], dl;
        // mov bl, [ecx]; movzx eax, bl; ret  (5)
        CHECK(runX86(cpu, {0xb8, 0, 0, 0,    0,    0xc6, 0xc4, 5,    0x88, 0xe2, 0xb9, 0,
                           0x30, 0, 0, 0x88, 0x11, 0x8a, 0x19, 0x0f, 0xb6, 0xc3, 0xc3}) == 5);
        // A fault names its instruction and leaves the registers as they were
        // when it came: mov ecx, 0x10; mov eax, [ecx]; ret
        bool ok = true;
        runX86(cpu, {0xb9, 0x10, 0, 0, 0, 0x8b, 0x01, 0xc3}, &ok);
        CHECK(!ok && cpu.faultEip == 0x2005 && cpu.faultReg[1] == 0x10);
        // mov esp, 0x800; push eax; ret: ESP down before the store faults.
        runX86(cpu, {0xbc, 0, 8, 0, 0, 0x50, 0xc3}, &ok);
        CHECK(!ok && cpu.faultEip == 0x2005 && cpu.faultReg[4] == 0x7fc);
        // mov ecx, 0x10; add eax, [ecx]; ret: through a handler.
        runX86(cpu, {0xb9, 0x10, 0, 0, 0, 0x03, 0x01, 0xc3}, &ok);
        CHECK(!ok && cpu.faultEip == 0x2005);
        // And on after them.
        CHECK(runX86(cpu, {0xb8, 7, 0, 0, 0, 0x50, 0x5a, 0x8d, 0x44, 0x52, 0x01, 0xc3}) == 22);
        // Shifts and their flags: mov eax, 0x80000001; shl eax, 1; pushfd;
        // pop edx; shr eax, 1; pushfd; pop ecx; sar eax, 1; lea eax,
        // [eax + edx]; add eax, ecx; ret (flags as the handlers have them).
        {
            const std::vector<uint8_t> shifts = {0xb8, 1,    0,    0,    0x80, 0xd1, 0xe0, 0x9c, 0x5a, 0xd1, 0xe8,
                                                 0x9c, 0x59, 0xd1, 0xf8, 0x8d, 0x04, 0x10, 0x01, 0xc8, 0xc3};
            const std::vector<uint8_t> byImm = {0xb8, 1,    0,    0,    0x80, 0xc1, 0xe0, 1,    0x9c, 0x5a, 0xc1, 0xe8,
                                                1,    0x9c, 0x59, 0xc1, 0xf8, 1,    0x8d, 0x04, 0x10, 0x01, 0xc8, 0xc3};
            CHECK(runX86(cpu, shifts) == runX86(cpu, byImm));
        }
        // FCOM, FNSTSW AX and TEST AH: fld1; fldz; fcomp st(1); fnstsw ax;
        // test ah, 0x41; setnz al; fstp st(0); and eax, C3 C2 C1 C0 and AL's
        // bit; ret (C0: less).
        CHECK(runX86(cpu, {0xd9, 0xe8, 0xd9, 0xee, 0xd8, 0xd9, 0xdf, 0xe0, 0xf6, 0xc4, 0x41,
                           0x0f, 0x95, 0xc0, 0xdd, 0xd8, 0x25, 0x01, 0x47, 0,    0,    0xc3}) == 0x101);
    }
    // mov eax, 5; add eax, 0xfffffffb; setz al; movzx eax, al; ret
    CHECK(runX86(cpu, {0xb8, 5, 0, 0, 0, 0x83, 0xc0, 0xfb, 0x0f, 0x94, 0xc0, 0x0f, 0xb6, 0xc0, 0xc3}) == 1);
    // mov ecx, 10; xor eax, eax; loop: add eax, ecx; dec ecx; jnz loop; ret  (55)
    CHECK(runX86(cpu, {0xb9, 10, 0, 0, 0, 0x31, 0xc0, 0x01, 0xc8, 0x49, 0x75, 0xfb, 0xc3}) == 55);
    // mov eax, -7; cdq; mov ecx, 2; idiv ecx; imul eax, edx, 100; ret  (edx = -1, eax = -100)
    CHECK(runX86(cpu, {0xb8, 0xf9, 0xff, 0xff, 0xff, 0x99, 0xb9, 2, 0, 0, 0, 0xf7, 0xf9, 0x6b, 0xc2, 100, 0xc3}) ==
          uint32_t(-100));
    // mov eax, 0x80000000; sar eax, 31; shr eax, 28; ret  (0xf)
    CHECK(runX86(cpu, {0xb8, 0, 0, 0, 0x80, 0xc1, 0xf8, 31, 0xc1, 0xe8, 28, 0xc3}) == 0xf);
    // mov eax, 0x12345678; bswap eax; ret
    CHECK(runX86(cpu, {0xb8, 0x78, 0x56, 0x34, 0x12, 0x0f, 0xc8, 0xc3}) == 0x78563412);
    // rep stosb then repe cmpsb: mov edi, 0x3000; mov ecx, 8; mov al, 0x41; rep stosb;
    // mov esi, 0x3000; mov edi, 0x3004; mov ecx, 4; repe cmpsb; mov eax, ecx; ret  (0: all equal)
    CHECK(runX86(cpu, {0xbf, 0, 0x30, 0, 0,    0xb9, 8, 0,    0, 0, 0xb0, 0x41, 0xf3, 0xaa, 0xbe, 0,    0x30,
                       0,    0, 0xbf, 4, 0x30, 0,    0, 0xb9, 4, 0, 0,    0,    0xf3, 0xa6, 0x89, 0xc8, 0xc3}) == 0);
    CHECK(cpu.read32(0x3000) == 0x41414141);
    // x87: fld1; fld1; faddp; fsqrt; fstp dword [0x3000]; mov eax, [0x3000]; ret  (sqrt 2 as a float)
    runX86(cpu, {0xd9, 0xe8, 0xd9, 0xe8, 0xde, 0xc1, 0xd9, 0xfa, 0xd9, 0x1d, 0, 0x30, 0, 0, 0xa1, 0, 0x30, 0, 0, 0xc3});
    float f;
    const uint32_t bitsOfF = cpu.read32(0x3000);
    std::memcpy(&f, &bitsOfF, 4);
    CHECK(f == std::sqrt(2.0f));
    // fs: mov eax, fs:[4]; ret
    cpu.fsBase = 0x4000;
    cpu.write32(0x4004, 0xabcd);
    CHECK(runX86(cpu, {0x64, 0xa1, 4, 0, 0, 0, 0xc3}) == 0xabcd);
    // Faults: a null read, and division by zero, fail the call.
    bool ok = true;
    runX86(cpu, {0xa1, 0, 0, 0, 0, 0xc3}, &ok);
    CHECK(!ok);
    runX86(cpu, {0x31, 0xc9, 0xf7, 0xf1, 0xc3}, &ok);
    CHECK(!ok);
    // A native function, stdcall with one argument: push 20; call [native]; ret
    const uint32_t native = cpu.addNative("double", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(0) * 2;
        return 4u;
    });
    cpu.write32(0x3100, native);
    CHECK(runX86(cpu, {0x6a, 20, 0xff, 0x15, 0, 0x31, 0, 0, 0xc3}) == 40);
    // Code that changes is run as it now is: mov eax, imm; ret, run, then
    // its immediate rewritten.
    CHECK(runX86(cpu, {0xb8, 1, 0, 0, 0, 0xc3}) == 1);
    cpu.write32(0x2001, 2);
    CHECK(runX86(cpu, {0xb8, 2, 0, 0, 0, 0xc3}) == 2);
    // ...and by the program itself, after it's been run: mov byte [0x2011], n;
    // jmp 0x2010 (mov eax, 5; ret), with n 7 and then 9.
    for (uint8_t n : {7, 9}) {
        std::vector<uint8_t> code = {0xc6, 0x05, 0x11, 0x20, 0, 0, n, 0xe9, 4, 0, 0, 0};
        code.resize(16, 0x90);
        code.insert(code.end(), {0xb8, 5, 0, 0, 0, 0xc3});
        CHECK(runX86(cpu, code) == n);
    }
}

// The decoded-instruction cache against running from the bytes: random
// runs of the instructions it has handlers for (and some it hasn't), with
// operands in registers and memory, give the same registers, flags, x87
// state and memory both ways.
static void testX86CacheAgreement() {
    std::mt19937 random(1234);
    auto pick = [&](uint32_t n) { return uint32_t(random() % n); };
    const uint32_t kData = 0x10000;
    const uint32_t kFs = 0x100;
    // Registers written as 16 or 32 bits: not ESP or EBP (the stack and the data's base).
    auto reg32 = [&] {
        static const uint8_t kRegs[6] = {0, 1, 2, 3, 6, 7};
        return kRegs[pick(6)];
    };
    auto instruction = [&](std::vector<uint8_t> &out) {
        std::vector<uint8_t> b;
        const bool o16 = pick(6) == 0;
        // A ModRM operand: a register, [ebp+d8], [ebp+d32], [d32] (through a
        // SIB), sometimes with FS.
        auto modrm = [&](int reg, bool wordReg, bool memoryOnly = false) {
            const int kind = memoryOnly ? 1 + int(pick(3)) : int(pick(4));
            if (kind == 0) {
                b.push_back(uint8_t(0xc0 | reg << 3 | (wordReg ? reg32() : pick(8))));
            } else if (kind == 1) {
                b.push_back(uint8_t(0x45 | reg << 3));
                b.push_back(uint8_t(pick(0x78)));
            } else if (kind == 2) {
                b.push_back(uint8_t(0x85 | reg << 3));
                const uint32_t d = pick(0x78);
                b.insert(b.end(), {uint8_t(d), 0, 0, 0});
            } else {
                b.push_back(uint8_t(0x04 | reg << 3));
                b.push_back(0x25);
                const uint32_t d = kData + pick(0x78);
                b.insert(b.end(), {uint8_t(d), uint8_t(d >> 8), uint8_t(d >> 16), 0});
            }
            if (kind != 0 && pick(4) == 0)
                b.insert(b.begin(), 0x64);
        };
        auto imm = [&](int bytes) {
            for (int i = 0; i < bytes; ++i)
                b.push_back(uint8_t(random()));
        };
        const int wordSize = o16 ? 2 : 4;
        switch (pick(24)) {
        case 0:
        case 1:
        case 2: { // ALU r/m, r and r, r/m
            const uint8_t op = uint8_t(pick(8) << 3 | pick(4));
            b.push_back(op);
            modrm((op & 2) ? ((op & 1) ? reg32() : int(pick(8))) : int(pick(8)), op & 1);
            break;
        }
        case 3: // ALU AL/EAX, imm
            b.push_back(uint8_t(pick(8) << 3 | 4 | pick(2)));
            imm((b.back() & 1) ? wordSize : 1);
            break;
        case 4: { // ALU r/m, imm
            const uint8_t op = std::array<uint8_t, 3>{0x80, 0x81, 0x83}[pick(3)];
            b.push_back(op);
            modrm(int(pick(8)), op != 0x80);
            imm(op == 0x81 ? wordSize : 1);
            break;
        }
        case 5:
            b.push_back(uint8_t(0x40 | pick(2) << 3 | reg32()));
            break; // INC, DEC
        case 6:    // TEST
            b.push_back(uint8_t(0x84 | pick(2)));
            modrm(int(pick(8)), b.back() & 1);
            break;
        case 7:
        case 8: { // MOV
            const uint8_t op = uint8_t(0x88 | pick(4));
            b.push_back(op);
            modrm((op & 2) && (op & 1) ? reg32() : int(pick(8)), op & 1);
            break;
        }
        case 9: // MOV r, imm
            b.push_back(pick(2) ? uint8_t(0xb0 | pick(8)) : uint8_t(0xb8 | reg32()));
            imm(b.back() >= 0xb8 ? wordSize : 1);
            break;
        case 10: { // MOV r/m, imm
            const uint8_t op = uint8_t(0xc6 | pick(2));
            b.push_back(op);
            modrm(0, op & 1);
            imm((op & 1) ? wordSize : 1);
            break;
        }
        case 11: // LEA
            b.push_back(0x8d);
            modrm(reg32(), true, true);
            break;
        case 12: { // shifts and rotates
            const uint8_t op = std::array<uint8_t, 6>{0xc0, 0xc1, 0xd0, 0xd1, 0xd2, 0xd3}[pick(6)];
            b.push_back(op);
            modrm(int(pick(8)), op & 1);
            if (op <= 0xc1)
                imm(1);
            break;
        }
        case 13: // SETcc, MOVZX/MOVSX, IMUL
            switch (pick(3)) {
            case 0:
                b.insert(b.end(), {0x0f, uint8_t(0x90 | pick(16))});
                modrm(int(pick(8)), false);
                break;
            case 1: {
                const uint8_t op = std::array<uint8_t, 4>{0xb6, 0xb7, 0xbe, 0xbf}[pick(4)];
                b.insert(b.end(), {0x0f, op});
                modrm(reg32(), op & 1);
                break;
            }
            default:
                b.insert(b.end(), {0x0f, 0xaf});
                modrm(reg32(), true);
                break;
            }
            break;
        case 14: { // IMUL r, r/m, imm
            const uint8_t op = pick(2) ? 0x69 : 0x6b;
            b.push_back(op);
            modrm(reg32(), true);
            imm(op == 0x69 ? wordSize : 1);
            break;
        }
        case 15: { // TEST, NOT, NEG, MUL, IMUL r/m (all but TEST run from their bytes)
            const uint8_t op = uint8_t(0xf6 | pick(2));
            const int r = int(pick(6));
            b.push_back(op);
            modrm(r, op & 1);
            if (r <= 1)
                imm((op & 1) ? wordSize : 1);
            break;
        }
        case 16: // INC, DEC r/m
            b.push_back(uint8_t(0xfe | pick(2)));
            modrm(int(pick(2)), b.back() & 1);
            break;
        case 17: { // MOV with an absolute address
            const uint32_t d = kData + pick(0x78);
            b.push_back(uint8_t(0xa0 | pick(4)));
            b.insert(b.end(), {uint8_t(d), uint8_t(d >> 8), uint8_t(d >> 16), 0});
            break;
        }
        case 18:
            b.push_back(pick(2) ? 0x90 : 0x99);
            break;
        case 19:
        case 20: { // x87 on memory
            // (FISTP, FLDCW and FNSTCW run from their bytes.)
            static const uint8_t kOps[][2] = {{0xd8, 8}, {0xdc, 8}, {0xd9, 0}, {0xd9, 2}, {0xd9, 3}, {0xdd, 0},
                                              {0xdd, 2}, {0xdd, 3}, {0xdb, 0}, {0xdb, 3}, {0xd9, 5}, {0xd9, 7}};
            const auto &o = kOps[pick(12)];
            b.push_back(o[0]);
            modrm(o[1] == 8 ? int(pick(8)) : o[1], false, true);
            break;
        }
        case 21: { // x87 on registers
            static const uint8_t kOps[][2] = {{0xd8, 0xc0}, {0xd8, 0xc8}, {0xd8, 0xe0}, {0xd8, 0xf0}, {0xd8, 0xd0},
                                              {0xdc, 0xc0}, {0xdc, 0xe8}, {0xde, 0xc0}, {0xde, 0xf8}, {0xd9, 0xc0},
                                              {0xd9, 0xc8}, {0xdd, 0xd0}, {0xdd, 0xd8}, {0xdc, 0xd0}};
            const auto &o = kOps[pick(14)];
            b.insert(b.end(), {o[0], uint8_t(o[1] | pick(8))});
            break;
        }
        case 22: { // x87 without operands
            // (FCOMPP and FSQRT run from their bytes.)
            static const uint8_t kOps[][2] = {{0xd9, 0xe0}, {0xd9, 0xe1}, {0xd9, 0xe8}, {0xd9, 0xee},
                                              {0xdf, 0xe0}, {0xde, 0xd9}, {0xd9, 0xfa}};
            const auto &o = kOps[pick(7)];
            b.insert(b.end(), {o[0], o[1]});
            break;
        }
        default:
            break; // a jump, below
        }
        if (b.empty())
            return false;
        // The operand-size prefix, on what it means something for.
        if (o16) {
            const size_t at = b[0] == 0x64 ? 1 : 0;
            const uint8_t op = b[at];
            if (!(op <= 0x4f || (op >= 0x80 && op <= 0x8b) || op == 0xa1 || op == 0xa3 || (op >= 0xb8 && op <= 0xbf) ||
                  op == 0xc1 || op == 0xc7 || op == 0xd1 || op == 0xd3 || op == 0xf7 || op == 0xff || op == 0x69 ||
                  op == 0x6b || (op == 0x0f && (b[at + 1] == 0xaf || b[at + 1] == 0xb6))))
                return true; // left out: its immediate was made for 16 bits
            b.insert(b.begin(), 0x66);
        }
        out.insert(out.end(), b.begin(), b.end());
        return true;
    };
    for (int run = 0; run < 3000; ++run) {
        std::vector<uint8_t> code;
        for (int n = 0; n < 40; ++n) {
            std::vector<uint8_t> one;
            if (!instruction(one)) {
                // A jump (Jcc or JMP, short or near) over the next instruction.
                std::vector<uint8_t> next;
                while (next.empty())
                    instruction(next);
                const uint8_t length = uint8_t(next.size());
                switch (pick(4)) {
                case 0:
                    one = {uint8_t(0x70 | pick(16)), length};
                    break;
                case 1:
                    one = {0x0f, uint8_t(0x80 | pick(16)), length, 0, 0, 0};
                    break;
                case 2:
                    one = {0xeb, length};
                    break;
                default:
                    one = {0xe9, length, 0, 0, 0};
                    break;
                }
                one.insert(one.end(), next.begin(), next.end());
            }
            code.insert(code.end(), one.begin(), one.end());
        }
        code.push_back(0xc3);
        std::vector<uint8_t> data(0x200);
        for (uint8_t &d : data)
            d = uint8_t(random());
        std::array<uint32_t, 8> regs;
        for (uint32_t &r : regs)
            r = uint32_t(random());
        const uint32_t flags = 0x202 | (uint32_t(random()) & 0x8d5);
        std::array<double, 8> fpu;
        for (double &f : fpu)
            f = double(int32_t(random())) / 1024.0;
        // The interpreter, the cache's loop and the JIT (the code made on
        // its second run, so run twice from the same state).
        constexpr int kWays = 3;
        std::array<uint32_t, 8> after[kWays];
        uint32_t flagsAfter[kWays];
        uint32_t result[kWays];
        std::array<double, 8> fpuAfter[kWays];
        std::vector<uint8_t> dataAfter[kWays];
        bool ok[kWays];
        static x86::Cpu cpus[kWays] = {x86::Cpu(1u << 20), x86::Cpu(1u << 20), x86::Cpu(1u << 20)};
        for (int k = 0; k < kWays; ++k) {
            x86::Cpu &cpu = cpus[k];
            cpu.cacheOn = k != 0;
            cpu.jitOn = k == 2;
            for (int again = 0; again < (k == 2 ? 2 : 1); ++again) {
                cpu.setInstructionLimit(10000);
                cpu.reg = regs;
                cpu.reg[x86::Cpu::EBP] = kData;
                cpu.setStack(0x80000);
                cpu.eflags = flags;
                cpu.fsBase = kFs;
                cpu.fpu.regs = fpu;
                cpu.fpu.top = 0;
                cpu.fpu.tags = 0;
                cpu.fpu.status = 0;
                cpu.fpu.control = 0x027f; // as a new Cpu has it: the first run may load another
                std::copy(data.begin(), data.end(), cpu.memory().begin() + kData);
                std::copy(data.begin(), data.end(), cpu.memory().begin() + kData + kFs);
                ok[k] = !runX86Keeping(cpu, code, result[k]);
            }
            after[k] = cpu.reg;
            flagsAfter[k] = cpu.eflags;
            fpuAfter[k] = cpu.fpu.regs;
            dataAfter[k].assign(cpu.memory().begin() + kData, cpu.memory().begin() + kData + 0x200 + kFs);
        }
        bool same = true;
        for (int k = 1; k < kWays; ++k)
            same = same && ok[0] == ok[k] && after[0] == after[k] && flagsAfter[0] == flagsAfter[k] &&
                   std::memcmp(fpuAfter[0].data(), fpuAfter[k].data(), sizeof fpuAfter[0]) == 0 &&
                   dataAfter[0] == dataAfter[k] && cpus[0].fpu.top == cpus[k].fpu.top &&
                   cpus[0].fpu.status == cpus[k].fpu.status;
        if (!same) {
            std::fprintf(stderr, "x86 cache disagrees on run %d:", run);
            for (uint8_t c : code)
                std::fprintf(stderr, " %02x", c);
            std::fprintf(stderr, "\n");
            for (int k = 0; k < kWays; ++k) {
                std::fprintf(stderr, "way %d ok %d flags %08x top %u status %04x regs", k, ok[k], flagsAfter[k],
                             cpus[k].fpu.top, cpus[k].fpu.status);
                for (uint32_t r : after[k])
                    std::fprintf(stderr, " %08x", r);
                std::fprintf(stderr, " data %s\n", dataAfter[k] == dataAfter[0] ? "same" : "differs");
            }
            ++test::failures();
            break;
        }
    }
}

// MMX, SSE, SSE2, SSE3 and 3DNow! the three ways: random runs of them, each
// one the interpreter takes on its own, with operands in registers and
// memory and MXCSR's modes and masks at random, give the same registers,
// MXCSR, x87 and MMX state, and memory, or the same fault. Some x87
// arithmetic among them is rounded as ever, and the host's MXCSR is as it
// was after.
static void testSimdAgreement() {
    std::mt19937 random(4321);
    auto pick = [&](uint32_t n) { return uint32_t(random() % n); };
    const uint32_t kData = 0x10000; // 16-aligned
    const uint32_t kSize = 0x400;
    const uint32_t kFs = 0x200;
    std::vector<uint8_t> opcodes;
    for (int op = 0; op < 256; ++op)
        if (x86::Cpu::simdOpcode(uint8_t(op)))
            opcodes.push_back(uint8_t(op));
    // Floats and doubles worth having: zeros, denormals, infinities, NaNs,
    // ones, and what random bits make.
    static const uint32_t kSpecial[] = {0,          0x80000000, 0x00000001, 0x807fffff, 0x7f800000, 0xff800000,
                                        0x7fc00000, 0xffc00001, 0x7f800001, 0x3f800000, 0xbf800000, 0x4b000000};
    auto lane = [&] { return pick(4) ? uint32_t(random()) : kSpecial[pick(12)]; };
    auto candidate = [&](std::vector<uint8_t> &b) {
        b.clear();
        // Now and then the x87 unit's arithmetic, which the made code does
        // with the host's SSE2 under the host's own MXCSR, between SIMD
        // done in the guest's modes: FLD, FADD or FMUL, FSTP of floats, at
        // [ebp + 0x380] on, which no SIMD instruction here writes. Ordinary
        // floats there: with two NaNs, FADD's handler and the interpreter
        // keep different ones (the compiler's choice of operand order).
        if (pick(8) == 0) {
            for (const uint8_t op : {uint8_t(0xd9), uint8_t(0xd8), uint8_t(0xd9)}) {
                const uint8_t m = op == 0xd8 ? (pick(2) ? 0x85 : 0x8d) : b.empty() ? 0x85 : 0x9d;
                b.insert(b.end(), {op, m, uint8_t(0x80 + 4 * pick(32)), 3, 0, 0});
            }
            return;
        }
        static const uint8_t kPrefixes[] = {0, 0, 0x66, 0xf3, 0xf2};
        const uint8_t prefix = kPrefixes[pick(5)];
        if (pick(8) == 0)
            b.push_back(0x64);
        if (prefix)
            b.push_back(prefix);
        const uint8_t op = opcodes[pick(uint32_t(opcodes.size()))];
        b.insert(b.end(), {0x0f, op});
        if (op != 0x77 && op != 0x0e) {
            switch (pick(4)) {
            case 0:
            case 1: // a register
                b.push_back(uint8_t(0xc0 | pick(64)));
                break;
            case 2: { // [ebp+d8], mostly 16-aligned
                b.push_back(uint8_t(0x45 | pick(8) << 3));
                b.push_back(uint8_t(pick(8) ? 16 * pick(8) : pick(0x78)));
                break;
            }
            default: { // [d32], through a SIB
                b.push_back(uint8_t(0x04 | pick(8) << 3));
                b.push_back(0x25);
                const uint32_t d = kData + 0x100 + (pick(8) ? 16 * pick(8) : pick(0x78));
                b.insert(b.end(), {uint8_t(d), uint8_t(d >> 8), uint8_t(d >> 16), 0});
                break;
            }
            }
        }
        if ((op >= 0x70 && op <= 0x73) || (op >= 0xc2 && op <= 0xc6 && op != 0xc3) || op == 0x0f)
            b.push_back(uint8_t(random()));
    };
    struct State {
        std::array<uint32_t, 8> reg;
        uint32_t eflags;
        std::array<double, 8> fpu;
        std::array<std::array<uint32_t, 4>, 8> xmm;
        uint32_t mxcsr;
        std::vector<uint8_t> data;
    };
    auto put = [&](x86::Cpu &cpu, const State &s) {
        cpu.setInstructionLimit(10000);
        cpu.reg = s.reg;
        cpu.setStack(0x80000);
        cpu.eflags = s.eflags;
        cpu.fsBase = kFs;
        cpu.fpu.regs = s.fpu;
        cpu.fpu.top = 0;
        cpu.fpu.tags = 0;
        cpu.fpu.status = 0;
        cpu.fpu.control = 0x027f;
        cpu.fpu.mmValid = 0;
        cpu.sse.xmm = s.xmm;
        cpu.sse.mxcsr = s.mxcsr;
        std::copy(s.data.begin(), s.data.end(), cpu.memory().begin() + kData);
    };
    static const char *const kProfiles[] = {"pentium-iii", "pentium-4-prescott", "athlon-xp", "k6-2"};
    static x86::Cpu cpus[3] = {x86::Cpu(1u << 20), x86::Cpu(1u << 20), x86::Cpu(1u << 20)};
    x86::Cpu alone(1u << 20);
#if defined(RELUVA_HOST_SSE)
    const uint32_t hostMxcsr = _mm_getcsr();
#endif
    int runs = 0;
    for (const char *name : kProfiles) {
        const x86::CpuProfile *profile = x86::findCpuProfile(name);
        CHECK(profile != nullptr);
        if (!profile)
            continue;
        const bool daz = std::string(name).find("pentium-4") == 0;
        for (int run = 0; run < 500; ++run, ++runs) {
            State s;
            for (uint32_t &r : s.reg)
                r = uint32_t(random());
            s.reg[x86::Cpu::EBP] = kData;
            s.reg[x86::Cpu::EDI] = kData + 0x80; // MASKMOVQ's
            s.eflags = 0x202 | (uint32_t(random()) & 0x8d5);
            for (double &f : s.fpu)
                f = double(int32_t(random())) / 1024.0;
            for (auto &x : s.xmm)
                for (uint32_t &l : x)
                    l = lane();
            // Mostly all masked and rounding to nearest, as programs have it.
            s.mxcsr = 0x1f80;
            if (pick(3) == 0)
                s.mxcsr = (uint32_t(random()) & (daz ? 0xffc0u : 0xff80u)) | 0x1f80u;
            if (pick(6) == 0)
                s.mxcsr &= ~(uint32_t(1) << (7 + pick(6)));
            s.data.resize(kSize + kFs);
            for (size_t i = 0; i < kSize; ++i)
                s.data[i] = pick(4) ? uint8_t(random()) : uint8_t(kSpecial[pick(12)] >> (8 * (i & 3)));
            for (uint32_t at = 0x380; at < kSize; at += 4) {
                const float f = float(int32_t(random())) / 65536.0f;
                std::memcpy(&s.data[at], &f, 4);
            }
            std::copy(s.data.begin(), s.data.begin() + kFs, s.data.begin() + kSize);
            // Instructions that run on their own, from this state, and leave
            // the stack, EBP and EDI as they are.
            std::vector<uint8_t> code;
            std::vector<uint8_t> one;
            alone.cpuProfile = profile;
            alone.osSavesSse = true;
            alone.cacheOn = false;
            for (int n = 0, tries = 0; n < 24 && tries < 2000; ++tries) {
                candidate(one);
                one.push_back(0xc3);
                put(alone, s);
                uint32_t result = 0;
                const uint32_t esp = alone.reg[x86::Cpu::ESP];
                if (runX86Keeping(alone, one, result) || alone.reg[x86::Cpu::ESP] != esp ||
                    alone.reg[x86::Cpu::EBP] != kData || alone.reg[x86::Cpu::EDI] != kData + 0x80)
                    continue;
                code.insert(code.end(), one.begin(), one.end() - 1);
                ++n;
            }
            code.push_back(0xc3);
            bool ok[3];
            for (int k = 0; k < 3; ++k) {
                x86::Cpu &cpu = cpus[k];
                cpu.cpuProfile = profile;
                cpu.osSavesSse = true;
                cpu.cacheOn = k != 0;
                cpu.jitOn = k == 2;
                for (int again = 0; again < (k == 2 ? 2 : 1); ++again) {
                    put(cpu, s);
                    uint32_t result = 0;
                    ok[k] = !runX86Keeping(cpu, code, result);
                }
            }
            bool same = true;
            for (int k = 1; k < 3; ++k) {
                x86::Cpu &a = cpus[0];
                x86::Cpu &b = cpus[k];
                same = same && ok[0] == ok[k] && a.reg == b.reg && a.eflags == b.eflags && a.eip == b.eip &&
                       std::memcmp(a.fpu.regs.data(), b.fpu.regs.data(), sizeof a.fpu.regs) == 0 &&
                       a.fpu.top == b.fpu.top && a.fpu.tags == b.fpu.tags && a.fpu.status == b.fpu.status &&
                       a.sse.xmm == b.sse.xmm && a.sse.mxcsr == b.sse.mxcsr &&
                       std::equal(a.memory().begin() + kData, a.memory().begin() + kData + kSize + kFs,
                                  b.memory().begin() + kData);
                for (int i = 0; i < 8; ++i)
                    same = same && a.mmRead(i) == b.mmRead(i);
            }
            if (!same) {
                std::fprintf(stderr, "SIMD disagrees on %s's run %d (ran %d %d %d):", name, run, ok[0], ok[1], ok[2]);
                for (uint8_t c : code)
                    std::fprintf(stderr, " %02x", c);
                std::fprintf(stderr, "\n");
                ++test::failures();
                return;
            }
        }
    }
    CHECK(runs == 2000);
#if defined(RELUVA_HOST_SSE)
    CHECK((_mm_getcsr() & ~0x3fu) == (hostMxcsr & ~0x3fu));
#endif
}

// Made code with SSE in it asks, each time it runs, whether the processor
// runs SSE: a host changes the profile, or whether the system keeps the
// registers, between runs. And its arithmetic is in the guest's rounding,
// the x87 unit's after it in its own.
static void testSimdMadeCode() {
    x86::Cpu cpu(1u << 20);
    cpu.setStack(0x80000);
    cpu.cpuProfile = x86::findCpuProfile("pentium-iii");
    cpu.osSavesSse = true;
    const uint32_t kData = 0x10000;
    cpu.reg[x86::Cpu::EBP] = kData;
    // addss xmm0, xmm1; fld dword [ebp]; fadd dword [ebp+4]; fstp dword [ebp+8]; ret
    const std::vector<uint8_t> code = {0xf3, 0x0f, 0x58, 0xc1, 0xd9, 0x45, 0x00,
                                       0xd8, 0x45, 0x04, 0xd9, 0x5d, 0x08, 0xc3};
    auto put = [&](float f, size_t at) { std::memcpy(cpu.memory().data() + kData + at, &f, 4); };
    auto bitsOf = [](float f) {
        uint32_t b;
        std::memcpy(&b, &f, 4);
        return b;
    };
    uint32_t result = 0;
    for (int run = 0; run < 3; ++run) { // made on the second
        cpu.sse.xmm[0] = {bitsOf(1.0f), 0, 0, 0};
        cpu.sse.xmm[1] = {bitsOf(1e-8f), 0, 0, 0};
        cpu.sse.mxcsr = 0x1f80 | 0x4000; // rounding up
        put(1.0f, 0);
        put(1e-8f, 4);
        CHECK(!runX86Keeping(cpu, code, result));
        float x87;
        std::memcpy(&x87, cpu.memory().data() + kData + 8, 4);
        CHECK(cpu.sse.xmm[0][0] == bitsOf(1.0f) + 1);     // the next float up
        CHECK(x87 == 1.0f);                               // to nearest, as the x87 unit's control word has it
        CHECK(cpu.sse.mxcsr == (0x1f80 | 0x4000 | 0x20)); // PE
    }
    cpu.osSavesSse = false;
    CHECK(runX86Keeping(cpu, code, result)); // undefined, as from its bytes
    cpu.osSavesSse = true;
    cpu.cpuProfile = x86::findCpuProfile("pentium-ii");
    CHECK(runX86Keeping(cpu, code, result));
}

static void testTransferTrace(bool cached) {
    x86::Cpu cpu(16u << 20);
    cpu.cacheOn = cached;
    cpu.setStack(0x100000);
    const uint32_t native = cpu.addNative("test!trace", [](x86::Cpu &thread) {
        thread.reg[x86::Cpu::EAX] = 7;
        return 0u;
    });
    std::vector<std::array<uint32_t, 2>> edges;
    cpu.transferTrace = [&](const x86::Cpu &thread, uint32_t from) {
        if (from != 0x2006)
            edges.push_back({from, thread.eip});
    };
    // A direct call and an indirect call share the same trace in either execution mode.
    CHECK(runX86(cpu, {0xe8, 1, 0, 0, 0, 0xc3, 0xb8, uint8_t(native), uint8_t(native >> 8), uint8_t(native >> 16),
                       uint8_t(native >> 24), 0xff, 0xd0, 0xc3}) == 7);
    const std::vector<std::array<uint32_t, 2>> expected{
        {0, 0x2000}, {0x2000, 0x2006}, {0x200b, native}, {native, 0x200d}, {0x200d, 0x2005}, {0x2005, cpu.nativeBase()},
    };
    CHECK(edges == expected);
}

static void testX86Dll(bool cached) {
    x86::Cpu cpu(64u << 20);
    cpu.cacheOn = cached;
    x86::Win32Process process(cpu);
    const x86::Win32Process::Module *m = nullptr;
    const std::vector<uint8_t> file(std::begin(kX86TestDll), std::end(kX86TestDll));
    CHECK(!process.load("testdll.dll", file, m));
    if (!m)
        return;
    CHECK(process.missingImports().empty());
    CHECK(!process.attach(*m));
    uint32_t r = 0;
    CHECK(!cpu.call(m->exportAddress("testdll_attached"), {}, r) && r == 0x0a280105);
    unsigned heapSum = 0;
    for (unsigned i = 0; i < 100; ++i)
        heapSum += uint8_t(i * 7);
    CHECK(!cpu.call(m->exportAddress("testdll_heap"), {100}, r) && r == heapSum);
    const uint32_t run = m->exportAddress("testdll_run");
    CHECK(run != 0);
    const int inputs = int(sizeof kX86TestInputs / sizeof kX86TestInputs[0]);
    for (int t = 0; t < int(sizeof kX86TestExpected / sizeof kX86TestExpected[0]); ++t)
        for (int i = 0; i < inputs; ++i) {
            const Error e = cpu.call(run, {uint32_t(t), kX86TestInputs[i][0], kX86TestInputs[i][1]}, r);
            if (e || r != kX86TestExpected[t][i]) {
                std::fprintf(stderr, "x86 test %d, input %d: %s (0x%08x, expected 0x%08x)\n", t, i,
                             e ? e.message.c_str() : "wrong result", r, kX86TestExpected[t][i]);
                ++test::failures();
            }
        }
    // Loaded again it goes elsewhere, relocated: its table of function
    // pointers (test 13) must still work.
    const x86::Win32Process::Module *again = nullptr;
    CHECK(!process.load("testdll2.dll", file, again));
    if (again) {
        CHECK(again->base != m->base);
        for (int i = 0; i < inputs; ++i)
            CHECK(!cpu.call(again->exportAddress("testdll_run"), {13, kX86TestInputs[i][0], kX86TestInputs[i][1]}, r) &&
                  r == kX86TestExpected[13][i]);
    }
}

// The program's threads, run in turns: one counts and sleeps 50 ms at a
// time, getting its turn when the main thread sleeps and it's due; one
// returns, which ends it.

// The code epoch taken back to 1 (codeEpochRenewal, here made to happen
// every 40 runs, where the cache runs): a function run, and called from
// another, rewritten by the host (which the cache sees only by the epoch),
// then left while a third runs k times, then reached both ways again. One k brings the epoch round to the stamp
// it was checked at; renewed, no stamp from before is current, and the new
// code runs.
static void testCodeEpochRenewal(bool jit) {
    auto at = [](x86::Cpu &cpu, uint32_t address, uint32_t v) {
        const uint8_t code[] = {0xb8, uint8_t(v), uint8_t(v >> 8), 0, 0, 0xc3}; // mov eax, v; ret
        std::copy(std::begin(code), std::end(code), cpu.memory().begin() + address);
        uint32_t result = 0;
        return cpu.call(address, {}, result) ? 0xffffffffu : result;
    };
    bool right = true;
    uint32_t most = 0;
    for (int k = 0; k < 90; ++k) {
        x86::Cpu cpu(16u << 20);
        cpu.jitOn = jit;
        cpu.setStack(0x100000);
        cpu.codeEpochRenewal = 40;
        at(cpu, 0x2000, 1);
        // call 0x2000; ret: the way to it from code made, by the Jit's links.
        const uint8_t caller[] = {0xe8, 0xfb, 0xdf, 0xff, 0xff, 0xc3};
        std::copy(std::begin(caller), std::end(caller), cpu.memory().begin() + 0x4000);
        uint32_t result = 0;
        for (int i = 0; i < 2; ++i) // their code made, on the second run
            cpu.call(0x4000, {}, result);
        const uint8_t now[] = {0xb8, 2, 0, 0, 0, 0xc3};
        std::copy(std::begin(now), std::end(now), cpu.memory().begin() + 0x2000);
        for (int i = 0; i < k; ++i)
            at(cpu, 0x3000, 7);
        right = right && !cpu.call(0x4000, {}, result) && result == 2;
        right = right && !cpu.call(0x2000, {}, result) && result == 2;
        most = std::max(most, cpu.codeEpoch());
    }
    CHECK(right);
    CHECK(most <= 41); // renewed each time it got there
}

// Code by bytes and labels, the relative jumps and calls (rel32) filled in
// at the end.
struct Assembler {
    uint32_t base;
    std::vector<uint8_t> code;
    std::map<std::string, uint32_t> labels;
    std::vector<std::pair<size_t, std::string>> fixups; // rel32 fields
    std::vector<std::pair<size_t, std::string>> absolutes;

    Assembler &operator()(std::initializer_list<uint8_t> b) {
        code.insert(code.end(), b);
        return *this;
    }
    Assembler &label(const std::string &name) {
        labels[name] = base + uint32_t(code.size());
        return *this;
    }
    Assembler &rel(std::initializer_list<uint8_t> op, const std::string &to) { // op, then rel32 to the label
        code.insert(code.end(), op);
        fixups.emplace_back(code.size(), to);
        code.insert(code.end(), 4, 0);
        return *this;
    }
    Assembler &abs(std::initializer_list<uint8_t> op, const std::string &of) { // op, then the label's address
        code.insert(code.end(), op);
        absolutes.emplace_back(code.size(), of);
        code.insert(code.end(), 4, 0);
        return *this;
    }
    std::vector<uint8_t> done() {
        for (const auto &[at, to] : fixups) {
            const uint32_t v = labels.at(to) - (base + uint32_t(at) + 4);
            std::memcpy(&code[at], &v, 4);
        }
        for (const auto &[at, of] : absolutes)
            std::memcpy(&code[at], &labels.at(of), 4);
        return code;
    }
};

// The ways out of a block made by an address worked out as it runs: calls
// through memory and registers to targets that change, RET's guessed
// return address right and wrong (a function moving its return address
// on, PUSH and RET as a jump, recursion deeper than the guesses kept, a
// longjmp-like return past two calls, a native called directly and by a
// stub, one calling back in), and a return to code its callee rewrote, and
// LEAVE in a recursive function's frame. All
// in a loop, so their code is made and their links filled; the JIT and the
// loop must agree on the result and the count.
static void testIndirectExits() {
    const uint32_t kData = 0x10000;
    Assembler a{0x2000};
    a({0x31, 0xf6});                          // xor esi, esi
    a({0xb9, 60, 0, 0, 0});                   // mov ecx, 60
    a.label("loop")({0x51});                  // push ecx
    a({0x89, 0xc8, 0x31, 0xd2});              // mov eax, ecx; xor edx, edx
    a({0xbb, 3, 0, 0, 0, 0xf7, 0xf3});        // mov ebx, 3; div ebx: edx = ecx % 3
    a({0x8b, 0x0c, 0x24});                    // mov ecx, [esp]
    a({0xff, 0x14, 0x95, 0, 0, 1, 0});        // call [kData + edx * 4]: one of three
    a({0x01, 0xc6});                          // add esi, eax
    a.abs({0xb8}, "skipper")({0xff, 0xd0});   // mov eax, skipper; call eax
    a({0x46, 0x46});                          // inc esi; inc esi: skipped
    a({0x81, 0xc6, 0, 1, 0, 0});              // add esi, 0x100
    a.abs({0x68}, "pushed")({0xc3});          // push pushed; ret
    a.label("pushed")({0xb8, 40, 0, 0, 0});   // mov eax, 40
    a.rel({0xe8}, "sum")({0x01, 0xc6});       // call sum; add esi, eax
    a.rel({0xe8}, "patcher");                 // call patcher
    a({0xb8, 0, 0, 0, 0, 0x01, 0xc6});        // mov eax, (ecx, written); add esi, eax
    a.rel({0xe8}, "setjmp")({0x83, 0xc6, 7}); // call setjmp; add esi, 7
    a({0xff, 0x15, 0x20, 0, 1, 0});           // call [kData + 0x20]: the native
    a({0x01, 0xc6});                          // add esi, eax
    a.rel({0xe8}, "stub")({0x01, 0xc6});      // call stub; add esi, eax
    a({0x59, 0x49});                          // pop ecx; dec ecx
    a.rel({0x0f, 0x85}, "loop");              // jnz loop
    a({0x89, 0xf0, 0xc3});                    // mov eax, esi; ret
    a.label("f0")({0x8d, 0x41, 0x01, 0xc3});  // lea eax, [ecx + 1]; ret
    a.label("f1")({0x89, 0xc8, 0xd1, 0xe0, 0xc3});
    a.label("f2")({0xb8, 5, 0, 0, 0, 0xc3});
    a.label("skipper")({0x83, 0x04, 0x24, 0x02, 0xc3}); // add dword [esp], 2; ret
    // sum(eax) = eax + sum(eax - 1), sum(0) = 0, in a frame: push ebp;
    // mov ebp, esp; ...; leave; ret
    a.label("sum")({0x55, 0x89, 0xe5, 0x85, 0xc0}).rel({0x0f, 0x84}, "sumDone");
    a({0x50, 0x48}).rel({0xe8}, "sum")({0x5a, 0x01, 0xd0}); // push eax; dec eax; call sum; pop edx; add eax, edx
    a.label("sumDone")({0xc9, 0xc3});
    a.label("patcher")({0x8b, 0x14, 0x24, 0x89, 0x4a, 0x01, 0xc3});       // mov edx, [esp]; mov [edx + 1], ecx; ret
    a.label("setjmp")({0x89, 0x25, 0x10, 0, 1, 0}).rel({0xe8}, "deeper"); // mov [kData + 0x10], esp; call deeper
    a.label("deeper").rel({0xe8}, "deepest");
    a.label("deepest")({0x8b, 0x25, 0x10, 0, 1, 0, 0xc3}); // mov esp, [kData + 0x10]; ret
    a.label("stub")({0xff, 0x25, 0x20, 0, 1, 0});          // jmp [kData + 0x20]
    const std::vector<uint8_t> code = a.done();

    uint32_t results[2] = {};
    uint64_t counts[2] = {};
    for (int jit = 0; jit < 2; ++jit) {
        x86::Cpu cpu(16u << 20);
        cpu.jitOn = jit == 1;
        cpu.setStack(0x100000);
        std::copy(code.begin(), code.end(), cpu.memory().begin() + a.base);
        for (int i = 0; i < 3; ++i)
            cpu.write32(kData + 4 * uint32_t(i), a.labels.at("f" + std::to_string(i)));
        // A native that calls f2 back and gives what it gave, and one more.
        const uint32_t f2 = a.labels.at("f2");
        cpu.write32(kData + 0x20, cpu.addNative("back", [f2](x86::Cpu &c) {
            uint32_t r = 0;
            CHECK(!c.call(f2, {}, r));
            c.reg[0] = r + 1;
            return 0u;
        }));
        uint32_t result = 0;
        for (int run = 0; run < 3; ++run)
            CHECK(!cpu.call(a.base, {}, result));
        results[jit] = result;
        counts[jit] = cpu.executed();
    }
    // Per pass: f(ecx), 0x100, sum(40) = 820, ecx, 7, the native's 6 twice.
    uint32_t expected = 0;
    for (uint32_t c = 60; c >= 1; --c)
        expected += (c % 3 == 0 ? c + 1 : c % 3 == 1 ? 2 * c : 5) + 0x100 + 820 + c + 7 + 12;
    CHECK(results[0] == expected);
    CHECK(results[1] == expected);
    CHECK(counts[0] == counts[1]);
}

static const test::Suite kSuite(
    "common.unit.jit",
    {
        {"instructions, cached and native", [](const std::filesystem::path &) { testX86Instructions(true); }},
        {"instructions, interpreted", [](const std::filesystem::path &) { testX86Instructions(false); }},
        {"test dll, cached and native", [](const std::filesystem::path &) { testX86Dll(true); }},
        {"test dll, interpreted", [](const std::filesystem::path &) { testX86Dll(false); }},
        {"transfer trace",
         [](const std::filesystem::path &) {
             testTransferTrace(true);
             testTransferTrace(false);
         }},
        {"cache and interpreter agree", [](const std::filesystem::path &) { testX86CacheAgreement(); }},
        {"SIMD agrees", [](const std::filesystem::path &) { testSimdAgreement(); }},
        {"SIMD in made code", [](const std::filesystem::path &) { testSimdMadeCode(); }},
        {"indirect exits and returns", [](const std::filesystem::path &) { testIndirectExits(); }},
        {"code epoch renewed, cached and native", [](const std::filesystem::path &) { testCodeEpochRenewal(true); }},
        {"code epoch renewed, cached", [](const std::filesystem::path &) { testCodeEpochRenewal(false); }},
    });
