// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>

namespace reluva::director {

/** A bitmap member (docs/engines/director/formats/cast-members.md#bitmaps). */
struct Bitmap {
    int width = 0;
    int height = 0;
    /** The point that goes to a sprite's place, from the picture's top left corner. */
    ///@{
    int registrationX = 0;
    int registrationY = 0;
    ///@}
    int depth = 1; ///< bits a pixel in the file: 1, 8, 16 or 32
    /** Whose palette an 8-bit one is in: a cast and a member, or -1 and one of Director's own. */
    ///@{
    int paletteCast = 0;
    int palette = 0;
    ///@}
    /** Its pixels: as colour numbers (kCLUT8) at 1 and 8 bits, white being 0 and black 255; else in full (kRGBA32). */
    Surface pixels;
};

/** What a bitmap is, all but its pixels, from the member's own part. */
Error readBitmapDetails(std::span<const uint8_t> details, Bitmap &out);
/** The whole bitmap: `bits` is its `BITD`, which one without a size doesn't have. */
Error readBitmap(std::span<const uint8_t> details, std::span<const uint8_t> bits, Bitmap &out);

/** A bitmap's pixels in full colour. False if its palette isn't one of Director's own that are known. */
bool toFullColor(const Bitmap &bitmap, Surface &out);

} // namespace reluva::director
