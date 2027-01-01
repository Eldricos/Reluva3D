// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The decoder chosen by a film's format (video/frame_decoder.h), and the
// codecs it has itself: Microsoft RLE and uncompressed pictures.
//
//   reluva-tests common.unit.frame_decoder

#include "video/frame_decoder.h"

#include "common/stream.h"
#include "tests/common/three_colour_movie.h"
#include "tests/support/test.h"
#include "video/avi.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

using namespace reluva;

namespace {

using Bytes = std::vector<uint8_t>;

uint32_t rgbAt(const video::FrameDecoder &d, int x, int y) {
    const uint8_t *p = d.surface().row(y) + 4 * x;
    return uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2];
}

video::FrameFormat picture(int width, int height, int bits, uint32_t compression = 0) {
    video::FrameFormat f;
    f.width = width;
    f.height = height;
    f.bits = bits;
    f.compression = compression;
    for (uint32_t i = 0; i < 256; ++i)
        f.palette[i] = i * 0x010101;
    return f;
}

void testRle() {
    const auto d = video::makeWindowsDecoder(picture(6, 3, 8, 1));
    CHECK(d != nullptr);
    if (!d)
        return;
    // The bottom row all 9s; the next three as they are, and one more; the end.
    const Bytes first = {6, 9, 0, 0, 0, 3, 1, 2, 3, 0, 1, 4, 0, 1};
    CHECK(d->decode(first.data(), first.size()));
    CHECK(rgbAt(*d, 0, 2) == 0x090909 && rgbAt(*d, 5, 2) == 0x090909);
    CHECK(rgbAt(*d, 0, 1) == 0x010101 && rgbAt(*d, 2, 1) == 0x030303 && rgbAt(*d, 3, 1) == 0x040404);
    CHECK(rgbAt(*d, 4, 1) == 0 && rgbAt(*d, 0, 0) == 0);
    // Two right and one up, a run past the edge, and the rest kept.
    const Bytes second = {0, 2, 2, 1, 9, 7, 0, 1};
    CHECK(d->decode(second.data(), second.size()));
    CHECK(rgbAt(*d, 1, 1) == 0x020202 && rgbAt(*d, 2, 1) == 0x070707 && rgbAt(*d, 5, 1) == 0x070707);
    CHECK(rgbAt(*d, 0, 0) == 0 && rgbAt(*d, 0, 2) == 0x090909);
    CHECK(d->decode(nullptr, 0) && rgbAt(*d, 2, 1) == 0x070707); // dropped
    CHECK(!d->decode(first.data(), 7));
    CHECK(!d->decode(second.data(), 3));
}

void testUncompressed() {
    // Two rows of one pixel, padded to 4 bytes: the bottom one first.
    const auto rows = [](video::FrameFormat f, const Bytes &data, uint32_t top, uint32_t bottom) {
        const auto d = video::makeWindowsDecoder(f);
        CHECK(d && d->decode(data.data(), data.size()));
        CHECK(d && rgbAt(*d, 0, 0) == top && rgbAt(*d, 0, 1) == bottom);
    };
    rows(picture(1, 2, 8), {5, 0, 0, 0, 6, 0, 0, 0}, 0x060606, 0x050505);
    rows(picture(1, 2, 16), {0x00, 0x7c, 0, 0, 0x1f, 0, 0, 0}, 0x0000ff, 0xff0000);
    rows(picture(1, 2, 24), {1, 2, 3, 0, 4, 5, 6, 0}, 0x060504, 0x030201);
    rows(picture(1, 2, 32), {1, 2, 3, 9, 4, 5, 6, 9}, 0x060504, 0x030201);
    video::FrameFormat masked = picture(1, 2, 16, 3);
    masked.masks = {0xf800, 0x07e0, 0x001f};
    masked.topDown = true;
    rows(masked, {0x00, 0xf8, 0, 0, 0xe0, 0x07, 0, 0}, 0xff0000, 0x00ff00);

    const auto d = video::makeWindowsDecoder(picture(1, 2, 24));
    const Bytes half = {1, 2, 3, 0};
    CHECK(d && !d->decode(half.data(), half.size()) && rgbAt(*d, 0, 1) == 0x030201);
}

void testChoice() {
    using avi::fourcc;
    avi::Decoder film;
    CHECK(film.load(std::make_unique<MemoryReadStream>(test::threeColourMovie())));
    video::FrameFormat f = film.frameFormat();
    CHECK(f.width == 8 && f.height == 4 && f.bits == 16 && f.compression == fourcc("CRAM"));
    Bytes frame;
    CHECK(film.readFrame(1, frame));
    for (const uint32_t code : {fourcc("CRAM"), fourcc("msvc"), 0u}) { // 0: by its handler
        f.compression = code;
        const auto d = video::makeWindowsDecoder(f);
        CHECK(d && d->decode(frame.data(), frame.size()) && rgbAt(*d, 7, 3) == 0x00f800);
    }
    // One block of a single colour, to the bit what Windows' codec gave: LEGO Chess looks for just this grey.
    f.compression = fourcc("CRAM");
    f.width = 4;
    const Bytes grey = {0x12, 0xc2};
    const auto exact = video::makeWindowsDecoder(f);
    CHECK(exact && exact->decode(grey.data(), grey.size()) && rgbAt(*exact, 0, 0) == 0x808090);
    f.handler = fourcc("IV32");
    f.compression = fourcc("IV32");
    CHECK(video::makeWindowsDecoder(f) == nullptr);
    f = picture(0, 4, 24);
    CHECK(video::makeWindowsDecoder(f) == nullptr);
    CHECK(video::makeWindowsDecoder(picture(16, 16, 24, fourcc("IV50"))) != nullptr);
    CHECK(video::makeWindowsDecoder(picture(16, 16, 24, fourcc("cvid"))) != nullptr);
}

const test::Suite kSuite("common.unit.frame_decoder",
                         {{"rle", [](const std::filesystem::path &) { testRle(); }},
                          {"uncompressed", [](const std::filesystem::path &) { testUncompressed(); }},
                          {"choice", [](const std::filesystem::path &) { testChoice(); }}});

} // namespace
