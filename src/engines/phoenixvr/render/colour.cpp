// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/render/colour.h"

#include <algorithm>
#include <array>
#include <vector>

namespace reluva::phoenixvr {

namespace {

constexpr int kWhite = 0xff0000; // 255 in 16.16

// Bits kept of each channel, red, green and blue.
constexpr std::array<int, 3> kBits = {5, 6, 5};

/**
 * An 8-bit channel to its nearest level of `bits` bits, rounding half up
 * and kept to the top level (0x458030, 0x4580d0).
 */
int nearestLevel(int v, int bits) {
    const int drop = 8 - bits;
    const int top = (1 << bits) - 1;
    const int level = v >> drop;
    return (v & ((1 << drop) - 1)) >= (1 << (drop - 1)) ? std::min(level + 1, top) : level;
}

} // namespace

void store565(uint8_t *rgb, uint16_t colour) {
    const int r = colour >> 11;
    const int g = (colour >> 5) & 0x3f;
    const int b = colour & 0x1f;
    rgb[0] = uint8_t((r << 3) | (r >> 2));
    rgb[1] = uint8_t((g << 2) | (g >> 4));
    rgb[2] = uint8_t((b << 3) | (b >> 2));
}

uint16_t load565(const uint8_t *rgb) {
    return uint16_t(((rgb[0] >> 3) << 11) | ((rgb[1] >> 2) << 5) | (rgb[2] >> 3));
}

void reduceTga(image::Image &picture) {
    const int w = picture.w;
    const int h = picture.h;
    if (w <= 0 || h <= 0)
        return;
    // Each pixel's channels in 16.16, R, G, B, in one array: an index off a
    // row's end is the next row's, as the game's are.
    std::vector<int> v(size_t(w) * h * 3);
    for (size_t i = 0; i < size_t(w) * h; ++i)
        for (size_t c = 0; c < 3; ++c)
            v[i * 3 + c] = picture.rgba[i * 4 + c] << 16;
    auto at = [&](long pixel, size_t c) -> int & { return v[size_t(pixel) * 3 + c]; };
    // Floyd and Steinberg's weights: 7/16 on along the row, 3/16 behind
    // below, 5/16 below and 1/16 ahead below (0x458846, 0x4586ec).
    auto spread = [&](long pixel, int step) {
        for (size_t c = 0; c < 3; ++c) {
            int &p = at(pixel, c);
            p = std::clamp(p, 0, kWhite);
            const int e = p - (nearestLevel(p >> 16, kBits[c]) << (8 - kBits[c]) << 16);
            at(pixel + step, c) += (7 * e) >> 4;
            at(pixel + w - step, c) += (3 * e) >> 4;
            at(pixel + w, c) += (5 * e) >> 4;
            at(pixel + w + step, c) += e >> 4;
        }
    };
    // Every row but the last, by turns left to right and right to left,
    // each but its last pixel; the first pixel's errors behind it go to
    // the end of the row above or its own, which the last pass rounds.
    for (long y = 0; y + 1 < h; ++y) {
        const long row = y * w;
        if (y % 2 == 0) {
            for (long x = 0; x + 1 < w; ++x)
                spread(row + x, 1);
        } else {
            for (long x = w - 2; x >= 0; --x)
                spread(row + x, -1);
        }
    }
    for (size_t i = 0; i < size_t(w) * h; ++i) {
        std::array<int, 3> level{};
        for (size_t c = 0; c < 3; ++c)
            level[c] = nearestLevel(std::clamp(v[i * 3 + c], 0, kWhite) >> 16, kBits[c]);
        store565(&picture.rgba[i * 4], uint16_t((level[0] << 11) | (level[1] << 5) | level[2]));
    }
}

Error decodePicture(const std::vector<uint8_t> &data, image::Image &out, ColourDepth colour) {
    if (Error err = image::decode(data, out))
        return err;
    if (colour == ColourDepth::kHigh)
        reduceTga(out);
    return Error::success();
}

void blendPixel(uint8_t *screen, const uint8_t *picture, int alpha, ColourDepth colour) {
    if (colour == ColourDepth::kTrue) {
        for (int c = 0; c < 3; ++c)
            screen[c] = uint8_t(((picture[c] * alpha) >> 8) + ((screen[c] * (255 - alpha)) >> 8));
        return;
    }
    const uint16_t p = load565(picture);
    const uint16_t s = load565(screen);
    auto mix = [&](int shift, int mask) {
        return (((p >> shift) & mask) * alpha >> 8) + (((s >> shift) & mask) * (255 - alpha) >> 8);
    };
    store565(screen, uint16_t((mix(11, 0x1f) << 11) | (mix(5, 0x3f) << 5) | mix(0, 0x1f)));
}

} // namespace reluva::phoenixvr
