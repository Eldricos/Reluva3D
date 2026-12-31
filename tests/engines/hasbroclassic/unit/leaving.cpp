// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: quitting the card games
// (host/leaving.h), on the code it mends, built in the test, run by the
// interpreter.

#include "emulation/x86/cpu.h"
#include "engines/hasbroclassic/host/leaving.h"

#include "tests/support/test.h"

#include <vector>

using namespace reluva;
using hasbroclassic::kPictureCheck;

namespace {

constexpr uint32_t kPictures = 0x5bb940; // where the pictures are, by number
constexpr uint32_t kShown = 0x62c7e0;    // the first shown thing's picture's number
constexpr uint32_t kStack = 0x300000;    // its top: a bare processor has none of its own
constexpr uint32_t kFrame = 0x280000;    // the function's locals
constexpr uint32_t kPassedOver = 1;
constexpr uint32_t kTaken = 2;

// The code the mending looks for, as ClassicCard.exe has it, and what's
// at either end of it, each made to return which of the two it was.
void writeCheck(x86::Cpu &c) {
    const uint8_t code[] = {0x0f, 0xbf, 0x45, 0xfc, 0x83, 0x3c, 0x85, 0x40, 0xb9, 0x5b, 0x00, 0x00,
                            0x75, 0x02, 0xeb, 0x9b, 0x0f, 0xbf, 0x4d, 0xec, 0x6b, 0xc9, 0x16, 0x66,
                            0x8b, 0x91, 0xe0, 0xc7, 0x62, 0x00, 0x66, 0x89, 0x55, 0xfc};
    for (uint32_t i = 0; i < sizeof code; ++i)
        c.write8(kPictureCheck + i, code[i]);
    for (const auto &[at, value] :
         {std::pair{0x4a59c3u, kPassedOver}, std::pair{uint32_t(kPictureCheck + sizeof code), kTaken}}) {
        c.write8(at, 0xb8); // mov eax, value
        c.write32(at + 1, value);
        c.write8(at + 5, 0xc3); // ret
    }
}

// Which way it goes for a thing showing picture 5, with `left` on the
// stack where the number is to be.
uint32_t check(x86::Cpu &c, uint16_t left, bool pictureThere) {
    c.write16(kShown, 5);
    c.write32(kPictures + 5 * 4, pictureThere ? 0x100000 : 0);
    c.write32(kPictures + 7 * 4, 0x100000);
    c.write16(kFrame - 4, left);
    c.write16(kFrame - 0x14, 0); // the first thing
    c.reg[x86::Cpu::ESP] = kStack;
    c.reg[x86::Cpu::EBP] = kFrame;
    uint32_t result = 0;
    CHECK(!c.call(kPictureCheck, {}, result));
    return result;
}

void testAsItIs() {
    x86::Cpu c(16u << 20);
    writeCheck(c);
    // A picture that's gone is taken, by what was left: the original's slip.
    CHECK(check(c, 7, false) == kTaken);
}

void testMended() {
    x86::Cpu c(16u << 20);
    writeCheck(c);
    CHECK(hasbroclassic::mendLeaving(c));
    for (const uint16_t left : {uint16_t(7), uint16_t(6), uint16_t(5)}) {
        CHECK(check(c, left, false) == kPassedOver);
        CHECK(check(c, left, true) == kTaken);
        CHECK(c.read16(kFrame - 4) == 5);
    }
}

// Code not as expected (another release) is left as it is.
void testOtherCode() {
    x86::Cpu c(16u << 20);
    writeCheck(c);
    c.write8(kPictureCheck + 33, 0xf8);
    std::vector<uint8_t> before(34);
    for (uint32_t i = 0; i < before.size(); ++i)
        before[i] = c.read8(kPictureCheck + i);
    CHECK(!hasbroclassic::mendLeaving(c));
    for (uint32_t i = 0; i < before.size(); ++i)
        CHECK(c.read8(kPictureCheck + i) == before[i]);
}

} // namespace

static const reluva::test::Suite kSuite("hasbroclassic.unit.leaving",
                                        {
                                            {"as it is", [](const std::filesystem::path &) { testAsItIs(); }},
                                            {"mended", [](const std::filesystem::path &) { testMended(); }},
                                            {"other code", [](const std::filesystem::path &) { testOtherCode(); }},
                                        });
