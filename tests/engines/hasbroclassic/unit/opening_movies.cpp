// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: leaving out the card games' opening
// movies (host/opening_movies.h), on the starts of the two functions that
// play them, built in the test.

#include "emulation/x86/cpu.h"
#include "engines/hasbroclassic/host/opening_movies.h"

#include "tests/support/test.h"

#include <utility>

using namespace reluva;

namespace {

constexpr uint32_t kNewPlayer = 0x5625bf;
constexpr uint32_t kStart = 0x5625ee;
constexpr uint32_t kPlayed = 0x100000; // written by each, as it plays its movie

void writePlayers(x86::Cpu &c) {
    for (const auto &[at, name] : {std::pair{kNewPlayer, 0x5b0134u}, std::pair{kStart, 0x5b0160u}}) {
        c.write32(at, 0x68ec8b55); // push ebp; mov ebp, esp; push name
        c.write32(at + 4, name);
        c.write16(at + 8, 0x05ff); // inc dword [kPlayed]
        c.write32(at + 10, kPlayed);
    }
}

void testLeftOut() {
    x86::Cpu c(16u << 20);
    writePlayers(c);
    CHECK(hasbroclassic::skipOpeningMovies(c));
    for (const uint32_t at : {kNewPlayer, kStart}) {
        c.reg[x86::Cpu::ESP] = 0x300000; // a bare processor has no stack of its own
        uint32_t result = 0;
        CHECK(!c.call(at, {}, result));
        CHECK(c.reg[x86::Cpu::ESP] == 0x300000);
    }
    CHECK(c.read32(kPlayed) == 0);
}

// Code not as expected (another release) is left as it is, both parts of it.
void testOtherCode() {
    x86::Cpu c(16u << 20);
    writePlayers(c);
    c.write32(kStart + 4, 0x5b0164);
    CHECK(!hasbroclassic::skipOpeningMovies(c));
    CHECK(c.read32(kNewPlayer) == 0x68ec8b55);
    CHECK(c.read32(kStart) == 0x68ec8b55);
}

} // namespace

static const reluva::test::Suite kSuite("hasbroclassic.unit.opening_movies",
                                        {
                                            {"left out", [](const std::filesystem::path &) { testLeftOut(); }},
                                            {"other code", [](const std::filesystem::path &) { testOtherCode(); }},
                                        });
