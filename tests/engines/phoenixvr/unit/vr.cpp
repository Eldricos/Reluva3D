// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the pictures' chunks (.vr) and 4X's DCT codec,
// on blocks coded by hand.

#include "engines/phoenixvr/formats/vr.h"

#include "tests/support/test.h"

#include <cstring>
#include <string>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

void put32(std::vector<uint8_t> &out, uint32_t v) {
    for (int i = 0; i < 4; i++)
        out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

void putTag(std::vector<uint8_t> &out, const char *tag) {
    out.insert(out.end(), tag, tag + 4);
}

// One block coded: quality 100, the symbols' counts and codes, the
// coefficients' bits, then the DC values (each byte's bits read highest
// first into the value's lowest).
std::vector<uint8_t> coded(const std::vector<uint8_t> &huffman, uint32_t symbols, const std::vector<uint8_t> &ac,
                           const std::vector<uint8_t> &dc) {
    std::vector<uint8_t> body;
    put32(body, static_cast<uint32_t>(huffman.size()));
    put32(body, symbols);
    body.insert(body.end(), huffman.begin(), huffman.end());
    put32(body, static_cast<uint32_t>(ac.size()));
    body.insert(body.end(), ac.begin(), ac.end());
    put32(body, static_cast<uint32_t>(dc.size()));
    body.insert(body.end(), dc.begin(), dc.end());
    std::vector<uint8_t> out;
    put32(out, 100);
    put32(out, static_cast<uint32_t>(body.size()));
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

image::Image blank(int w, int h) {
    image::Image img;
    img.w = w;
    img.h = h;
    img.rgba.assign(static_cast<size_t>(w) * h * 4, 0);
    return img;
}

// A block of its DC values alone: symbol 0 (the end of a block) three
// times, coded 1, the end of the stream 0. Y 16 is 144 grey; by the
// frames' formulas Cr 10 adds 8 / 5 × 10 to red and takes 4 / 5 × 10 from
// green.
void testFlatBlock() {
    const std::vector<uint8_t> huffman = {0, 0, 3, 0, 0xe0};
    VrFrame frame;
    frame.blocks = {8};
    frame.coded = coded(huffman, 3, {}, {0x08, 0x00, 0x50});
    image::Image img = blank(16, 8);
    CHECK(!applyVrFrame(frame, img, ColourDepth::kTrue));
    const uint8_t *p = img.pixel(8, 0);
    CHECK(p[0] == 160 && p[1] == 136 && p[2] == 144 && p[3] == 255);
    CHECK(std::memcmp(img.pixel(15, 7), p, 4) == 0);
    CHECK(img.pixel(7, 0)[3] == 0);

    // Each a 5-6-5 level, so no error to carry: 20, 34 and 18, shown with
    // their top bits repeated below.
    img = blank(16, 8);
    CHECK(!applyVrFrame(frame, img));
    p = img.pixel(8, 0);
    CHECK(p[0] == 165 && p[1] == 138 && p[2] == 148 && p[3] == 255);
    CHECK(std::memcmp(img.pixel(15, 7), p, 4) == 0);
}

// A flat grey 132 between two levels of red's 5 bits, 128 and 136: the
// dither mixes the two, about half each.
void testFrameDither() {
    VrFrame frame;
    frame.blocks = {0};
    // Y 4: 128 + 4.
    frame.coded = coded({0, 0, 3, 0, 0xe0}, 3, {}, {0x20, 0x00, 0x00});
    image::Image img = blank(8, 8);
    CHECK(!applyVrFrame(frame, img));
    int high = 0;
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 8; x++) {
            const int red = img.pixel(x, y)[0] >> 3;
            CHECK(red == 16 || red == 17);
            high += red == 17;
        }
    }
    CHECK(high > 16 && high < 48);
}

