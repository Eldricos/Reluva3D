// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::scoobydoo {

/** The puzzles whose mistakes are counted. */
enum class Puzzle : uint8_t { kComputer, kRugs, kFish, kDoor, kPrizes, kBottles };
inline constexpr size_t kPuzzles = 6;

/**
 * What achievements are judged by: the mystery of the player signed in,
 * read from the memory of the game's own program
 * (docs/engines/scoobydoo/games/jinx/systems/achievements.md), and what
 * watchProgress() sees happen. Facts have values only once a level has
 * been chosen.
 */
class MysteryProgress {
public:
    /** @param cpu Must outlive this. */
    explicit MysteryProgress(const x86::Cpu &cpu) : _cpu(cpu) {}

    /** Every fact's name. */
    static const std::vector<std::string> &facts();
    std::optional<int64_t> fact(const std::string &name) const;

    /** A player's mystery is about to be made or loaded. @param stage The program's object that keeps it. */
    void signingIn(uint32_t stage);
    /** A mistake was made in a puzzle. */
    void mistake(Puzzle puzzle) { ++_mistakes[size_t(puzzle)]; }
    /** Notices a puzzle or the fruit stall come into; call before the facts are read. */
    void update();

private:
    uint32_t state() const;
    // Whether there is a mystery: the level screen has set one up.
    bool begun() const;
    uint32_t place() const;
    int64_t flag(uint32_t number) const;
    int64_t variable(uint32_t number) const;
    int64_t flags(uint32_t first, uint32_t count) const;

    const x86::Cpu &_cpu;
    uint32_t _stage = 0;
    uint32_t _place = 0;
    int64_t _snacksBefore = 0; // the fruit stall's game
    std::array<int64_t, kPuzzles> _mistakes{};
};

} // namespace reluva::scoobydoo
