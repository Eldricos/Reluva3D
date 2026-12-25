// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * A cut scene's script: the pictures, palettes and sounds in it, and what
 * each of them does at which frame
 * (FILM; docs/engines/jedi/games/darkforces/formats/film.md).
 */
struct Film {
    enum class Kind { kView, kPicture, kAnimation, kCustom, kPalette, kSound };

    /** What a command does, by its number in the file. Others are in some films, and do nothing. */
    enum Code {
        kMove = 4,        // x, y, and 1/256ths of each
        kSpeed = 5,       // as kMove, added each frame
        kLayer = 6,       // the larger the further back
        kFrame = 7,       // of an animation, and 1/256ths of one
        kAnimate = 8,     // as kFrame, added each frame
        kCue = 9,         // of the music, by its place in the sequence
        kShow = 13,       // 0 hides it
        kFlip = 14,       // left to right, top to bottom; the second does nothing
        kSetPalette = 15, // the palette's colours become the screen's
        kCut = 18,        // how the picture and the colours change (transition.h)
        kPlay = 19,
        kStop = 20,
        kVolume = 21,     // 0 to 127
        kFade = 22,       // to a volume, in 1/60ths of a second
        kLasting = 24,    // above 0 at the start: it goes on past the film's end; the films have 2 for voices
        kPlayAt = 25,     // 1 to play it, the volume, then as kFade; zeros are left out
        kPlayPanned = 28, // as kPlayAt, the pan (64 the middle), then as kFade for the pan
    };

    struct Command {
        int frame = 0; // when
        int code = 0;
        std::vector<int> values;
    };

    /** Something in it, with what it does in the order of time. */
    struct Part {
        Kind kind = Kind::kView;
        std::string file; // in the film's archive, as LfdArchive lists it: "ship.ANIM"
        std::vector<Command> commands;
    };

    int length = 0; // in frames
    std::vector<Part> parts;
};

Error parseFilm(const std::vector<uint8_t> &data, Film &out);

} // namespace reluva::jedi
