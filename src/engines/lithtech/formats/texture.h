// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::lithtech {

/**
 * A texture (.DTX, docs/engines/lithtech/games/mgm2/formats/dtx.md): the
 * picture at four sizes, each half the one before.
 */
struct Texture {
    uint16_t kind = 0; // bits; which ones are known is in the page
    uint32_t flags = 0;
    bool alpha = false; // how opaque each pixel is, in 16 steps; else all are
    std::array<image::Image, 4> sizes;
};

/** Reads a texture; fails if the file isn't exactly as long as its size says. */
Error readTexture(const std::vector<uint8_t> &data, Texture &out);

/** A sprite (.SPR): textures shown one after another, for ever. */
struct Sprite {
    uint32_t rate = 0;                 // textures a second
    std::vector<std::string> textures; // paths in the archive
};

/** Reads a sprite; fails if anything is left over. */
Error readSprite(const std::vector<uint8_t> &data, Sprite &out);

} // namespace reluva::lithtech
