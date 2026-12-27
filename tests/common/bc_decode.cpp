// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The renderer's textures given as they're stored (graphics/gfx3d.h): BC1
// to BC3's blocks decoded (graphics/bc_decode.h), against the values
// Microsoft's documentation of the formats gives for blocks made up here;
// their sizes; and the descriptions createTexture refuses.
//
//   reluva-tests common.unit.bc_decode

#include "graphics/bc_decode.h"

#include "graphics/gfx3d.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <vector>

using namespace reluva;
using gfx::TextureFormat;

namespace {

// Two 565 colours, then each texel's 2-bit code by rows.
std::vector<uint8_t> colorBlock(uint16_t c0, uint16_t c1, const uint8_t codes[16]) {
    std::vector<uint8_t> b = {uint8_t(c0), uint8_t(c0 >> 8), uint8_t(c1), uint8_t(c1 >> 8), 0, 0, 0, 0};
    for (int i = 0; i < 16; ++i)
        b[size_t(4 + i / 4)] |= uint8_t(codes[i] << (2 * (i % 4)));
    return b;
}

constexpr uint16_t kRed = 0xf800;
constexpr uint16_t kBlue = 0x001f;
constexpr uint8_t kCodes[16] = {0, 1, 2, 3, 3, 2, 1, 0, 0, 0, 0, 0, 3, 3, 3, 3};

void testBc1() {
    uint32_t t[16];
    // The first colour greater: the two, then the mixes two thirds and
    // one third of the way, rounded.
    gfx::decodeBlock(TextureFormat::kBc1, colorBlock(kRed, kBlue, kCodes).data(), t);
    CHECK(t[0] == 0xffff0000u && t[1] == 0xff0000ffu);
    CHECK(t[2] == 0xffaa0055u); // 2/3 red (170), 1/3 blue (85)
    CHECK(t[3] == 0xff5500aau);
    CHECK(t[4] == t[3] && t[5] == t[2] && t[7] == t[0] && t[15] == t[3]);
    // No greater: halfway (rounded up), and transparent black, DXT1's
    // one-bit alpha.
    gfx::decodeBlock(TextureFormat::kBc1, colorBlock(kBlue, kRed, kCodes).data(), t);
    CHECK(t[0] == 0xff0000ffu && t[1] == 0xffff0000u);
    CHECK(t[2] == 0xff800080u);
    CHECK(t[3] == 0u && t[12] == 0u);
    // Equal colours are the three-colour kind too.
    gfx::decodeBlock(TextureFormat::kBc1, colorBlock(kRed, kRed, kCodes).data(), t);
    CHECK(t[2] == 0xffff0000u && t[3] == 0u);
    // A channel widened by its top bits again: 565's 10000 is 132, 100000 130.
    gfx::decodeBlock(TextureFormat::kBc1, colorBlock(0x8410, 0, kCodes).data(), t);
    CHECK(t[0] == 0xff848284u);
}

void testBc2() {
    // 4 bits of alpha a texel, low nibble first, times 17; the colours
    // always the four-colour kind.
    std::vector<uint8_t> b;
    for (int i = 0; i < 8; ++i)
        b.push_back(uint8_t(2 * i | (2 * i + 1) << 4));
    const std::vector<uint8_t> colors = colorBlock(kBlue, kRed, kCodes);
    b.insert(b.end(), colors.begin(), colors.end());
    uint32_t t[16];
    gfx::decodeBlock(TextureFormat::kBc2, b.data(), t);
    for (uint32_t i = 0; i < 16; ++i)
        CHECK(t[i] >> 24 == i * 17);
    CHECK((t[2] & 0xffffff) == 0x5500aau); // 2/3 blue: not halfway, though the first is less
    CHECK((t[3] & 0xffffff) == 0xaa0055u);
}

// Two alphas, then 3-bit codes, 48 bits, low first.
std::vector<uint8_t> alphaBlock(uint8_t a0, uint8_t a1, const uint8_t codes[16]) {
    uint64_t bits = 0;
    for (int i = 0; i < 16; ++i)
        bits |= uint64_t(codes[i]) << (3 * i);
    std::vector<uint8_t> b = {a0, a1};
    for (int i = 0; i < 6; ++i)
        b.push_back(uint8_t(bits >> (8 * i)));
    const std::vector<uint8_t> colors = colorBlock(kRed, kBlue, kCodes);
    b.insert(b.end(), colors.begin(), colors.end());
    return b;
}

void testBc3() {
    const uint8_t codes[16] = {0, 1, 2, 3, 4, 5, 6, 7, 7, 6, 5, 4, 3, 2, 1, 0};
    uint32_t t[16];
    // The first greater: six mixes between them, in sevenths, rounded.
    gfx::decodeBlock(TextureFormat::kBc3, alphaBlock(255, 0, codes).data(), t);
    const uint32_t eight[8] = {255, 0, 219, 182, 146, 109, 73, 36};
    for (int i = 0; i < 8; ++i)
        CHECK(t[i] >> 24 == eight[i] && t[15 - i] >> 24 == eight[i]);
    // No greater: four mixes in fifths, then 0 and 255.
    gfx::decodeBlock(TextureFormat::kBc3, alphaBlock(0, 255, codes).data(), t);
    const uint32_t six[8] = {0, 255, 51, 102, 153, 204, 0, 255};
    for (int i = 0; i < 8; ++i)
        CHECK(t[i] >> 24 == six[i]);
    CHECK((t[0] & 0xffffff) == 0xff0000u && (t[2] & 0xffffff) == 0xaa0055u);
}

void testLevels() {
    // 6 x 5: 2 x 2 blocks, the texels past the edge left out, each block
    // a colour of its own (code 0).
    const uint8_t zero[16] = {};
    std::vector<uint8_t> data;
    for (uint16_t c : {kRed, kBlue, uint16_t(0x07e0), uint16_t(0xffff)}) {
        const std::vector<uint8_t> b = colorBlock(c, 0, zero);
        data.insert(data.end(), b.begin(), b.end());
    }
    CHECK(gfx::textureBytes(TextureFormat::kBc1, 6, 5) == data.size());
    std::vector<uint8_t> rgba(6 * 5 * 4);
    gfx::decodeLevel(TextureFormat::kBc1, 6, 5, 1, data.data(), rgba.data());
    auto at = [&](int x, int y) {
        const uint8_t *p = &rgba[size_t(y * 6 + x) * 4];
        return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
    };
    CHECK(at(0, 0) == 0xff0000ffu && at(3, 3) == 0xff0000ffu);
    CHECK(at(4, 0) == 0x0000ffffu && at(5, 3) == 0x0000ffffu);
    CHECK(at(0, 4) == 0x00ff00ffu && at(5, 4) == 0xffffffffu);
    // A volume's slices one after another; RGBA8 is copied.
    std::vector<uint8_t> two(data.begin(), data.begin() + 16);
    std::vector<uint8_t> slices(2 * 2 * 2 * 4);
    gfx::decodeLevel(TextureFormat::kBc1, 2, 2, 2, two.data(), slices.data());
    CHECK(slices[0] == 255 && slices[2] == 0 && slices[16] == 0 && slices[18] == 255);
    const std::vector<uint8_t> px = {1, 2, 3, 4, 5, 6, 7, 8};
    std::vector<uint8_t> copied(8);
    gfx::decodeLevel(TextureFormat::kRgba8, 2, 1, 1, px.data(), copied.data());
    CHECK(copied == px);
}

void testSizes() {
    CHECK(gfx::textureBytes(TextureFormat::kRgba8, 3, 2) == 24);
    CHECK(gfx::textureBytes(TextureFormat::kBc1, 1, 1) == 8);
    CHECK(gfx::textureBytes(TextureFormat::kBc2, 8, 4) == 32);
    CHECK(gfx::textureBytes(TextureFormat::kBc3, 5, 5, 3) == 4 * 16 * 3);
    CHECK(gfx::textureBytes(TextureFormat::kR32Float, 4, 4) == 64);
    CHECK(gfx::textureBytes(TextureFormat::kRgba16Float, 4, 4) == 128);
    CHECK(gfx::levelSize(256, 3) == 32 && gfx::levelSize(4, 5) == 1);
    CHECK(gfx::isCompressed(TextureFormat::kBc2) && !gfx::isCompressed(TextureFormat::kRgba16Float));
}

void testChecks() {
    const uint8_t any[4] = {};
    gfx::TextureDesc d;
    d.width = 8, d.height = 4, d.levels = 4;
    const std::vector<const uint8_t *> four(4, any);
    CHECK(!gfx::checkTexture(d, four));
    CHECK(gfx::checkTexture(d, std::vector<const uint8_t *>(3, any))); // a level short
    CHECK(gfx::checkTexture(d, {any, any, nullptr, any}));
    d.levels = 5; // past 1 x 1
    CHECK(gfx::checkTexture(d, std::vector<const uint8_t *>(5, any)));
    d.levels = 1;
    d.depth = 2; // depth for a 2D texture
    CHECK(gfx::checkTexture(d, {any}));
    d.depth = 1;
    d.width = 0;
    CHECK(gfx::checkTexture(d, {any}));
    d.width = 8;
    d.type = gfx::TextureType::kCube; // not square
    CHECK(gfx::checkTexture(d, std::vector<const uint8_t *>(6, any)));
    d.height = 8;
    CHECK(!gfx::checkTexture(d, std::vector<const uint8_t *>(6, any)));
    CHECK(gfx::checkTexture(d, {any})); // a face, not six
    d.type = gfx::TextureType::kVolume;
    d.depth = 16;
    d.levels = 5; // the depth's chain is longer
    CHECK(!gfx::checkTexture(d, std::vector<const uint8_t *>(5, any)));
}

} // namespace

static const test::Suite kSuite("common.unit.bc_decode",
                                {
                                    {"bc1", [](const std::filesystem::path &) { testBc1(); }},
                                    {"bc2", [](const std::filesystem::path &) { testBc2(); }},
                                    {"bc3", [](const std::filesystem::path &) { testBc3(); }},
                                    {"levels", [](const std::filesystem::path &) { testLevels(); }},
                                    {"sizes", [](const std::filesystem::path &) { testSizes(); }},
                                    {"checks", [](const std::filesystem::path &) { testChecks(); }},
                                });
