// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: Go in Cribbage not said for a player at
// another computer (host/saying_go.h), on code built in the test in the
// original's places.

#include "emulation/x86/cpu.h"
#include "engines/hasbroclassic/host/saying_go.h"

#include "tests/support/test.h"

#include <cstdint>
#include <initializer_list>

using namespace reluva;
using namespace reluva::hasbroclassic;

namespace {

constexpr uint32_t kTable = 0x200000;
constexpr uint32_t kTurn = kTable + 6;   // a word: whose turn it is
constexpr uint32_t kSaid = kTable + 0x8; // how often Go was said

uint32_t write(x86::Cpu &c, uint32_t at, std::initializer_list<uint8_t> bytes) {
    for (const uint8_t b : bytes)
        c.write8(at++, b);
    return at;
}

uint32_t call(x86::Cpu &c, uint32_t at, uint32_t target) {
    c.write8(at, 0xe8);
    c.write32(at + 1, target - (at + 5));
    return at + 5;
}

// Seat 0 is played here, seat 1 at another computer.
void writeProgram(x86::Cpu &c) {
    write(c, kCardPressed, {0xb9, 0xd8, 0x1a, 0x6f, 0x00});                   // mov ecx, kSeats
    call(c, write(c, kAnyElsewhere, {0x51, 0x8b, 0x4d, 0xf8}), kIsElsewhere); // push ecx; mov ecx, [ebp-8]; call
    write(c, call(c, kGoPressed, kSayGo), {0xc3});                            // call; ret
    write(c, kSayGo, {0xff, 0x41, 0x08, 0xc3});                               // inc dword [ecx+8]; ret
    write(c, kIsElsewhere,
          {0x66, 0x83, 0x7c, 0x24, 0x04, 0x01, // cmp word [esp+4], 1
           0x0f, 0x94, 0xc0,                   // sete al
           0x33, 0xc9,                         // xor ecx, ecx
           0xc2, 0x04, 0x00});                 // ret 4
}

// How often Go has been said, after the button is pressed in `seat`'s turn.
uint32_t press(x86::Cpu &c, uint16_t seat) {
    constexpr uint32_t kStack = 0x300000;
    c.write16(kTurn, seat);
    c.reg[x86::Cpu::ESP] = kStack;
    c.reg[x86::Cpu::ECX] = kTable;
    uint32_t result = 0;
    CHECK(!c.call(kGoPressed, {}, result));
    CHECK(c.reg[x86::Cpu::ESP] == kStack);
    return c.read32(kSaid);
}

void testMended() {
    x86::Cpu c(16u << 20);
    writeProgram(c);
    CHECK(press(c, 0) == 1);
    CHECK(press(c, 1) == 2); // as it is, it's said for the other too
    CHECK(mendSayingGo(c));
    CHECK(press(c, 1) == 2);
    CHECK(press(c, 0) == 3);
    CHECK(!mendSayingGo(c)); // already done
}

void testOtherCode() {
    for (const uint32_t at : {kGoPressed, kAnyElsewhere, kCardPressed, kGoRoom}) {
        x86::Cpu c(16u << 20);
        writeProgram(c);
        c.write8(at, 0xcc);
        const uint32_t target = c.read32(kGoPressed + 1);
        CHECK(!mendSayingGo(c));
        CHECK(c.read8(at) == 0xcc && c.read32(kGoPressed + 1) == target);
    }
}

} // namespace

static const reluva::test::Suite kSuite("hasbroclassic.unit.saying_go",
                                        {
                                            {"mended", [](const std::filesystem::path &) { testMended(); }},
                                            {"other code", [](const std::filesystem::path &) { testOtherCode(); }},
                                        });