// One coefficient after the DC, the first in the zigzag (a horizontal
// cosine): symbols 1 (00), 0 (1) and the end (01); its bit 1, positive,
// makes the left of the block brighter than the right, every row alike.
void testCoefficient() {
    const std::vector<uint8_t> huffman = {0, 1, 3, 1, 0, 0x3a};
    VrFrame frame;
    frame.blocks = {0};
    frame.coded = coded(huffman, 4, {0x80}, {0x08, 0x00, 0x00});
    image::Image img = blank(8, 8);
    CHECK(!applyVrFrame(frame, img, ColourDepth::kTrue));
    CHECK(img.pixel(0, 0)[0] > img.pixel(7, 0)[0]);
    CHECK(img.pixel(0, 0)[0] == img.pixel(0, 0)[1] && img.pixel(0, 0)[0] == img.pixel(0, 0)[2]);
    for (int y = 1; y < 8; y++)
        CHECK(std::memcmp(img.pixel(0, y), img.pixel(0, 0), 32) == 0);

    // The same bit 0 is -1: the gradient turns round.
    frame.coded = coded(huffman, 4, {0x00}, {0x08, 0x00, 0x00});
    CHECK(!applyVrFrame(frame, img, ColourDepth::kTrue));
    CHECK(img.pixel(0, 0)[0] < img.pixel(7, 0)[0]);
}

void testBadData() {
    VrFrame frame;
    frame.blocks = {0};
    image::Image img = blank(8, 8);
    frame.coded = coded({0, 0, 3, 0, 0xe0}, 4, {}, {0, 0, 0});
    CHECK(applyVrFrame(frame, img)); // fewer symbols than said
    frame.coded = coded({0, 0, 3}, 3, {}, {0, 0, 0});
    CHECK(applyVrFrame(frame, img)); // counts cut short
    frame.coded.resize(10);
    CHECK(applyVrFrame(frame, img));
    frame.coded = coded({0, 0, 3, 0, 0xe0}, 3, {}, {0, 0, 0});
    frame.blocks = {64};
    CHECK(applyVrFrame(frame, img)); // outside the picture
}

void testChunks() {
    std::vector<uint8_t> file;
    putTag(file, "HEAD");
    put32(file, 0);
    putTag(file, "STPC");
    put32(file, 8 + 3);
    file.insert(file.end(), {1, 2, 3});
    std::vector<uint8_t> anim;
    std::string name = "Door";
    name.resize(32);
    anim.insert(anim.end(), name.begin(), name.end());
    put32(anim, 2);
    putTag(anim, "FRAM"); // a frame of its header alone
    put32(anim, 8);
    putTag(anim, "FRAM");
    put32(anim, 12 + 4 + 2);
    put32(anim, 1);
    put32(anim, 640 * 8 + 16);
    anim.insert(anim.end(), {9, 9});
    putTag(file, "ANWP");
    put32(file, static_cast<uint32_t>(8 + anim.size()));
    file.insert(file.end(), anim.begin(), anim.end());

    VrFile vr;
    CHECK(!parseVr(file, vr));
    CHECK(!vr.panorama && vr.coded == std::vector<uint8_t>({1, 2, 3}));
    const VrAnimation *a = vr.animation("DOOR");
    CHECK(a && a->frames.size() == 2);
    if (a && a->frames.size() == 2) {
        CHECK(a->frames[0].blocks.empty());
        CHECK(a->frames[1].blocks == std::vector<uint32_t>({640 * 8 + 16}));
        CHECK(a->frames[1].coded == std::vector<uint8_t>({9, 9}));
    }
    file.pop_back();
    CHECK(parseVr(file, vr));
    CHECK(parseVr({'H', 'E', 'A', 'D', 0, 0, 0, 0}, vr));
}

// A panorama's face from the strip's tiles: top left, top right, bottom right, bottom left.
void testFace() {
    image::Image strip = blank(kPanoramaWidth, kPanoramaHeight);
    for (int t = 0; t < 24; t++)
        strip.pixel(0, t * 256)[0] = static_cast<uint8_t>(t + 1);
    const image::Image face = panoramaFace(strip, 1);
    CHECK(face.w == kFaceSize && face.h == kFaceSize);
    CHECK(face.pixel(0, 0)[0] == 5 && face.pixel(256, 0)[0] == 6);
    CHECK(face.pixel(256, 256)[0] == 7 && face.pixel(0, 256)[0] == 8);
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.vr",
                                        {
                                            {"flat block", [](const std::filesystem::path &) { testFlatBlock(); }},
                                            {"frame dither", [](const std::filesystem::path &) { testFrameDither(); }},
                                            {"coefficient", [](const std::filesystem::path &) { testCoefficient(); }},
                                            {"bad data", [](const std::filesystem::path &) { testBadData(); }},
                                            {"chunks", [](const std::filesystem::path &) { testChunks(); }},
                                            {"face", [](const std::filesystem::path &) { testFace(); }},
                                        });
