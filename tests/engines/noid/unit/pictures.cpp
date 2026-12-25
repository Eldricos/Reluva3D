// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid's pictures, sprites and speaker sounds, on made-up files.

#include "engines/noid/formats/picture.h"
#include "engines/noid/formats/speaker_sounds.h"
#include "tests/engines/noid/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <span>
#include <utility>

using namespace reluva;
using namespace reluva::noid;

namespace {

using Bytes = std::vector<uint8_t>;

Bytes join(std::initializer_list<Bytes> parts) {
    Bytes all;
    for (const Bytes &part : parts)
        all.insert(all.end(), part.begin(), part.end());
    return all;
}

// 10 wide, so that a row's second byte is only part used.
const Bytes kStripes = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6};

void testPictures(const std::filesystem::path &) {
    const Bytes file = join({test::makeNoidPicture(10, kStripes), test::makeNoidPicture(1, {5, 6, 7})});
    std::vector<Picture> out;
    CHECK(!readPictures(file, out) && out.size() == 2);
    CHECK(out[0].w == 10 && out[0].h == 2 && out[0].pixels == kStripes);
    CHECK(out[1].w == 1 && out[1].h == 3 && out[1].at(0, 2) == 7);
    CHECK(!readPictures({}, out) && out.empty());
    const size_t first = test::makeNoidPicture(10, kStripes).size();
    for (size_t size = 1; size < file.size(); ++size)
        CHECK(bool(readPictures(std::span(file).first(size), out)) == (size != first));
    Bytes huge = file;
    huge[1] = 0xff;
    CHECK(readPictures(huge, out).message == "a picture is larger than the screen");
}

void testSprites(const std::filesystem::path &) {
    const Bytes clear = {1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1};
    const Bytes file = join({test::makeNoidPicture(10, kStripes), test::makeNoidMask(10, clear)});
    std::vector<Sprite> out;
    CHECK(!readSprites(file, out) && out.size() == 1);
    CHECK(out[0].picture.pixels == kStripes && out[0].clear == clear);
    CHECK(readSprites(test::makeNoidPicture(10, kStripes), out).message == "a picture has no mask");
    CHECK(readSprites(join({test::makeNoidPicture(10, kStripes), test::makeNoidMask(20, Bytes(40))}), out).message ==
          "a mask isn't its picture's size");
    // Six rows need room for eight, two of a picture's.
    const Bytes tall = test::makeNoidPicture(10, Bytes(60, 3));
    CHECK(readSprites(join({tall, test::makeNoidMask(10, Bytes(40))}), out));
    CHECK(!readSprites(join({tall, test::makeNoidMask(10, Bytes(60, 1))}), out) && out[0].clear == Bytes(60, 1));
}

