// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: a card carried in Mille Bornes
// (host/carrying.h), on code built in the test in the original's places,
// with no board under the card.

#include "emulation/x86/cpu.h"
#include "engines/hasbroclassic/host/carrying.h"

#include "tests/support/test.h"

#include <cstdint>
#include <initializer_list>

using namespace reluva;
using namespace reluva::hasbroclassic;

namespace {

constexpr uint32_t kFunction = kBoardSearch - 6;

uint32_t write(x86::Cpu &c, uint32_t at, std::initializer_list<uint8_t> bytes) {
    for (const uint8_t b : bytes)
        c.write8(at++, b);
    return at;
}

// A function that looks from the first board on, finds none, and returns
// the number it goes by.
void writeSearch(x86::Cpu &c) {
    uint32_t at = write(c, kFunction, {0x55, 0x8b, 0xec});                  // push ebp; mov ebp, esp
    at = write(c, at, {0x83, 0xec, 0x50});                                  // sub esp, 0x50
    at = write(c, at, {0x66, 0xc7, 0x45, 0xb4, 0x01, 0x00});                // mov word [ebp-0x4c], 1
    write(c, at, {0xeb, uint8_t(kBoardFound - at - 2)});                    // jmp past the boards
    at = write(c, kBoardFound, {0x0f, 0xbf, 0x45, 0xd0, 0x83, 0xf8, 0x65}); // movsx eax, word [ebp-0x30]; cmp
    write(c, at, {0x8b, 0xe5, 0x5d, 0xc3});                                 // mov esp, ebp; pop ebp; ret
}

// What the function returns, with 0x65, the first board's number, all over the stack.
uint32_t found(x86::Cpu &c) {
    constexpr uint32_t kStack = 0x300000;
    for (uint32_t i = 4; i < 0x100; i += 4)
        c.write32(kStack - i, 0x00650065);
    c.reg[x86::Cpu::ESP] = kStack;
    uint32_t result = 0;
    CHECK(!c.call(kFunction, {}, result));
    CHECK(c.reg[x86::Cpu::ESP] == kStack);
    return result;
}

void testMended() {
    x86::Cpu c(16u << 20);
    writeSearch(c);
    CHECK(found(c) == 0x65); // as it is, it goes by what was left there
    CHECK(mendCarrying(c));
    CHECK(found(c) == 0);
    CHECK(!mendCarrying(c)); // already done
}

void testOtherCode() {
    for (const uint32_t at : {kBoardSearch, kBoardFound, kAfterCode}) {
        x86::Cpu c(16u << 20);
        writeSearch(c);
        c.write8(at, 0xcc);
        const uint8_t next = c.read8(kBoardSearch + 1);
        CHECK(!mendCarrying(c));
        CHECK(c.read8(at) == 0xcc && c.read8(kBoardSearch + 1) == next);
    }
}

} // namespace

static const reluva::test::Suite kSuite("hasbroclassic.unit.carrying",
                                        {
                                            {"mended", [](const std::filesystem::path &) { testMended(); }},
                                            {"other code", [](const std::filesystem::path &) { testOtherCode(); }},
                                        });
