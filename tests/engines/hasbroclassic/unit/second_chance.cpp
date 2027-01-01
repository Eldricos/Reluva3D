// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: the card another player chose for a
// Second Chance card in Free Parking (host/second_chance.h), on code built
// in the test in the original's places.

#include "emulation/x86/cpu.h"
#include "engines/hasbroclassic/host/second_chance.h"

#include "tests/support/test.h"

#include <cstdint>
#include <initializer_list>

using namespace reluva;
using namespace reluva::hasbroclassic;

namespace {

constexpr uint32_t kTableAt = 0x200000;
constexpr uint32_t kScored = 0x210000;    // how often a card was scored
constexpr uint32_t kDiscarded = 0x210004; // how often one was discarded
constexpr uint16_t kTwentyPoints = 1;
constexpr uint16_t kFreeParking = 12;

uint32_t write(x86::Cpu &c, uint32_t at, std::initializer_list<uint8_t> bytes) {
    for (const uint8_t b : bytes)
        c.write8(at++, b);
    return at;
}

void writeProgram(x86::Cpu &c) {
    write(c, kChosenCard, {0x8b, 0x8d, 0x68, 0xe8, 0xff, 0xff}); // mov ecx, [ebp-0x1798]
    write(c, kScoreChosen,
          {0x0f, 0xbf, 0xb1, 0xa2, 0x28, 0x00, 0x00,                      // movsx esi, word [ecx+0x28a2]
           0xff, 0x05, 0x00, 0x00, 0x21, 0x00,                            // inc dword [kScored]
           0xe9, 0xbb, 0x00, 0x00, 0x00});                                // jmp kDiscardChosen
    write(c, kDiscardChosen, {0x8b, 0x95, 0x68, 0xe8, 0xff, 0xff,         // mov edx, [ebp-0x1798]
                              0x66, 0x8b, 0x82, 0xc0, 0x27, 0x00, 0x00,   // mov ax, [edx+0x27c0]
                              0xff, 0x05, 0x04, 0x00, 0x21, 0x00, 0xc3}); // inc dword [kDiscarded]; ret
    write(c, kCardKind, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08,              // push ebp; mov ebp, esp; sub esp, 8
                         0x66, 0x83, 0x7d, 0x08, 0x0c,                    // cmp word [ebp+8], 12
                         0xb8, 0x01, 0x00, 0x00, 0x00,                    // mov eax, 1
                         0x72, 0x02,                                      // jb past the next
                         0xb0, 0x03,                                      // mov al, 3
                         0x8b, 0xe5, 0x5d, 0xc2, 0x04, 0x00});            // mov esp, ebp; pop ebp; ret 4
}

// Has the third player's card in the fourth place, `card`, dealt with.
void choose(x86::Cpu &c, uint16_t card) {
    constexpr uint32_t kStack = 0x300000;
    constexpr uint32_t kFrame = 0x310000;
    constexpr uint16_t kPlayer = 2;
    constexpr uint16_t kPlace = 3;
    c.write32(kFrame - 0x1798, kTableAt);
    c.write16(kTableAt + 0x28a2, kPlayer);
    c.write16(kTableAt + 0x27c0, kPlace);
    c.write16(kTableAt + 4 + kPlayer * 0x880 + kPlace * 2, card);
    c.write16(kTableAt + 4 + kPlayer * 0x880 + kPlace * 2 + 2, 0xffff); // the next place isn't the card's
    c.write32(kScored, 0);
    c.write32(kDiscarded, 0);
    c.reg[x86::Cpu::ESP] = kStack;
    c.reg[x86::Cpu::EBP] = kFrame;
    uint32_t result = 0;
    CHECK(!c.call(kChosenCard, {}, result));
    CHECK(c.reg[x86::Cpu::ESP] == kStack && c.reg[x86::Cpu::EBP] == kFrame);
    CHECK(c.read32(kDiscarded) == 1);
}

void testMended() {
    x86::Cpu c(16u << 20);
    writeProgram(c);
    choose(c, kFreeParking);
    CHECK(c.read32(kScored) == 1); // as it is, its number is scored
    CHECK(mendSecondChance(c));
    choose(c, kFreeParking);
    CHECK(c.read32(kScored) == 0);
    choose(c, kTwentyPoints);
    CHECK(c.read32(kScored) == 1);
    CHECK(!mendSecondChance(c)); // already done
}

void testOtherCode() {
    for (const uint32_t at : {kChosenCard, kScoreChosen, kDiscardChosen, kCardKind, kSecondChanceRoom}) {
        x86::Cpu c(16u << 20);
        writeProgram(c);
        c.write8(at, 0xcc);
        const uint32_t start = c.read32(kChosenCard);
        CHECK(!mendSecondChance(c));
        CHECK(c.read8(at) == 0xcc && c.read32(kChosenCard) == start);
    }
}

} // namespace

static const reluva::test::Suite kSuite("hasbroclassic.unit.second_chance",
                                        {
                                            {"mended", [](const std::filesystem::path &) { testMended(); }},
                                            {"other code", [](const std::filesystem::path &) { testOtherCode(); }},
                                        });
