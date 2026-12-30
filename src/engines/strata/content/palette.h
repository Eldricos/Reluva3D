// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace reluva::strata {

/** The palette index drawn as see-through in sprites and grates; never an opaque colour. */
constexpr uint8_t kTransparent = 0;
/** Indices from here on glow: lighting leaves them as bright as they are. */
constexpr int kFullbright = 240;
/** The light levels of the colour maps: 0 black, kLightLevels - 1 as bright as the texture. */
constexpr int kLightLevels = 32;
/** A sector's light's colours, by number, 0 white: tintName() names them. */
constexpr int kTints = 8;
/** A sector's fog's colours, by number, 0 none: fogName() names them. */
constexpr int kFogs = 6;
/** How far a pixel is into its fog: 0 not at all, kFogSteps - 1 wholly the fog's colour. */
constexpr int kFogSteps = 16;

/** The name of tint `t` in maps (`red`), or of fog `f` (`gray`); empty for 0, and for one out of range. */
///@{
const char *tintName(int t);
const char *fogName(int f);
///@}
/** The tint or fog a name names, or -1 for none. */
///@{
int tintNamed(const std::string &name);
int fogNamed(const std::string &name);
///@}

/**
 * The palette's sixteen ramps, each sixteen shades from dark to light
 * (index ramp * 16 + shade). The grey ramp's shade 0 is kTransparent, and
 * kGlow's shades are each a colour of their own, all of them glowing.
 */
enum Ramp {
    kGray,
    kBrown,
    kTan,
    kRed,
    kOrange,
    kYellow,
    kGreen,
    kOlive,
    kTeal,
    kBlue,
    kNavy,
    kPurple,
    kPink,
    kFlesh,
    kRust,
    kGlow,
    kRamps
};

/** kGlow's colours, by shade. */
namespace glow {
constexpr uint8_t kWhite = kFullbright + 0;
constexpr uint8_t kPaleYellow = kFullbright + 1;
constexpr uint8_t kYellow = kFullbright + 2;
constexpr uint8_t kOrange = kFullbright + 3;
constexpr uint8_t kRedOrange = kFullbright + 4;
constexpr uint8_t kRed = kFullbright + 5;
constexpr uint8_t kDeepRed = kFullbright + 6;
constexpr uint8_t kPaleGreen = kFullbright + 7;
constexpr uint8_t kGreen = kFullbright + 8;
constexpr uint8_t kCyan = kFullbright + 9;
constexpr uint8_t kPaleBlue = kFullbright + 10;
constexpr uint8_t kBlue = kFullbright + 11;
constexpr uint8_t kMagenta = kFullbright + 12;
constexpr uint8_t kLavaBright = kFullbright + 13;
constexpr uint8_t kLava = kFullbright + 14;
constexpr uint8_t kLavaDark = kFullbright + 15;
} // namespace glow

/** The index of shade `shade` (0-15, clamped) of ramp `r`. */
inline uint8_t rampIndex(Ramp r, int shade) {
    shade = shade < 0 ? 0 : shade > 15 ? 15 : shade;
    if (r == kGray && shade == 0)
        shade = 1;
    return uint8_t(int(r) * 16 + shade);
}

/**
 * Strata's palette: its colours, the colour maps that darken them for
 * each light level, and finding the nearest colour to one of a picture's.
 */
class Palette {
public:
    /** The built-in palette. */
    Palette();

    /** The 256 colours, kTransparent's black among them. */
    const std::array<Color, 256> &colors() const { return _colors; }
    /** The colour map for a light level (0 to kLightLevels - 1): each index's colour, darkened. */
    const uint8_t *shade(int level) const {
        level = level < 0 ? 0 : level >= kLightLevels ? kLightLevels - 1 : level;
        return _colormaps[size_t(level)].data();
    }
    /**
     * The same in a sector's coloured light and fog: each colour darkened,
     * coloured by the tint, then `step` of kFogSteps - 1 of the way to the
     * fog's colour. The glowing colours keep their colour in a tint, but
     * not in fog. Built for each tint and fog the first time they're
     * asked for, from any thread.
     */
    const uint8_t *shade(int level, int tint, int fog, int step) const;
    /**
     * The opaque index nearest `c`; one of the glowing colours only when
     * `glowing`.
     */
    uint8_t nearest(Color c, bool glowing = false) const;
    /** nearest() by a table of 32 levels a channel, built on its first use: for whole pictures. */
    uint8_t quantize(Color c) const;
    /**
     * Half of colour `over` and half of `under`, as the nearest opaque
     * index: for what's half see-through. By a table built on its first
     * use, from any thread.
     */
    uint8_t blend(uint8_t over, uint8_t under) const {
        std::call_once(_blendBuilt, [this] { buildBlend(); });
        return _blend[size_t(over) << 8 | under];
    }

private:
    std::array<Color, 256> _colors{};
    std::array<std::array<uint8_t, 256>, kLightLevels> _colormaps{};
    mutable std::vector<uint8_t> _cube;  // 32x32x32, by r, g, b >> 3
    mutable std::vector<uint8_t> _blend; // 256x256, by over then under
    mutable std::once_flag _blendBuilt;
    // By tint and fog: kFogSteps x kLightLevels maps of 256.
    mutable std::array<std::vector<uint8_t>, kTints * kFogs> _lit;
    mutable std::array<std::once_flag, kTints * kFogs> _litBuilt;

    void buildBlend() const;
    void buildLit(int tint, int fog) const;
};

} // namespace reluva::strata
