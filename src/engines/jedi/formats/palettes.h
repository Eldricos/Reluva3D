// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/palette.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::jedi {

/** A palette (.pal): 256 colours of 6 bits a channel (docs/engines/jedi/games/darkforces/formats/pal.md). */
Error parsePalette(const std::vector<uint8_t> &data, Palette &out);

/** Part of a palette (PLTT), of 8 bits a channel, for the pictures it comes with. */
struct PartialPalette {
    int first = 0; // the entry the first colour is for
    std::vector<Color> colors;
};

/** A PLTT (docs/engines/jedi/games/darkforces/formats/pltt.md). */
Error parsePartialPalette(const std::vector<uint8_t> &data, PartialPalette &out);

/** Which colour each looks like at each strength of light (.cmp), for one palette. */
struct Colormap {
    static constexpr int kLevels = 32;
    /** Light the player gives off, by distance: 0 to 31 off a level's darkness. */
    static constexpr int kFalloff = 128;

    /** At [level * 256 + colour], level 0 the darkest. */
    std::array<uint8_t, size_t(kLevels) * 256> shades{};
    std::array<uint8_t, kFalloff> falloff{};
};

/** A .cmp (docs/engines/jedi/games/darkforces/formats/cmp.md). */
Error parseColormap(const std::vector<uint8_t> &data, Colormap &out);

} // namespace reluva::jedi
