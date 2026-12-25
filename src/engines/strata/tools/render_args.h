// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/render/renderer.h"
#include "engines/strata/world/geometry.h"
#include "engines/strata/world/level.h"

#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace reluva::strata {

/** The widest and tallest picture `reluva-tool strata render` draws: a frame this size is 64 MB. */
constexpr int kMaxRenderSize = 8192;

/**
 * A tool's number: `text` read in full, finite, from `low` to `high`, and
 * whole if `whole` says so.
 * @return none for anything else
 */
inline std::optional<float> readNumber(const std::string &text, float low, float high, bool whole) {
    char *end = nullptr;
    const float f = std::strtof(text.c_str(), &end);
    if (text.empty() || *end != '\0' || !std::isfinite(f) || f < low || f > high || (whole && f != std::floor(f)))
        return std::nullopt;
    return f;
}

/** What `reluva-tool strata render` is asked for after its project, map and file. */
struct RenderArguments {
    std::optional<Camera> from; ///< where it's seen from, its sector not yet found; else the player start
    int width = 640;
    int height = 400;
};

/**
 * Reads render's last arguments: none, "x y z angle pitch", or those and
 * "width height". Each must be a number in full: finite, the place within
 * the map's reach, the angle in degrees, the pitch from -1 to 1, and the
 * size whole, from 1 to kMaxRenderSize.
 *
 * @return false, `out` as it was, for any other arguments
 */
inline bool readRenderArguments(const std::vector<std::string> &args, RenderArguments &out) {
    if (args.size() != 0 && args.size() != 5 && args.size() != 7)
        return false;
    std::vector<float> n;
    for (const std::string &a : args) {
        char *end = nullptr;
        const float f = std::strtof(a.c_str(), &end);
        if (a.empty() || *end != '\0' || !std::isfinite(f))
            return false;
        n.push_back(f);
    }
    RenderArguments read;
    if (!n.empty()) {
        // Further than this from 0 is outside any map, and the angle loses its last degree.
        for (int i = 0; i < 4; ++i)
            if (std::fabs(n[size_t(i)]) > kMaxCoordinate * 4)
                return false;
        if (std::fabs(n[4]) > 1)
            return false;
        Camera c;
        c.pos = {n[0], n[1]};
        c.z = n[2];
        c.angle = radians(n[3]);
        c.pitch = n[4];
        read.from = c;
    }
    if (n.size() == 7) {
        for (const float s : {n[5], n[6]})
            if (s < 1 || s > kMaxRenderSize || s != std::floor(s))
                return false;
        read.width = int(n[5]);
        read.height = int(n[6]);
    }
    out = read;
    return true;
}

} // namespace reluva::strata
