// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::legoisland {

/**
 * What achievements are judged by: how the player registered is getting on,
 * read from the memory of the game's code, LEGO1.DLL
 * (docs/engines/legoisland/systems/achievements.md).
 */
class IslandProgress {
public:
    /**
     * @param cpu Must outlive this.
     * @param dllBase Where LEGO1.DLL is loaded.
     */
    IslandProgress(const x86::Cpu &cpu, uint32_t dllBase) : _cpu(cpu), _dll(dllBase) {}

    /** Every fact's name. */
    static const std::vector<std::string> &facts();
    /** A fact's value; nothing before the game has set itself up, or for a LEGO1.DLL that isn't known. */
    std::optional<int64_t> fact(const std::string &name) const;

private:
    // Over the five characters and the five jobs that are scored.
    struct Scores {
        int64_t scored = 0; // jobs with a score of any kind
        int64_t red = 0;    // those with a red one, the best
        int64_t scoredByOne = 0;
        int64_t redByOne = 0;
    };

    // The game's own object for how it stands; 0 before it's made.
    uint32_t state() const;
    // One of its parts, which go in a saved game, by where the DLL has that part's class (and a build's name); 0 if
    // it hasn't been made yet.
    uint32_t part(uint32_t dllOffset, const char *build = nullptr) const;
    // A character's best score for a job: 0 to 3.
    int64_t score(size_t job, uint32_t character) const;
    Scores scores() const;
    bool built(const char *build) const;
    int64_t vehicle() const;
    int64_t ending() const;

    const x86::Cpu &_cpu;
    uint32_t _dll;
};

} // namespace reluva::legoisland
