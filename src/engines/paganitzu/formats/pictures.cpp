// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/formats/pictures.h"

#include "common/bytes.h"
#include "engines/paganitzu/formats/bsave.h"
#include "graphics/draw.h"
#include "graphics/palette.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>

namespace reluva::paganitzu {

namespace {

constexpr size_t kSizeWords = 4; // the width and the height, a word each
constexpr int kEgaPlanes = 4;
constexpr int kCgaBits = 2; // a pixel

/** A picture's size as stored, and that of the array it's in, which has a few bytes over. */
struct Kind {
    int width; // in bits, for CGA's
    int height;
    size_t bytes;
};

constexpr std::array<Kind, 6> kKinds{{
    {16, 16, 138}, // a tile
    {32, 16, 138}, // a tile for CGA
    {5, 6, 34},    // a digit
    {10, 6, 34},   // a digit for CGA
    {33, 16, 326}, // Part 2's fire
    {37, 5, 106},  // and its eyes
}};

constexpr Color egaColor(size_t index) {
    return {kEgaColors.at(index * 3), kEgaColors.at(index * 3 + 1), kEgaColors.at(index * 3 + 2)};
}

} // namespace

Error readPictures(std::span<const uint8_t> file, Display display, std::vector<Surface> &out) {
    out.clear();
    std::vector<uint8_t> data;
    if (Error err = readBsave(file, data))
        return err;
    const size_t planes = display == Display::kCga ? 1 : kEgaPlanes;
    for (size_t at = 0; at < data.size();) {
        if (data.size() - at < kSizeWords)
            return Error::fail("ends inside picture " + std::to_string(out.size()));
        const int storedWidth = readLE16(&data[at]);
        const int height = readLE16(&data[at + 2]);
        const auto kind =
            std::ranges::find_if(kKinds, [&](const Kind &k) { return k.width == storedWidth && k.height == height; });
        const size_t pitch = size_t(storedWidth + 7) / 8;
        if (kind == kKinds.end() || kSizeWords + pitch * planes * size_t(height) > kind->bytes)
            return Error::fail("picture " + std::to_string(out.size()) + " isn't of a size the game has");
        if (kind->bytes > data.size() - at)
            return Error::fail("ends inside picture " + std::to_string(out.size()));
        const int width = display == Display::kCga ? storedWidth / kCgaBits : storedWidth;
        Surface picture;
        picture.create(width, height, PixelFormat::kCLUT8);
        for (int y = 0; y < height; ++y) {
            const uint8_t *row = &data[at + kSizeWords + pitch * planes * size_t(y)];
            for (int x = 0; x < width; ++x) {
                int color = 0;
                if (display == Display::kCga)
                    color = row[x / 4] >> (6 - x % 4 * kCgaBits) & 3;
                else
                    for (int plane = 0; plane < kEgaPlanes; ++plane)
                        color |= (row[size_t(plane) * pitch + size_t(x / 8)] >> (7 - x % 8) & 1) << plane;
                picture.row(y)[x] = uint8_t(color);
            }
        }
        out.push_back(std::move(picture));
        at += kind->bytes;
    }
    return Error::success();
}

std::span<const Color> displayColors(Display display) {
    static constexpr std::array<Color, 16> kEga = [] {
        std::array<Color, 16> colors{};
        for (size_t i = 0; i < colors.size(); ++i)
            colors.at(i) = egaColor(i);
        return colors;
    }();
    static constexpr std::array<Color, 4> kCga{egaColor(0), egaColor(2), egaColor(4), egaColor(6)};
    return display == Display::kEga ? std::span<const Color>(kEga) : std::span<const Color>(kCga);
}

Surface toRgba(const Surface &picture, Display display) {
    const std::span<const Color> colors = displayColors(display);
    Surface out;
    out.create(picture.w, picture.h, PixelFormat::kRGBA32);
    for (int y = 0; y < picture.h; ++y)
        for (int x = 0; x < picture.w; ++x) {
            const Color color = colors[picture.row(y)[x] % colors.size()];
            uint8_t *pixel = out.row(y) + ptrdiff_t(x) * 4;
            pixel[0] = color.r;
            pixel[1] = color.g;
            pixel[2] = color.b;
            pixel[3] = 255;
        }
    return out;
}

Surface pictureSheet(const std::vector<Surface> &pictures, int across) {
    int w = 0;
    int h = 0;
    for (const Surface &picture : pictures) {
        w = std::max(w, picture.w);
        h = std::max(h, picture.h);
    }
    Surface sheet;
    const int rows = (int(pictures.size()) + across - 1) / across;
    sheet.create(w * across, h * rows, PixelFormat::kCLUT8);
    for (int i = 0; i < int(pictures.size()); ++i)
        draw::blit(sheet, pictures[size_t(i)], i % across * w, i / across * h);
    return sheet;
}

} // namespace reluva::paganitzu
