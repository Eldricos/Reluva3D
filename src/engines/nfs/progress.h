// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::nfs {

/** What is won by a series of races rather than one. */
enum class Cup { kTournament, kKnockout };

/**
 * What achievements are judged by: the player's progress, read from the
 * memory of the game's own program, and what its host sees happen
 * (GameHost::watchProgress). One player's only: with two on one machine or
 * others over a link, no fact has a value.
 */
class Progress {
public:
    virtual ~Progress() = default;

    /** Every fact's name. */
    virtual const std::vector<std::string> &names() const = 0;
    /** A fact's value now; none for a race's while there is no race. */
    virtual std::optional<int64_t> fact(const std::string &name) const = 0;

    /** A step of a race was run. */
    virtual void stepped() = 0;
    /** The race is over, up to its results. */
    virtual void raceOver() = 0;
    /**
     * The game found the player to have won something by a cup.
     * @param cars How many of NFS II SE's bonus cars it is worth; 0 for any other.
     */
    virtual void cupWon(Cup cup, int cars) = 0;
    /** Whether a code that changes how cars drive, or what they are, is on. */
    virtual bool cheating() const = 0;
};

/**
 * The progress of a game's program, by its file name.
 * @param cpu Must outlive it.
 */
std::unique_ptr<Progress> makeProgress(const x86::Cpu &cpu, const std::string &program);

} // namespace reluva::nfs
