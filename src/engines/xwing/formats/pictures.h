// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <vector>

namespace reluva::xwing {

/** A frame of a `.CBM`, the front end's pictures (docs/engines/xwing/games/xwa/formats/cbm.md). */
struct CbmFrame {
    /** What the frame doesn't cover is clear (alpha 0). */
    image::Image picture;
    /** Where it goes on the 640x480 screen. */
    int left = 0;
    int top = 0;
};

/** Reads a `.CBM`'s frames; an error, with `out` empty, if it's damaged. */
Error parseCbm(const std::vector<uint8_t> &data, std::vector<CbmFrame> &out);

/** A picture of a `.DAT` in `RESDATA`, flight's pictures (docs/engines/xwing/games/xwa/formats/dat.md). */
struct ResourcePicture {
    int group = 0;
    int number = 0;
    /** How its pixels are stored: 7, 23 or 24. */
    int type = 0;
    /** The offsets stored with it. */
    int x = 0;
    int y = 0;
    image::Image picture;
};

/** Reads a `.DAT`'s pictures, group by group; an error, with `out` empty, if it's damaged. */
Error parseDat(const std::vector<uint8_t> &data, std::vector<ResourcePicture> &out);

} // namespace reluva::xwing
