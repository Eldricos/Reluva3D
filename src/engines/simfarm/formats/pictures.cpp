// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simfarm/formats/pictures.h"

#include "common/bytes.h"
#include "common/ne.h"
#include "image/bmp.h"

#include <algorithm>
#include <array>

namespace reluva::simfarm {

namespace {

constexpr std::array<Color, 16> kColors = {{{0, 0, 0},
                                            {128, 0, 0},
                                            {0, 128, 0},
                                            {128, 128, 0},
                                            {0, 0, 128},
                                            {128, 0, 128},
                                            {0, 128, 128},
                                            {192, 192, 192},
                                            {128, 128, 128},
                                            {255, 0, 0},
                                            {0, 255, 0},
                                            {255, 255, 0},
                                            {0, 0, 255},
                                            {255, 0, 255},
                                            {0, 255, 255},
                                            {255, 255, 255}}};
constexpr size_t kTileBytes = kTile * kTile / 2;

} // namespace

image::Image toImage(const Picture &picture) {
    image::Image out{picture.w, picture.h, {}};
    out.rgba.reserve(picture.dots.size() * 4);
    for (const uint8_t dot : picture.dots) {
        const Color c = kColors[dot & 15];
        out.rgba.insert(out.rgba.end(), {c.r, c.g, c.b, 255});
    }
    return out;
}

Picture readPlanes(std::span<const uint8_t> data, int w, int h) {
    Picture out(w, h);
    const size_t plane = out.dots.size() / 8;
    for (size_t i = 0; i < out.dots.size(); ++i)
        for (size_t p = 0; p < 4; ++p)
            if (const size_t at = p * plane + i / 8; at < data.size())
                out.dots[i] |= uint8_t((data[at] >> (7 - i % 8) & 1) << p);
    return out;
}

Picture readTiles(std::span<const uint8_t> data, int across) {
    const int count = int(data.size() / kTileBytes);
    Picture out(across * kTile, (count + across - 1) / across * kTile);
    for (int i = 0; i < count; ++i) {
        const Picture tile = readPlanes(data.subspan(size_t(i) * kTileBytes, kTileBytes), kTile, kTile);
        for (int y = 0; y < kTile; ++y)
            for (int x = 0; x < kTile; ++x)
                out.dot(i % across * kTile + x, i / across * kTile + y) = tile.dot(x, y);
    }
    return out;
}

Error readPictures(std::span<const uint8_t> file, std::vector<Picture> &out) {
    constexpr size_t kHeader = 20;
    constexpr int kWidth = 112;
    out.clear();
    if (file.size() < kHeader)
        return Error::fail("isn't a file of pictures");
    const int count = readLE16(&file[18]);
    size_t at = kHeader;
    for (int i = 0; i < count; ++i) {
        if (file.size() - at < 2 || file.size() - at - 2 < readLE16(&file[at]))
            return Error::fail("the pictures are cut short");
        const auto dots = file.subspan(at + 2, readLE16(&file[at]));
        at += 2 + dots.size();
        // Two dots to a byte, the left one the higher four bits.
        Picture picture(kWidth, int(dots.size() * 2 / kWidth));
        for (size_t k = 0; k < picture.dots.size(); ++k)
            picture.dots[k] = k % 2 ? dots[k / 2] & 15 : dots[k / 2] >> 4;
        out.push_back(std::move(picture));
    }
    return Error::success();
}

Error readProgramPictures(const std::vector<uint8_t> &program, std::vector<ProgramPicture> &out) {
    out.clear();
    NeImage image;
    if (Error err = parseNe(program, image))
        return err;
    for (const NeImage::Resource &resource : image.resources) {
        image::Bitmap bitmap;
        if (!resource.type.is(kResourceBitmap) ||
            image::decodeDib(program.data() + resource.offset, resource.size, bitmap) || !bitmap.indexed() ||
            bitmap.paletteColors > int(kColors.size()))
            continue;
        ProgramPicture found{resource.id.name.empty() ? std::to_string(resource.id.number) : resource.id.name,
                             Picture(bitmap.surface.w, bitmap.surface.h)};
        // Each has the 16 colours in an order of its own.
        std::array<uint8_t, 256> as{};
        for (int i = 0; i < bitmap.paletteColors; ++i) {
            const uint8_t *c = bitmap.palette.data() + size_t(i) * 3;
            const auto known = std::ranges::find_if(
                kColors, [&](const Color &k) { return k.r == c[0] && k.g == c[1] && k.b == c[2]; });
            as[size_t(i)] = known == kColors.end() ? uint8_t(i) : uint8_t(known - kColors.begin());
        }
        for (int y = 0; y < bitmap.surface.h; ++y)
            for (int x = 0; x < bitmap.surface.w; ++x)
                found.picture.dot(x, y) = as[bitmap.surface.row(y)[x]];
        out.push_back(std::move(found));
    }
    return Error::success();
}

} // namespace reluva::simfarm
