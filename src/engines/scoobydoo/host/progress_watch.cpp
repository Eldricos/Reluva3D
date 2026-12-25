// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/host/progress_watch.h"

#include "emulation/x86/win32.h"

#include <algorithm>
#include <array>
#include <utility>

namespace reluva::scoobydoo {

using x86::Cpu;

namespace {

constexpr uint32_t kCallSize = 5; // CALL and JMP rel32

// A call in the program that Reluva is told of as it's made.
struct Place {
    uint32_t at = 0;
    uint32_t target = 0;
};

// Sign In's: a new player's save made, and a saved one loaded. ECX is the stage.
constexpr std::array<Place, 2> kSignIn = {{{0x44ef7c, 0x43cc70}, {0x44efd2, 0x43cf80}}};

struct MistakePlace {
    Place place;
    Puzzle puzzle = Puzzle::kComputer;
};

constexpr std::array<MistakePlace, 6> kMistakes = {{
    {{0x452bf9, 0x42b950}, Puzzle::kComputer}, // one of the lines for a wrong test is picked
    {{0x4593b1, 0x4055b0}, Puzzle::kRugs},     // what turns two unlike rugs back is made
    {{0x4478af, 0x4064c0}, Puzzle::kFish},     // Ishmael's line for a barrel too heavy
    {{0x45c5b4, 0x45bde0}, Puzzle::kDoor},     // every symbol pressed is let go
    {{0x457c51, 0x424a40}, Puzzle::kPrizes},   // the light stopped where there is no prize
    {{0x454e89, 0x442470}, Puzzle::kBottles},  // the line for a wrong bottle
}};

} // namespace

Error watchProgress(Cpu &cpu, x86::Win32Process &process, MysteryProgress &progress,
                    const std::function<void()> &signingIn) {
    const auto as = [&cpu](const Place &place) {
        return cpu.valid(place.at, kCallSize) && cpu.read8(place.at) == 0xe8 &&
               cpu.read32(place.at + 1) == place.target - (place.at + kCallSize);
    };
    if (!std::all_of(kSignIn.begin(), kSignIn.end(), as) ||
        !std::all_of(kMistakes.begin(), kMistakes.end(), [&](const MistakePlace &m) { return as(m.place); }))
        return Error::fail("This Scooby.exe isn't one whose progress Reluva can follow");

    // Each goes by a piece of code of its own: a native that touches no register, then on to what was
    // called, which finds the stack as it was left for it.
    const auto tellBefore = [&](const Place &place, const char *name, std::function<void(Cpu &)> told) {
        constexpr uint32_t kPieceSize = 16;
        const uint32_t piece = process.memory().alloc(kPieceSize);
        const uint32_t native = cpu.addNative(name, [told = std::move(told)](Cpu &thread) {
            told(thread);
            return 0u;
        });
        cpu.write8(piece, 0xe8);
        cpu.write32(piece + 1, native - (piece + kCallSize));
        cpu.write8(piece + kCallSize, 0xe9);
        cpu.write32(piece + kCallSize + 1, place.target - (piece + 2 * kCallSize));
        cpu.write32(place.at + 1, piece - (place.at + kCallSize));
    };
    for (const Place &place : kSignIn)
        tellBefore(place, "progress: signing in", [&progress, signingIn](Cpu &thread) {
            progress.signingIn(thread.reg[Cpu::ECX]);
            signingIn();
        });
    for (const MistakePlace &mistake : kMistakes)
        tellBefore(mistake.place, "progress: a mistake",
                   [&progress, puzzle = mistake.puzzle](Cpu &) { progress.mistake(puzzle); });
    return Error::success();
}

} // namespace reluva::scoobydoo
