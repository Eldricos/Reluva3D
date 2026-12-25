// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::netimmerse::alphateam {

/**
 * What achievements are judged by: how the missions go, read from the
 * memory of the game's interface code (PE0300.DLL), which the program
 * unpacks and maps itself
 * (docs/engines/netimmerse/games/legoalphateam/systems/achievements.md).
 */
class MissionProgress {
public:
    /** @param cpu Must outlive this. */
    explicit MissionProgress(const x86::Cpu &cpu) : _cpu(cpu) {}

    /** Every fact's name. */
    static const std::vector<std::string> &facts();
    /** A fact's value; nothing before the interface code is found. */
    std::optional<int64_t> fact(const std::string &name) const;

    /** Looks at the game; call it for each frame shown, before the facts are read. */
    void update();

private:
    // The game at one frame.
    struct State {
        std::string space;    // the space loaded: a mission's is "M" and four figures
        uint32_t object = 0;  // the program's own for it, a new one each time a space is loaded
        std::string menu;     // the last menu opened
        bool menuUp = false;  // whether it's still up
        bool leaving = false; // a menu was last asked to go to another space
        bool running = false; // GO was given
        bool replay = false;
        bool hinting = false; // a hint is being shown
        int32_t hintsLeft = 0;
    };
    // What a mission has taken so far, until it's solved.
    struct Effort {
        int64_t tries = 0;
        int64_t hints = 0;
    };

    // Finds the interface code; false while it isn't in memory yet.
    bool find();
    std::optional<State> read() const;
    std::string text(uint32_t address) const;
    // Whether the space before this one was finished, where no menu says so.
    bool finished(const State &now) const;
    void solve(int64_t mission);

    const x86::Cpu &_cpu;
    uint32_t _interface = 0; // where its code is mapped
    uint32_t _looks = 0;
    State _before;
    bool _menuSeen = false; // since the space was loaded
    bool _begins = false;   // a mission may have been loaded as the one before was solved
    int64_t _mission = 0;   // the one played, or played last
    int64_t _solved = 0;
    std::set<int64_t> _streak; // missions solved one after another, each with one GO and no hint
    std::map<int64_t, Effort> _efforts;
};

} // namespace reluva::netimmerse::alphateam
