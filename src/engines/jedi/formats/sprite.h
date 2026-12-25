// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/formats/bitmap.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::jedi {

/** A picture placed on the object it shows. */
struct SpriteFrame {
    /** Where its top left corner is from the object's foot, in its own pixels, y down. */
    ///@{
    int x = 0;
    int y = 0;
    ///@}
    bool flipped = false; // left to right
    int cell = 0;         // the picture, in Sprite::cells
};

/** One frame, which looks the same from every side (.fme; docs/engines/jedi/games/darkforces/formats/fme.md). */
struct StillSprite {
    SpriteFrame frame;
    Picture cell;
};

Error parseStillSprite(const std::vector<uint8_t> &data, StillSprite &out);

/** An animated object, seen from its sides (.wax; docs/engines/jedi/games/darkforces/formats/wax.md). */
struct Sprite {
    static constexpr int kViews = 32;

    /** What it does: walks, attacks, dies... */
    struct Action {
        /** How large it is drawn; 65536 is its own size. */
        ///@{
        int width = 0;
        int height = 0;
        ///@}
        int rate = 0; // frames a second
        /** The sequence seen from each of 32 sides, the first from the front. */
        std::array<int, kViews> views{};
    };

    std::vector<Action> actions;
    std::vector<std::vector<int>> sequences; // each its frames in turn
    std::vector<SpriteFrame> frames;
    std::vector<Picture> cells;
};

Error parseSprite(const std::vector<uint8_t> &data, Sprite &out);

} // namespace reluva::jedi
