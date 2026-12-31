// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The 16-bit processor, hand-encoded: segments and their faults, far calls
// between code and native functions, the stack's instructions, and the x87
// unit behind it. What each instruction does to every register and flag was
// compared with a real processor (docs/common/x86/cpu16.md).

#include "emulation/x86/cpu16.h"
#include "tests/support/test.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using x86::Cpu16;
using x86::farPointer;

// A code segment and one of data and stack.
struct Machine {
    Cpu16 cpu{0x40000};
    uint16_t code = cpu.allocateSelectors();
    uint16_t data = cpu.allocateSelectors();

    Machine() {
        cpu.setDescriptor(code, {.base = 0x10000, .limit = 0xffff, .present = true, .code = true, .writable = false});
        cpu.setDescriptor(data, {.base = 0x20000, .limit = 0x7fff, .present = true, .code = false, .writable = true});
        CHECK(cpu.setSegment(Cpu16::SS, data) && cpu.setSegment(Cpu16::DS, data));
        cpu.set16(Cpu16::SP, 0x7000);
    }
    // Puts code at an offset, and gives its address.
    x86::FarPointer put(uint16_t offset, const std::vector<uint8_t> &bytes) {
        std::copy(bytes.begin(), bytes.end(), cpu.memory().begin() + 0x10000 + offset);
        return farPointer(code, offset);
    }
    // Runs code that ends in RETF; its DX:AX.
    uint32_t run(const std::vector<uint8_t> &bytes, const std::vector<uint16_t> &arguments = {}) {
        uint32_t result = 0;
        const Error e = cpu.call(put(0x100, bytes), arguments, result);
        CHECK(!e);
        if (e)
            std::fprintf(stderr, "  %s\n", e.message.c_str());
        return result;
    }
    // What it fails with.
    std::string failure(const std::vector<uint8_t> &bytes) {
        uint32_t result = 0;
        return cpu.call(put(0x100, bytes), {}, result).message;
    }
};

bool has(const std::string &text, const char *part) {
    return text.find(part) != std::string::npos;
}

void testCalls() {
    Machine m;
    // A Pascal function: push bp; mov bp, sp; mov ax, [bp+8]; sub ax, [bp+6]; cwd; pop bp; retf 4.
    const std::vector<uint8_t> difference = {0x55, 0x8b, 0xec, 0x8b, 0x46, 0x08, 0x2b,
                                             0x46, 0x06, 0x99, 0x5d, 0xca, 0x04, 0x00};
    CHECK(m.run(difference, {10, 3}) == 7 && m.run(difference, {3, 10}) == 0xfffffff9);
    CHECK(m.cpu.get16(Cpu16::SP) == 0x7000 && m.cpu.segment(Cpu16::SS) == m.data);

    // Code calls a native function, which calls code: twice each number's difference.
    const x86::FarPointer sub = m.put(0x200, difference);
    const x86::FarPointer native = m.cpu.addNative("DOUBLED", [&](Cpu16 &c) {
        uint32_t result = 0;
        CHECK(!c.call(sub, {c.arg16(2), c.arg16(0)}, result));
        c.set16(Cpu16::AX, uint16_t(result * 2));
        return uint16_t(4);
    });
    CHECK(m.cpu.nativeName(native) && *m.cpu.nativeName(native) == "DOUBLED" && !m.cpu.nativeName(sub));
    // push 20; push 5; call far DOUBLED; inc ax; retf
    std::vector<uint8_t> caller = {0x6a, 20, 0x6a, 5, 0x9a, 0, 0, 0, 0, 0x40, 0xcb};
    for (int i = 0; i < 4; ++i)
        caller[size_t(5 + i)] = uint8_t(native >> (8 * i));
    CHECK((m.run(caller) & 0xffff) == 31 && m.cpu.get16(Cpu16::SP) == 0x7000);

    // One that ends the program, and code that never ends.
    const x86::FarPointer fatal = m.cpu.addNative("FATALEXIT", [](Cpu16 &c) {
        c.abort("the program gave up");
        return uint16_t(0);
    });
    for (int i = 0; i < 4; ++i)
        caller[size_t(5 + i)] = uint8_t(fatal >> (8 * i));
    CHECK(has(m.failure(caller), "gave up") && has(m.failure(caller), "FATALEXIT"));
    m.cpu.setInstructionLimit(1000);
    CHECK(has(m.failure({0xeb, 0xfe}), "limit"));
    m.cpu.setInstructionLimit(0);
}