void testDrawing(const std::filesystem::path &) {
    const Picture picture = {4, 1, {1, 2, 3, 4}};
    Picture screen = Picture::blank(12, 3);
    copyPicture(screen, picture, 7, 1); // as at 4
    CHECK(screen.at(3, 1) == 0 && screen.at(4, 1) == 1 && screen.at(7, 1) == 4 && screen.at(8, 1) == 0);
    // Off each edge: only what's on the screen is drawn.
    for (const auto &[x, y] : {std::pair{-4, 0}, std::pair{12, 0}, std::pair{0, -1}, std::pair{0, 3}})
        copyPicture(screen, picture, x, y);
    CHECK(screen.pixels == (Bytes{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2,
                                  3, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    copyPicture(screen, {4, 3, Bytes(12, 9)}, -8, 0);
    CHECK(screen.at(0, 0) == 0);

    screen.pixels.assign(screen.pixels.size(), 6);
    maskPicture(screen, {4, 1, {15, 0, 2, 0}}, 0, 0);
    CHECK(screen.at(0, 0) == 6 && screen.at(1, 0) == 0 && screen.at(2, 0) == 2);
    addPicture(screen, {4, 1, {1, 5, 0, 3}}, 0, 0);
    CHECK(screen.at(0, 0) == 7 && screen.at(1, 0) == 5 && screen.at(2, 0) == 2 && screen.at(3, 0) == 3);
    // Twice is as it was.
    const Picture inverse = {4, 1, {15, 3, 0, 1}};
    const Picture before = screen;
    invertPicture(screen, inverse, 0, 0);
    CHECK(screen.at(0, 0) == 8 && screen.at(1, 0) == 6 && screen.at(2, 0) == 2 && screen.at(3, 0) == 2);
    invertPicture(screen, inverse, 0, 0);
    CHECK(screen.pixels == before.pixels);
    Sprite sprite;
    sprite.picture = {4, 1, {0, 1, 0, 1}};
    sprite.clear = {1, 0, 0, 1};
    drawSprite(screen, sprite, 8, 2);
    CHECK(screen.at(8, 2) == 6 && screen.at(9, 2) == 1 && screen.at(10, 2) == 0 && screen.at(11, 2) == 6);
}

// How far to the right a column of colour 1 is, or -1.
int columnIn(const Picture &screen) {
    for (int x = 0; x < screen.w; ++x)
        if (screen.at(x, 0) == 1)
            return x;
    return -1;
}

void testSides(const std::filesystem::path &) {
    // A sprite goes to the 4 pixels it's in, but partly off a side, to the 8.
    Sprite sprite;
    sprite.picture = {8, 1, {0, 0, 0, 0, 0, 0, 0, 1}};
    sprite.clear = {1, 1, 1, 1, 1, 1, 1, 0};
    for (const auto &[x, seen] : {std::pair(5, 11), {0, 7}, {-1, -1}, {24, 31}, {28, 31}, {32, -1}}) {
        Picture screen = Picture::blank(32, 1);
        drawSprite(screen, sprite, x, 0);
        CHECK(columnIn(screen) == seen);
    }
}

void testAreas(const std::filesystem::path &) {
    const Picture from{32, 2, Bytes(64, 1)};
    // From a pixel to a width: which are copied, in the first row.
    const auto copied = [&](int x, int w) {
        Picture screen = Picture::blank(32, 2);
        copyArea(screen, from, x, 0, w, 1);
        CHECK(screen.at(0, 1) == 0 && screen.at(31, 1) == 0);
        return std::pair(columnIn(screen), int(std::ranges::count(screen.pixels, 1)));
    };
    CHECK(copied(0, 1) == std::pair(0, 8) && copied(3, 1) == std::pair(0, 8));
    CHECK(copied(4, 1) == std::pair(0, 16) && copied(8, 8) == std::pair(8, 16));
    CHECK(copied(24, 8) == std::pair(24, 8) && copied(31, 1) == std::pair(24, 8));
    CHECK(copied(8, 0) == std::pair(-1, 0));
    Picture screen = Picture::blank(32, 2);
    copyArea(screen, from, -9, -5, 41, 100);
    CHECK(screen.pixels == from.pixels);

    // Cut out from a multiple of 8 on, and blank past the sides.
    for (int x = 0; x < 32; ++x)
        screen.at(x, 1) = uint8_t(x % 16);
    CHECK(cutPicture(screen, 9, 1, 3, 1).pixels == (Bytes{8, 9, 10}));
    CHECK(cutPicture(screen, 30, 1, 10, 2).pixels ==
          (Bytes{8, 9, 10, 11, 12, 13, 14, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
}

void testCga(const std::filesystem::path &) {
    Picture all = {16, 1, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}};
    toCga(all);
    CHECK(all.card == Card::kCga && all.pixels == (Bytes{0, 3, 0, 1, 2, 2, 0, 3, 0, 1, 1, 1, 2, 2, 3, 3}));
    CHECK(colorsOf(Card::kCga).size() == 4 && colorsOf(Card::kEga).size() == 16);
    // Partly off a side, a sprite still goes to the 4 pixels it's in.
    Sprite sprite;
    sprite.picture = {8, 1, {0, 0, 0, 0, 0, 0, 0, 1}, Card::kCga};
    sprite.clear = {1, 1, 1, 1, 1, 1, 1, 0};
    for (const auto &[x, seen] : {std::pair(5, 11), {-1, 3}, {-4, 3}, {24, 31}, {28, -1}}) {
        Picture screen = Picture::blank(32, 1, Card::kCga);
        drawSprite(screen, sprite, x, 0);
        CHECK(columnIn(screen) == seen);
    }
    // Fours are copied, one more if they'd fit, and a row more.
    const Picture from{32, 3, Bytes(96, 1), Card::kCga};
    const auto copied = [&](int x, int w) {
        Picture screen = Picture::blank(32, 3, Card::kCga);
        copyArea(screen, from, x, 1, w, 0); // nothing, not even the row more
        copyArea(screen, from, x, 0, w, 1);
        CHECK(screen.at(0, 2) == 0 && screen.at(31, 2) == 0);
        return std::pair(columnIn(screen), int(std::ranges::count(screen.pixels, 1)));
    };
    CHECK(copied(0, 1) == std::pair(0, 8) && copied(7, 3) == std::pair(4, 8));
    CHECK(copied(8, 8) == std::pair(8, 24) && copied(-5, 9) == std::pair(0, 8) && copied(31, 1) == std::pair(28, 8));
    CHECK(cutPicture({8, 1, {0, 1, 2, 3, 3, 2, 1, 0}, Card::kCga}, 6, 0, 2, 1).pixels == (Bytes{3, 2}));
}

void testSpeakerSounds(const std::filesystem::path &) {
    std::vector<SpeakerSound> out;
    const Bytes file = {2, 0, 0xaa, 0x55, 0, 0, 1, 0, 0xff};
    CHECK(!readSpeakerSounds(file, out) && out == (std::vector<SpeakerSound>{{0xaa, 0x55}, {}, {0xff}}));
    CHECK(readSpeakerSounds(std::span(file).first(8), out) && readSpeakerSounds(std::span(file).first(5), out));
}

} // namespace

static const test::Suite kSuite("noid.unit.pictures", {{"pictures", testPictures},
                                                       {"sprites", testSprites},
                                                       {"drawing", testDrawing},
                                                       {"sides", testSides},
                                                       {"areas", testAreas},
                                                       {"CGA", testCga},
                                                       {"speaker sounds", testSpeakerSounds}});
