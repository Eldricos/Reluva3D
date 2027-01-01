// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"
#include "engines/engine.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reluva::ikusa::galaxyangel {

/** The saved games under `savePath` that the game can load, each named by its row in the game's own list, from 1. */
std::vector<SavedGameInfo> savedGames(const std::filesystem::path &savePath);

/**
 * Loads a saved game as the game starts, by clicking its way there as a
 * player would: past the logo, to the title screen's list of saved games,
 * and yes. Ask it about each frame until it's done.
 */
class Resumer {
public:
    enum class State : uint8_t { kLoading, kLoaded, kFailed };
    struct Click {
        int x = 0; ///< in the game's picture
        int y = 0;
    };

    /** @param row The saved game's in the list, from 1. */
    explicit Resumer(int row) : _row(row) {}

    State state() const { return _state; }
    /** What to click now that another frame is shown, if anything. */
    std::optional<Click> next(const x86::Cpu &cpu);

private:
    int _row;
    State _state = State::kLoading;
    uint32_t _kind = 0;
    int _wait = 0;   // frames till the next click
    int _clicks = 0; // on this screen
    int _frames = 0;
    bool _answered = false; // yes, load it
};

} // namespace reluva::ikusa::galaxyangel