void testSegments() {
    Machine m;
    Cpu16 &c = m.cpu;
    // Two selectors of one block, 8 apart, as Windows hands out more than 64 KB.
    const uint16_t huge = c.allocateSelectors(2);
    CHECK(huge && c.allocateSelectors() == huge + 16);
    c.setDescriptor(huge, {.base = 0x28000, .limit = 0xffff, .present = true, .code = false, .writable = true});
    c.setDescriptor(uint16_t(huge + 8),
                    {.base = 0x38000, .limit = 0xff, .present = true, .code = false, .writable = true});
    c.write16(farPointer(huge, 0xfffe), 0xbeef);
    c.write32(farPointer(uint16_t(huge + 8), 0), 0x12345678);
    CHECK(c.memory()[0x37fff] == 0xbe && c.memory()[0x38000] == 0x78 && c.read16(farPointer(huge, 0xffff)) == 0);
    CHECK(!c.at(farPointer(uint16_t(huge + 8), 0xff), 2) && c.at(farPointer(uint16_t(huge + 8), 0xfe), 2));

    const auto low = uint8_t(huge);
    const auto high = uint8_t(huge >> 8);
    // mov ax, huge; mov es, ax; mov ax, es:[fffe]; retf
    CHECK((m.run({0xb8, low, high, 0x8e, 0xc0, 0x26, 0xa1, 0xfe, 0xff, 0xcb}) & 0xffff) == 0xbeef);
    // Past a limit; a null selector, loaded and then used; one that's nothing; writing on code.
    CHECK(has(m.failure({0xa1, 0xff, 0x7f, 0xcb}), "bad memory"));
    CHECK(has(m.failure({0x31, 0xc0, 0x8e, 0xc0, 0x26, 0xa1, 0, 0, 0xcb}), "null selector"));
    CHECK(has(m.failure({0xb8, 0xf7, 0x7f, 0x8e, 0xc0, 0xcb}), "7ff7"));
    CHECK(has(m.failure({0x2e, 0xa2, 0, 0, 0xcb}), "can't be written"));
    CHECK(has(m.failure({0x9a, 0, 0, 0, 0}), "isn't code") && has(m.failure({0x31, 0xc9, 0xf7, 0xf1}), "division"));
    // A fault names where it was; the registers are as before the call.
    CHECK(has(m.failure({0x90, 0x0f, 0xff}), ":0101") && c.get16(Cpu16::SP) == 0x7000);

    // Freed, it leaves the registers that held it, and may be given out again.
    CHECK(c.setSegment(Cpu16::ES, huge));
    c.freeSelectors(huge, 2);
    CHECK(c.segment(Cpu16::ES) == 0 && !c.setSegment(Cpu16::ES, huge) && c.allocateSelectors(2) == huge);
    CHECK(c.allocateSelectors(9000) == 0);

    // One alone is the last that was freed.
    const uint16_t one = c.allocateSelectors();
    const uint16_t two = c.allocateSelectors();
    const uint16_t three = c.allocateSelectors();
    CHECK(two == one + 8 && three == two + 8);
    c.freeSelectors(three);
    c.freeSelectors(one);
    c.freeSelectors(two);
    c.freeSelectors(two); // again: nothing to free
    CHECK(c.allocateSelectors() == two && c.allocateSelectors() == one);
    c.freeSelectors(two);
    CHECK(c.allocateSelectors(2) == two); // with the one after it, which isn't given out again
    CHECK(c.allocateSelectors() == three + 8);
    c.setDescriptor(m.data, {.base = 0x20000, .limit = 0xf, .present = true, .code = false, .writable = true});
    std::memcpy(&c.memory()[0x20008], "ABCDEFGHI", 9);
    CHECK(c.string(farPointer(m.data, 8)) == "ABCDEFGH" && c.string(farPointer(m.data, 8), 3) == "ABC");
}

