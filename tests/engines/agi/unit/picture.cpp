// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: reading the steps that draw a picture.

#include "engines/agi/formats/picture.h"

#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

/** The points of a picture's one step, as x and y in turn; empty if it isn't read whole. */
std::vector<int> pointsOf(const test::Bytes &bytes) {
    Picture picture;
    std::vector<int> out;
    if (parsePicture(bytes, picture) || picture.steps.size() != 1 || picture.size != bytes.size())
        return out;
    for (const PicturePoint &point : picture.steps.front().points) {
        out.push_back(point.x);
        out.push_back(point.y);
    }
    return out;
}

using Points = std::vector<int>;

void testLines() {
    CHECK(pointsOf({0xf6, 1, 2, 3, 4, 5, 6, 0xff}) == Points({1, 2, 3, 4, 5, 6}));
    // An x without its y isn't a point.
    CHECK(pointsOf({0xf6, 1, 2, 3, 0xff}) == Points({1, 2}));
    CHECK(pointsOf({0xf6, 200, 200, 0xff}) == Points({159, 167}));
}

void testSteps() {
    CHECK(pointsOf({0xf4, 10, 20, 30, 40, 50, 0xff}) == Points({10, 20, 10, 30, 40, 30, 40, 50}));
    CHECK(pointsOf({0xf5, 10, 20, 30, 40, 50, 0xff}) == Points({10, 20, 30, 20, 30, 40, 50, 40}));
}

void testShortLines() {
    CHECK(pointsOf({0xf7, 10, 20, 0x12, 0x9b, 0x07, 0xff}) == Points({10, 20, 11, 22, 10, 19, 10, 26}));
    // Past the left edge comes out at the right one.
    CHECK(pointsOf({0xf7, 2, 160, 0xb7, 0xff}) == Points({2, 160, 159, 167}));
}

void testColours() {
    const test::Bytes bytes = {0xf0, 4, 0xf1, 0xf2, 12, 0xf3, 0xff};
    Picture picture;
    CHECK(!parsePicture(bytes, picture));
    CHECK(picture.steps.size() == 4);
    if (picture.steps.size() != 4)
        return;
    CHECK(picture.steps[0].op == PictureOp::kColour && picture.steps[0].value == 4);
    CHECK(picture.steps[1].op == PictureOp::kNoColour);
    CHECK(picture.steps[2].op == PictureOp::kPriority && picture.steps[2].value == 12);
    CHECK(picture.steps[3].op == PictureOp::kNoPriority);
}

void testPens() {
    // A pen without a texture, then one with: each of its marks has a byte more.
    const test::Bytes bytes = {0xf9, 0x12, 0xfa, 1, 2, 3, 4, 0xf9, 0x25, 0xfa, 90, 1, 2, 92, 3, 4, 0xff};
    Picture picture;
    CHECK(!parsePicture(bytes, picture));
    CHECK(picture.steps.size() == 4);
    if (picture.steps.size() != 4)
        return;
    CHECK(picture.steps[1].points.size() == 2 && picture.steps[1].textures.empty());
    CHECK(picture.steps[2].value == 0x25);
    CHECK(picture.steps[3].points.size() == 2 && picture.steps[3].points[1].x == 3);
    CHECK(picture.steps[3].textures == test::Bytes({90, 92}));
}

void testPassedOver() {
    // Data no step takes, and bytes that are no step's.
    CHECK(pointsOf({9, 0xfb, 9, 0xfe, 0xf8, 1, 2, 0xff}) == Points({1, 2}));
}

void testDamaged() {
    const test::Bytes whole = {0xf0, 1, 0xf6, 1, 2, 3, 4, 0xf7, 1, 2, 0x11, 0xf4, 1, 2, 3, 0xff};
    Picture picture;
    CHECK(!parsePicture(whole, picture));
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(parsePicture(std::span(whole).first(size), picture));
}

} // namespace

static const reluva::test::Suite
    kSuite("agi.unit.picture", {
                                   {"lines", [](const std::filesystem::path &) { testLines(); }},
                                   {"steps", [](const std::filesystem::path &) { testSteps(); }},
                                   {"short lines", [](const std::filesystem::path &) { testShortLines(); }},
                                   {"colours and priorities", [](const std::filesystem::path &) { testColours(); }},
                                   {"pens", [](const std::filesystem::path &) { testPens(); }},
                                   {"passed over", [](const std::filesystem::path &) { testPassedOver(); }},
                                   {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                               });
