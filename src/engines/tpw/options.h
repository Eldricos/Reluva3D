// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/archive.h"
#include "common/types.h"

#include <array>
#include <filesystem>

namespace reluva::tpw {

/**
 * The Options screen's settings that Reluva follows: the game's speed,
 * the sound's three volumes, the advisor and the tip of the day, kept in `options.txt` in the
 * game's save folder. See docs/engines/tpw/games/simcoaster/systems/options.md.
 */
struct GameOptions {
    /** The game's speed in a new player's options: Config.sam's default config's DefaultGameSpeed. */
    static constexpr int kNormalSpeed = 70;
    /**
     * How long a park's day lasts at 100 percent, in milliseconds; at other
     * speeds in proportion, 10 percent ten times as long: the second
     * recording's dates, 11 days in 50 seconds at 100 percent, about 47
     * seconds a day at 10.
     */
    static constexpr uint64_t kFullSpeedDayMillis = 4550;
    /** The fastest the game's speed goes, percent (inferred: its knob a third along at 101). */
    static constexpr int kFastestSpeed = 300;
    int gameSpeed = kNormalSpeed; // percent, 10 to kFastestSpeed
    /** Each kind of sound's volume, percent: sound effects, speech, music. */
    std::array<int, 3> volume{100, 100, 100};
    bool advisor = true;
    /** Show Tip of the Day: ticked in the second recording's options (ch013 6:23, 34:46). */
    bool tipOfTheDay = true;
};

/**
 * A new player's options, as the game's settings give them: the default
 * config's speed (`Config.sam`) and the sound's levels (`sound.sam`).
 */
GameOptions defaultOptions(const SearchSet &files);

/** The options kept in the save folder, or `defaults` for those it hasn't. */
GameOptions readOptions(const std::filesystem::path &saveFolder, const GameOptions &defaults);

/** Sets the mixer's volumes for each kind of sound by them; nothing for nullptr. */
void applyOptions(const GameOptions &options, audio::Mixer *mixer);

/** Keeps them there; nothing without a folder. */
Error writeOptions(const std::filesystem::path &saveFolder, const GameOptions &options);

} // namespace reluva::tpw
