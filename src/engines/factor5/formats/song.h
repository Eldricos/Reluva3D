// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::factor5 {

/** A song, a `_SNG` file (docs/engines/factor5/games/rogue/formats/sng.md). Its times are in ticks. */
struct Song {
    /** One thing a pattern does. */
    struct Event {
        enum class Kind {
            kNote,    // number: the key; value: how hard, for `length`
            kControl, // number: a MIDI controller; value: what it's set to
            kOther,   // meaning unknown: the two bytes as stored
        };
        uint32_t tick = 0; // from the pattern's start
        Kind kind = Kind::kNote;
        uint16_t length = 0;
        uint8_t number = 0;
        uint8_t value = 0;
    };
    /** Where a track starts a pattern. */
    struct Region {
        uint32_t tick = 0;
        int program = -1; // -1 to keep the one it has
        int volume = -1;
        int pattern = 0;
    };
    struct Track {
        int number = 0; // 0 to 63
        int channel = 0;
        std::vector<Region> regions;
        uint32_t end = 0;
        bool loops = false;
    };
    /** From a tick on, how many beats a minute. */
    struct Tempo {
        uint32_t tick = 0;
        uint32_t beats = 0;
    };
    std::vector<Track> tracks;
    std::vector<std::vector<Event>> patterns;
    std::vector<Tempo> tempos; // the first at tick 0
};

/** Reads a `_SNG` file. */
Error parseSong(std::span<const uint8_t> data, Song &out);

/** How many tracks a song may have, for the tests that build one. */
constexpr size_t kSongTracks = 64;

} // namespace reluva::factor5
