// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::yahtzee {

/**
 * What achievements are judged by: the match at the table, read from the
 * memory of the game's own program (docs/engines/yahtzee/systems/achievements.md),
 * and what watchProgress() sees happen. Facts have values only in a match
 * of one person's, alone or against computer players, played from its
 * start.
 */
class Progress {
public:
    /** @param cpu Must outlive this. */
    explicit Progress(const x86::Cpu &cpu) : _cpu(cpu) {}

    /** Every fact's name. */
    static const std::vector<std::string> &facts();
    std::optional<int64_t> fact(const std::string &name) const;

    /** @param game Where the program keeps the match, its CYahtzeeGame. */
    void begun(uint32_t game);
    void scored();
    void undone();
    /** A saved match took this one's place. */
    void loaded() { _fromStart = false; }

private:
    // Its row and column, as the program numbers them.
    using Cell = std::pair<uint32_t, uint32_t>;

    std::vector<uint32_t> players() const;
    // The only one who isn't the computer, or 0.
    uint32_t person(const std::vector<uint32_t> &players) const;
    uint32_t mode() const;
    // Every cell a player of this match fills.
    std::vector<Cell> cells() const;
    int32_t score(uint32_t player, Cell cell) const;
    // Whether it was filled by a Yahtzee worth a bonus, whatever row it is.
    bool byBonus(uint32_t player, Cell cell) const;
    int64_t total(uint32_t player) const;
    bool full(uint32_t player) const;
    int64_t bonuses(uint32_t player, uint32_t row) const;
    int64_t opponents(const std::vector<uint32_t> &players, uint32_t kind) const;
    // The cell of the score that can be taken back, or was last.
    Cell undoCell() const;

    const x86::Cpu &_cpu;
    uint32_t _game = 0;
    bool _fromStart = false;
    // Cells filled with a full house, a straight or a Yahtzee from a turn's first roll.
    std::set<Cell> _firstRolls;
};

} // namespace reluva::yahtzee