void testInstructions() {
    Machine m;
    Cpu16 &c = m.cpu;
    // enter 4, 0; mov word [bp-2], 7; imul ax, [bp-2], 6; leave; retf
    CHECK((m.run({0xc8, 4, 0, 0, 0xc7, 0x46, 0xfe, 7, 0, 0x6b, 0x46, 0xfe, 6, 0xc9, 0xcb}) & 0xffff) == 42);
    // The 386's: mov eax, 12345678h; shld edx, eax, 16; bswap eax; shr eax, 16; retf
    CHECK(m.run({0x66, 0xb8, 0x78, 0x56, 0x34, 0x12, 0x66, 0x0f, 0xa4, 0xc2, 16, 0x66, 0x0f, 0xc8, 0x66, 0xc1, 0xe8, 16,
                 0xcb}) == 0x12347856);
    // rep stosw of 4 words at DI 100h, and repne scasb for its first zero.
    std::memset(&c.memory()[0x20100], 0, 16);
    CHECK((m.run({0x1e, 0x07, 0xfc, 0xbf, 0,    1,    0xb8, 0x41, 0x41, 0xb9, 4,    0,    0xf3, 0xab,
                  0xbf, 0,    1,    0xb9, 0xff, 0xff, 0x30, 0xc0, 0xf2, 0xae, 0x89, 0xf8, 0xcb}) &
           0xffff) == 0x109);
    // Interrupts and ports are somebody else's, or fault.
    CHECK(has(m.failure({0xcd, 0x21, 0xcb}), "interrupt 21") && has(m.failure({0xec, 0xcb}), "port"));
    c.interrupt = [](Cpu16 &cpu, uint8_t n) {
        cpu.set16(Cpu16::AX, uint16_t(cpu.get16(Cpu16::AX) + n));
        return n == 0x21;
    };
    // Programs end by one.
    c.interrupt = [&, answer = c.interrupt](Cpu16 &cpu, uint8_t n) {
        if (cpu.reg[Cpu16::AX] >> 8 != 0x4c)
            return answer(cpu, n);
        cpu.abort("the program ended");
        return true;
    };
    CHECK(has(m.failure({0xb8, 0, 0x4c, 0xcd, 0x21, 0xcb}), "the program ended"));
    c.portIn = [](Cpu16 &, uint16_t port, int size) { return uint32_t(port * size); };
    CHECK((m.run({0xb8, 0, 0x30, 0xcd, 0x21, 0xcb}) & 0xffff) == 0x3021);
    CHECK((m.run({0xba, 0xda, 3, 0xed, 0xcb}) & 0xffff) == 0x3da * 2);
    // mov dx, 3dah; mov di, 40h; mov cx, 3; rep insb; mov si, 40h; mov cl, 2; rep outsb; mov ax, si; retf
    std::string written;
    c.portOut = [&](Cpu16 &, uint16_t port, uint32_t value, int size) {
        written += std::to_string(port) + ":" + std::to_string(value) + ":" + std::to_string(size) + " ";
    };
    CHECK(c.setSegment(Cpu16::ES, m.data));
    CHECK((m.run({0xba, 0xda, 3, 0xbf, 0x40, 0,    0xb9, 3,    0,    0xf3, 0x6c,
                  0xbe, 0x40, 0, 0xb1, 2,    0xf3, 0x6e, 0x89, 0xf0, 0xcb}) &
           0xffff) == 0x42);
    CHECK(written == "986:218:1 986:218:1 " && c.memory()[0x20042] == 218);
    // cli; pushf; pop ax; sti; retf: IF is a program's to change here.
    CHECK((m.run({0xfa, 0x9c, 0x58, 0xfb, 0xcb}) & Cpu16::IF) == 0);
    // A stop asked for from another thread.
    c.requestStop();
    CHECK(has(m.failure({0xcb}), "stopped"));
}

void testCoprocessor() {
    Machine m;
    Cpu16 &c = m.cpu;
    const double a = 2.5;
    const double b = -4;
    std::memcpy(&c.memory()[0x20000], &a, 8);
    std::memcpy(&c.memory()[0x20008], &b, 8);
    // fninit; fld qword [0]; fmul qword [8]; fst qword [10h]; fistp word [18h]; mov ax, [18h]; retf
    CHECK((m.run({0xdb, 0xe3, 0xdd, 0x06, 0,    0,    0xdc, 0x0e, 8,    0, 0xdd,
                  0x16, 0x10, 0,    0xdf, 0x1e, 0x18, 0,    0xa1, 0x18, 0, 0xcb}) &
           0xffff) == uint16_t(-10));
    double product = 0;
    std::memcpy(&product, &c.memory()[0x20010], 8);
    CHECK(product == -10);
    // Decimal digits: fbld [20h]; fchs; fbstp [30h].
    const std::vector<uint8_t> digits = {0x89, 0x67, 0x45, 0x23, 0x01, 0, 0, 0, 0, 0};
    std::copy(digits.begin(), digits.end(), c.memory().begin() + 0x20020);
    m.run({0xdf, 0x26, 0x20, 0, 0xd9, 0xe0, 0xdf, 0x36, 0x30, 0, 0xcb});
    CHECK(std::memcmp(&c.memory()[0x20030], digits.data(), 9) == 0 && c.memory()[0x20039] == 0x80);
    // The state in 16-bit code's 94 bytes and no more, taken back: fld1; fnsave [40h]; frstor [40h]; fnstsw ax.
    c.memory()[0x2009e] = 0x55;
    const uint32_t status = m.run({0xd9, 0xe8, 0xdd, 0x36, 0x40, 0, 0xdd, 0x26, 0x40, 0, 0xdf, 0xe0, 0xcb});
    CHECK((status >> 11 & 7) == 7 && c.memory()[0x2009e] == 0x55 && c.read16(farPointer(m.data, 0x40)) == 0x037f);
    // fcomi came later than these programs.
    CHECK(has(m.failure({0xdb, 0xf1}), "invalid x87"));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.x86_16",
                                        {
                                            {"calls", [](const std::filesystem::path &) { testCalls(); }},
                                            {"segments", [](const std::filesystem::path &) { testSegments(); }},
                                            {"instructions", [](const std::filesystem::path &) { testInstructions(); }},
                                            {"coprocessor", [](const std::filesystem::path &) { testCoprocessor(); }},
                                        });
