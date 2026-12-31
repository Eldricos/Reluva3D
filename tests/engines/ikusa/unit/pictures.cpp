// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ikusa's unit tests: Galaxy Angel's pictures and animations.

#include "engines/ikusa/galaxyangel/formats/picture.h"
#include "tests/engines/ikusa/data_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>

using namespace reluva;
using namespace reluva::ikusa::galaxyangel;

namespace {

using Pixel = std::array<uint8_t, 4>;

// A picture 3 by 2 at (10, 20), of one piece 1 by 2 at its right edge.
std::vector<uint8_t> makeStill(const char *tag, uint32_t bits, const std::vector<uint8_t> &pixels) {
    std::vector<uint8_t> out = test::toBytes(tag);
    for (const uint32_t v : {5u, 77u, 10u, 20u, 3u, 2u, 1u})
        test::put32(out, v);
    if (bits) {
        test::put32(out, bits);
        test::put32(out, 0);
    }
    test::put32(out, uint32_t(out.size()) + 4);
    for (const uint32_t v : {2u, 0u, 1u, 2u})
        test::put32(out, v);
    out.insert(out.end(), pixels.begin(), pixels.end());
    return out;
}

Pixel at(const image::Image &image, int x, int y) {
    const uint8_t *p = image.pixel(x, y);
    return {p[0], p[1], p[2], p[3]};
}

void checkStill(const char *tag, uint32_t bits, const std::vector<uint8_t> &pixels, Pixel top, Pixel bottom) {
    const std::vector<uint8_t> data = makeStill(tag, bits, pixels);
    Picture picture;
    CHECK(isPicture(data));
    CHECK(!readPicture(data, picture));
    if (picture.frames.size() != 1)
        return test::fail(std::string("no picture from ") + tag);
    CHECK(picture.id == 77 && picture.flags == 5);
    CHECK(picture.x == 10 && picture.y == 20 && picture.width == 3 && picture.height == 2);
    CHECK(at(picture.frames[0], 2, 0) == top);
    CHECK(at(picture.frames[0], 2, 1) == bottom);
    CHECK(at(picture.frames[0], 0, 0) == (Pixel{0, 0, 0, 0})); // no piece covers it
    CHECK(readPicture({data.begin(), data.end() - 1}, picture));
    CHECK(picture.frames.empty());
}

void testStills() {
    // Rows are padded to four bytes.
    checkStill("T32 ", 0, {1, 2, 3, 4, 5, 6, 7, 8}, {3, 2, 1, 4}, {7, 6, 5, 8});
    checkStill("4444", 0, {0x34, 0xf2, 0, 0, 0x0f, 0x00, 0, 0}, {34, 51, 68, 255}, {0, 0, 255, 0});
    checkStill("1555", 0, {0x00, 0xfc, 0, 0, 0x1f, 0x00, 0, 0}, {255, 0, 0, 255}, {0, 0, 255, 0});
    checkStill("TBM ", 16, {0xe0, 0x07, 0, 0, 0x00, 0xf8, 0, 0}, {0, 255, 0, 255}, {255, 0, 0, 255});
    checkStill("TBM ", 24, {1, 2, 3, 0, 4, 5, 6, 0}, {3, 2, 1, 255}, {6, 5, 4, 255});

    Picture picture;
    CHECK(readPicture(makeStill("TBM ", 8, {0, 0, 0, 0, 0, 0, 0, 0}), picture));
    std::vector<uint8_t> outside = makeStill("T32 ", 0, {1, 2, 3, 4, 5, 6, 7, 8});
    outside[36] = 3; // the piece's x
    CHECK(readPicture(outside, picture));
    CHECK(!isPicture(test::toBytes("RIFF")) && !isPicture({}));
}

void testFrames() {
    const std::vector<uint8_t> first = makeStill("T32 ", 0, {1, 2, 3, 4, 5, 6, 7, 8});
    const std::vector<uint8_t> second = makeStill("4444", 0, {0x34, 0xf2, 0, 0, 0, 0, 0, 0});
    std::vector<uint8_t> data = test::toBytes("TAN ");
    const uint32_t steps = 44 + 8;
    const uint32_t frames = steps + 8 + 3 * 8;
    for (const uint32_t v : {0u, 1u, 2u, 0u, 9u, 10u, 20u, 3u, 2u, steps, frames, frames + uint32_t(first.size())})
        test::put32(data, v);
    for (const uint32_t v : {3u, 0u, 0u, 100u, 1u, 50u, 0u, 25u})
        test::put32(data, v);
    data.insert(data.end(), first.begin(), first.end());
    data.insert(data.end(), second.begin(), second.end());
    Picture picture;
    CHECK(!readPicture(data, picture));
    CHECK(picture.kind == "TAN" && picture.id == 9 && picture.frames.size() == 2 && picture.steps.size() == 3);
    CHECK(picture.steps.size() == 3 && picture.steps[1].frame == 1 && picture.steps[1].milliseconds == 50);
    data[steps + 8] = 2; // a frame it hasn't got
    CHECK(readPicture(data, picture));
}

void testShape() {
    std::vector<uint8_t> data = test::toBytes("PRM ");
    for (const uint32_t v : {0u, 3u, 0x7f102030u, 5u, 4u, 1u, 2u, 4u, 3u, 0u, 0u, 4u, 0u, 0u, 3u, 4u, 3u})
        test::put32(data, v);
    Picture picture;
    CHECK(!readPicture(data, picture));
    CHECK(picture.x == 1 && picture.y == 2 && picture.frames.size() == 1);
    CHECK(!picture.frames.empty() && at(picture.frames[0], 3, 2) == (Pixel{0x10, 0x20, 0x30, 0x7f}));
}

void testAnimation() {
    std::vector<uint8_t> data = test::toBytes("RAT ");
    test::put16(data, 60);
    test::put16(data, 0x1234); // not used
    test::put32(data, 30);
    test::put16(data, 10);
    test::put16(data, 0);
    test::put32(data, 7);
    test::put32(data, 2);
    for (const char *name : {"one.t32", "two.tbm"}) {
        std::vector<uint8_t> field = test::toBytes(name);
        field.push_back(0);
        field.resize(32, 0xcc);
        data.insert(data.end(), field.begin(), field.end());
        const bool second = name[0] == 't';
        for (const int v : {second ? 0 : -1, -1, second ? 8 : 0, -1, 16, 24})
            test::put32(data, uint32_t(v));
    }
    for (const uint32_t object : {0u, 1u}) {
        test::put32(data, object);
        test::put32(data, 1);
        for (const int v : {5, 0x00ffffff, 0, 0, -90, 100, 50, object ? 301 : -1, -4, 6})
            test::put32(data, uint32_t(v));
    }
    Animation animation;
    CHECK(!readAnimation(data, animation));
    CHECK(animation.framesPerSecond == 60 && animation.length == 30 && animation.hold == 10);
    CHECK(animation.last == 29); // none given: the last there is
    if (animation.objects.size() != 2)
        return test::fail("no objects");
    const Animation::Object &object = animation.objects[1];
    CHECK(object.file == "two.tbm" && object.leader == 0 && object.copyOf == -1 && object.loops());
    CHECK(!animation.objects[0].loops() && animation.objects[0].leader == -1);
    CHECK(object.keys.size() == 1 && object.keys[0].turn[2] == -90 && object.keys[0].stretch[1] == 50);
    CHECK(object.keys.size() == 1 && object.keys[0].event == 301 && object.keys[0].x == -4 && object.keys[0].y == 6);
    CHECK(readAnimation({data.begin(), data.end() - 1}, animation));
    CHECK(readAnimation(test::toBytes("TAN "), animation));
}

const test::Suite kSuite("ikusa.unit.pictures",
                         {
                             {"stills", [](const std::filesystem::path &) { testStills(); }},
                             {"frames", [](const std::filesystem::path &) { testFrames(); }},
                             {"shape", [](const std::filesystem::path &) { testShape(); }},
                             {"animation", [](const std::filesystem::path &) { testAnimation(); }},
                         });

} // namespace
