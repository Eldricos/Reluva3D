// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::nfs::nfs3 {

/** What is won by a series of races rather than one. */
enum class Cup { kTournament, kKnockout };

/**
 * What achievements are judged by: the player's progress, read from the
 * memory of the retail nfs3.exe, and what its host sees happen
 * (GameHost::watchProgress). One player's only: with two on one machine or
 * others over a link, no fact has a value.
 */
class Progress {
public:
    /** @param cpu Must outlive this. */
    explicit Progress(const x86::Cpu &cpu) : _cpu(cpu) {}

    /** Every fact's name. */
    static const std::vector<std::string> &facts();
    /** A fact's value now; none for a race's while there is no race. */
    std::optional<int64_t> fact(const std::string &name) const;

    /** A step of a race being played was run. */
    void stepped();
    /** The game has done what follows a race, up to its results. */
    void raceOver() { _racing = false; }
    /** The game found the player to have won the cup just raced. */
    void cupWon(Cup cup);
    /** Whether a code that changes how cars drive, or what they are, is on. */
    bool cheating() const;

private:
    std::optional<int64_t> raceFact(const std::string &name) const;
    // The player's car, or 0.
    uint32_t car() const;

    const x86::Cpu &_cpu;
    bool _racing = false;
    // By Cup: 0, or the level it was won at since the last race, 1 or 2.
    int _cups[2] = {};
};

} // namespace reluva::nfs::nfs3
