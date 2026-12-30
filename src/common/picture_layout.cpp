// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/picture_layout.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace reluva {

namespace {

// The PC's modes whose lines filled a 4:3 tube though their pixels weren't
// square: CGA's and the PCjr's 200 lines, EGA's 350, VGA's 400 at 70 Hz,
// MDA's and Hercules' 350 and 348, and the unchained VGA modes ("mode X"
// and its kin) programs made of them (docs/common/graphics/presentation.md).
constexpr std::array<std::pair<int, int>, 13> kTubeModes{{{160, 200},
                                                          {320, 200},
                                                          {640, 200},
                                                          {640, 350},
                                                          {720, 348},
                                                          {720, 350},
                                                          {320, 400},
                                                          {360, 400},
                                                          {640, 400},
                                                          {720, 400},
                                                          {360, 240},
                                                          {320, 480},
                                                          {360, 480}}};

// What's left of the picture once the overscan is cut off, in its own
// whole pixels.
struct Cut {
    float x = 0;
    float y = 0;
    float w = 0;
    float h = 0;
};

Cut cutPicture(int width, int height, int overscan) {
    const int percent = std::clamp(overscan, 0, 10);
    const float x = std::floor(float(width) * float(percent) / 100.0f + 0.5f);
    const float y = std::floor(float(height) * float(percent) / 100.0f + 0.5f);
    return {x, y, float(width) - 2 * x, float(height) - 2 * y};
}

// A pixel's width over its height.
float pixelAspect(int width, int height, const DisplayOptions &options, float gameAspect) {
    return pictureAspect(width, height, options.aspect, gameAspect) * float(height) / float(width);
}

} // namespace

void PictureLayout::toPicture(float x, float y, float &px, float &py) const {
    if (empty()) {
        px = x;
        py = y;
        return;
    }
    // Multiplied before it's divided, so a pixel's edge maps exactly.
    px = source.x + (x - dest.x) * source.w / dest.w;
    py = source.y + (y - dest.y) * source.h / dest.h;
}

void PictureLayout::toWindow(float px, float py, float &x, float &y) const {
    x = dest.x + (px - source.x) * scaleX();
    y = dest.y + (py - source.y) * scaleY();
}

bool tubeMode(int width, int height) {
    return std::find(kTubeModes.begin(), kTubeModes.end(), std::pair{width, height}) != kTubeModes.end();
}

float pictureAspect(int width, int height, DisplayOptions::Aspect aspect, float gameAspect) {
    const float square = height > 0 ? float(width) / float(height) : 1;
    switch (aspect) {
    case DisplayOptions::Aspect::k4x3:
        return 4.0f / 3.0f;
    case DisplayOptions::Aspect::kAuto:
        if (gameAspect > 0)
            return gameAspect;
        return tubeMode(width, height) ? 4.0f / 3.0f : square;
    default:
        return square;
    }
}

PictureLayout layoutPicture(int width, int height, int windowW, int windowH, const DisplayOptions &options,
                            float gameAspect) {
    PictureLayout layout;
    if (width <= 0 || height <= 0 || windowW <= 0 || windowH <= 0)
        return layout;
    const Cut cut = cutPicture(width, height, options.overscan);
    if (cut.w <= 0 || cut.h <= 0)
        return layout;
    const float par = pixelAspect(width, height, options, gameAspect);
    // Zoom lays the picture out in a window that much larger, about the
    // real one's centre.
    const float zoom = float(std::clamp(options.zoom, 100, 400)) / 100.0f;
    const float roomW = float(windowW) * zoom;
    const float roomH = float(windowH) * zoom;

    float w = 0;
    float h = 0;
    if (options.integerScaling != DisplayOptions::Whole::kOff) {
        // The largest multiple down whose width across fits too; none (a
        // window smaller than the picture) leaves it to the fit.
        for (int down = static_cast<int>(roomH / cut.h); down >= 1 && w == 0; --down) {
            float across = float(down) * par;
            if (options.integerScaling == DisplayOptions::Whole::kBoth)
                across = std::max(1.0f, std::floor(across + 0.5f));
            if (cut.w * across <= roomW) {
                w = cut.w * across;
                h = cut.h * float(down);
            }
        }
    }
    if (w == 0) {
        if (options.fit == DisplayOptions::Fit::kStretch) {
            w = roomW;
            h = roomH;
        } else {
            const float byWidth = roomW / (cut.w * par);
            const float byHeight = roomH / cut.h;
            const float scale =
                options.fit == DisplayOptions::Fit::kFill ? std::max(byWidth, byHeight) : std::min(byWidth, byHeight);
            w = cut.w * par * scale;
            h = cut.h * scale;
        }
    }
    w = std::max(1.0f, std::floor(w + 0.5f));
    h = std::max(1.0f, std::floor(h + 0.5f));

    // Centred on whole pixels, then cut to the window, the source with it.
    PictureRect dest{std::floor((float(windowW) - w) / 2), std::floor((float(windowH) - h) / 2), w, h};
    PictureRect source{cut.x, cut.y, cut.w, cut.h};
    const float perX = cut.w / w;
    const float perY = cut.h / h;
    if (dest.x < 0) {
        source.x -= dest.x * perX;
        dest.w += dest.x;
        dest.x = 0;
    }
    if (dest.y < 0) {
        source.y -= dest.y * perY;
        dest.h += dest.y;
        dest.y = 0;
    }
    dest.w = std::min(dest.w, float(windowW) - dest.x);
    dest.h = std::min(dest.h, float(windowH) - dest.y);
    source.w = dest.w * perX;
    source.h = dest.h * perY;
    layout.source = source;
    layout.dest = dest;
    return layout;
}

void scaledWindowSize(int width, int height, int scale, const DisplayOptions &options, float gameAspect, int &windowW,
                      int &windowH) {
    windowW = windowH = 0;
    if (width <= 0 || height <= 0 || scale <= 0)
        return;
    const Cut cut = cutPicture(width, height, options.overscan);
    const float par = pixelAspect(width, height, options, gameAspect);
    // A pixel's shorter side is `scale` of the window's; the other as its
    // shape says.
    float across = par >= 1 ? float(scale) * par : float(scale);
    float down = par >= 1 ? float(scale) : float(scale) / par;
    if (options.integerScaling == DisplayOptions::Whole::kBoth) {
        across = std::floor(across + 0.5f);
        down = std::floor(down + 0.5f);
    }
    windowW = static_cast<int>(std::floor(cut.w * across + 0.5f));
    windowH = static_cast<int>(std::floor(cut.h * down + 0.5f));
}

} // namespace reluva
