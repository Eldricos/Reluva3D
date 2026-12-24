// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::xwing {

/** A piece of music (`.IMC`): its sound, and where it can go on from (docs/engines/xwing/games/xwa/formats/imc.md). */
struct Music {
    audio::Sound sound;
    /** A part played as a whole, in the sound's frames. */
    struct Region {
        size_t start = 0;
        size_t length = 0;
    };
    std::vector<Region> regions;
    /** From the end of a region to the start of another, if the game asks for its hook. */
    struct Jump {
        size_t from = 0;
        size_t to = 0;
        int hook = 0;
        int fadeMillis = 0;
    };
    std::vector<Jump> jumps;
    /** Names for places in it. */
    struct Mark {
        size_t at = 0;
        std::string text;
    };
    std::vector<Mark> marks;
};

/**
 * Reads a piece of music.
 * @param withSound False to read the rest alone: decoding a long one takes a moment.
 */
Error parseMusic(const std::vector<uint8_t> &data, Music &out, bool withSound = true);

} // namespace reluva::xwing
