// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/draw.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::carmen {

/** A script in the program that moves up to five sprites (docs/engines/carmen/formats/program.md). */
struct Animation {
    /** What a step does, by its first byte; its arguments are in the order given. */
    enum class Op : uint8_t {
        kEnd,
        kFrames,  ///< Sprite, first and last picture, which it goes round from the first.
        kX,       ///< Sprite, then its left side, 16 bits.
        kY,       ///< Sprite, then how far its foot is above the area's, 16 bits.
        kSpeed,   ///< Sprite, pixels to the right and up at each frame, signed.
        kPlay,    ///< How many frames, ticks each lasts.
        kRepeat,  ///< How many times kNext is to go back.
        kNext,    ///< Steps to go by from here, signed, while there are times left.
        kWait,    ///< Ticks, 16 bits.
        kCall,    ///< One of the program's functions.
        kShowAll, ///< Has the next frame bring all of the area to the screen, not only what changed.
        kColor,   ///< Sprite, then 0: every pixel; -1: see-through; else a shape in the colour before it.
        kSound,   ///< Which, and whether to wait for it.
        kMode,    ///< Sprite, how its pixels are combined.
    };
    struct Step {
        Op op = Op::kEnd;
        std::array<uint8_t, 3> args{};

        /** The 16-bit argument that starts at `args[i]`. */
        int word(size_t i) const { return int16_t(args[i] | args[i + 1] << 8); }
    };

    Rect area;               // of the screen, from whose left and foot its sprites are placed
    bool seeThrough = false; // how its sprites are drawn, unless kColor says
    int background = 0;      // 0 if it's what the screen shows, else a colour and 1
    std::vector<Step> steps; // without the last, kEnd
};

/** Reads the script at the start of `data`, which can go on past its end. */
Error readAnimation(std::span<const uint8_t> data, Animation &out);

} // namespace reluva::carmen
