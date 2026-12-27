// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DDS files (docs/common/graphics/dds.md), written here: pictures, cubes and
// volumes, compressed and not, with their mipmaps, also as the renderer's
// textures; and damaged ones.
//
//   reluva-tests common.unit.dds

#include "image/dds.h"

#include "image/dxt.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <utility>
#include <vector>

using namespace reluva;
namespace dds = reluva::image::dds;

namespace {

dds::PixelFormat argb(bool alpha) {
    dds::PixelFormat f;
    f.flags = dds::PixelFormat::kRgb | (alpha ? dds::PixelFormat::kAlphaPixels : 0u);
    f.bits = 32, f.r = 0xff0000, f.g = 0xff00, f.b = 0xff, f.a = alpha ? 0xff000000u : 0;
    return f;
}

dds::PixelFormat fourCC(uint32_t code) {
    dds::PixelFormat f;
    f.flags = dds::PixelFormat::kFourCC;
    f.fourCC = code;
    return f;
}

void put32(std::vector<uint8_t> &to, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        to.push_back(uint8_t(v >> (8 * i)));
}

// A DXT1 block of one colour (565), every pixel code 0.
void solidDxt1(std::vector<uint8_t> &to, uint16_t color) {
    to.insert(to.end(), {uint8_t(color), uint8_t(color >> 8), 0, 0, 0, 0, 0, 0});
}

// A DXT5 block of one colour (565) and alpha.
void solidDxt5(std::vector<uint8_t> &to, uint16_t color, uint8_t alpha) {
    to.insert(to.end(), {alpha, alpha, 0, 0, 0, 0, 0, 0});
    solidDxt1(to, color);
}

uint32_t rgbaAt(const std::vector<uint8_t> &rgba, size_t pixel) {
    const uint8_t *p = &rgba[pixel * 4];
    return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}

void testPictures() {
    // 4 x 2 with its two mipmaps: 2 x 1, then 1 x 1.
    dds::Texture t;
    t.width = 4, t.height = 2, t.levels = 3, t.format = argb(true);
    std::vector<uint8_t> pixels;
    for (uint32_t i = 0; i < 8 + 2 + 1; ++i)
        put32(pixels, 0x80000000u | i << 16 | 0x00ff00);
    const std::vector<uint8_t> file = dds::write(t, pixels);
    CHECK(dds::isDds(file));
    dds::Texture read;
    CHECK(!dds::read(file, read));
    CHECK(read.kind == dds::Kind::k2d && read.width == 4 && read.height == 2 && read.levels == 3);
    CHECK(read.faces() == 1 && read.at(0, 1).width == 2 && read.at(0, 1).height == 1);
    CHECK(read.at(0, 2).offset == 128 + 32 + 8 && read.at(0, 2).size == 4);
    std::vector<uint8_t> rgba;
    CHECK(!dds::decode(file, read, 0, 0, rgba) && rgba.size() == 32);
    CHECK(rgbaAt(rgba, 5) == 0x05ff0080u);
    CHECK(!dds::decode(file, read, 0, 2, rgba) && rgba.size() == 4 && rgbaAt(rgba, 0) == 0x0aff0080u);
    CHECK(dds::decode(file, read, 0, 3, rgba) && dds::decode(file, read, 1, 0, rgba));

    // X8R8G8B8 is opaque whatever its fourth byte; 565 is scaled to 255.
    t.levels = 1, t.format = argb(false);
    pixels.clear();
    for (int i = 0; i < 8; ++i)
        put32(pixels, 0x12345678);
    CHECK(!dds::read(dds::write(t, pixels), read));
    CHECK(!dds::decode(dds::write(t, pixels), read, 0, 0, rgba) && rgbaAt(rgba, 7) == 0x345678ffu);
    dds::PixelFormat f565;
    f565.flags = dds::PixelFormat::kRgb, f565.bits = 16, f565.r = 0xf800, f565.g = 0x07e0, f565.b = 0x001f;
    t.width = 1, t.height = 1, t.format = f565;
    std::vector<uint8_t> file565 = dds::write(t, {0x10, 0xf8}); // red full, green 0, blue 16 of 31
    CHECK(!dds::read(file565, read) && !dds::decode(file565, read, 0, 0, rgba) && rgbaAt(rgba, 0) == 0xff0084ffu);
    // Luminance with alpha, and alpha alone.
    dds::PixelFormat la;
    la.flags = dds::PixelFormat::kLuminance | dds::PixelFormat::kAlphaPixels, la.bits = 16, la.r = 0xff, la.a = 0xff00;
    t.format = la;
    const std::vector<uint8_t> fileLa = dds::write(t, {0x40, 0x80});
    CHECK(!dds::read(fileLa, read) && !dds::decode(fileLa, read, 0, 0, rgba) && rgbaAt(rgba, 0) == 0x40404080u);
    dds::PixelFormat a8;
    a8.flags = dds::PixelFormat::kAlpha, a8.bits = 8, a8.a = 0xff;
    t.format = a8;
    const std::vector<uint8_t> fileA = dds::write(t, {0x33});
    CHECK(!dds::read(fileA, read) && !dds::decode(fileA, read, 0, 0, rgba) && rgbaAt(rgba, 0) == 0x00000033u);
}

void testCompressed() {
    // DXT1, 6 x 6: 2 x 2 blocks, then 3 x 3 and 1 x 1, a block each.
    dds::Texture t;
    t.width = 6, t.height = 6, t.levels = 3, t.format = fourCC(image::kDxt1);
    std::vector<uint8_t> blocks;
    for (const uint16_t c : {0xf800, 0x07e0, 0x001f, 0xffff, 0xf800, 0x07e0})
        solidDxt1(blocks, c);
    const std::vector<uint8_t> file = dds::write(t, blocks);
    dds::Texture read;
    CHECK(!dds::read(file, read) && read.format.compressed() && read.at(0, 0).size == 32);
    CHECK(read.at(0, 1).size == 8 && read.at(0, 2).offset == 128 + 40);
    std::vector<uint8_t> rgba;
    CHECK(!dds::decode(file, read, 0, 0, rgba) && rgba.size() == 6 * 6 * 4);
    CHECK(rgbaAt(rgba, 0) == 0xff0000ffu && rgbaAt(rgba, 5) == 0x00ff00ffu);
    CHECK(rgbaAt(rgba, 4 * 6) == 0x0000ffffu && rgbaAt(rgba, 5 * 6 + 5) == 0xffffffffu);
    CHECK(!dds::decode(file, read, 0, 2, rgba) && rgba.size() == 4 && rgbaAt(rgba, 0) == 0x00ff00ffu);

    // A cube of DXT5, its six faces of a block each, told apart by alpha.
    t.kind = dds::Kind::kCube, t.width = 4, t.height = 4, t.levels = 1, t.faceMask = 0x3f;
    t.format = fourCC(image::kDxt5);
    blocks.clear();
    for (uint8_t face = 0; face < 6; ++face)
        solidDxt5(blocks, 0xffff, uint8_t(face * 40));
    const std::vector<uint8_t> cube = dds::write(t, blocks);
    CHECK(!dds::read(cube, read) && read.kind == dds::Kind::kCube && read.faces() == 6);
    CHECK(!dds::decode(cube, read, 4, 0, rgba) && rgbaAt(rgba, 15) == 0xffffffa0u);
    // A cube of only some faces holds those, in their order.
    t.faceMask = 0x05; // +X and +Y
    blocks.resize(32);
    CHECK(!dds::read(dds::write(t, blocks), read) && read.faces() == 2 && read.faceMask == 5);
    CHECK(!dds::decode(dds::write(t, blocks), read, 1, 0, rgba) && rgbaAt(rgba, 0) == 0xffffff28u);

    // DXT3's alpha by 4 bits.
    t.kind = dds::Kind::k2d, t.faceMask = 0, t.format = fourCC(image::kDxt3);
    blocks.assign(8, 0x77);
    solidDxt1(blocks, 0x001f);
    CHECK(!dds::read(dds::write(t, blocks), read));
    CHECK(!dds::decode(dds::write(t, blocks), read, 0, 0, rgba) && rgbaAt(rgba, 3) == 0x0000ff77u);
}

void testVolumes() {
    // 4 x 4 x 4 with mipmaps 2 x 2 x 2 and 1 x 1 x 1; each slice its own red.
    dds::Texture t;
    t.kind = dds::Kind::kVolume, t.width = 4, t.height = 4, t.depth = 4, t.levels = 3, t.format = argb(true);
    std::vector<uint8_t> pixels;
    for (uint32_t d = 4, slice = 0; d >= 1; d /= 2)
        for (uint32_t z = 0; z < d; ++z, ++slice)
            for (uint32_t i = 0; i < d * d; ++i)
                put32(pixels, 0xff000000u | slice << 16);
    const std::vector<uint8_t> file = dds::write(t, pixels);
    dds::Texture read;
    CHECK(!dds::read(file, read) && read.kind == dds::Kind::kVolume && read.depth == 4 && read.levels == 3);
    CHECK(read.at(0, 1).depth == 2 && read.at(0, 1).size == 32 && read.at(0, 2).depth == 1);
    std::vector<uint8_t> rgba;
    CHECK(!dds::decode(file, read, 0, 0, rgba) && rgba.size() == 4 * 4 * 4 * 4);
    CHECK(rgbaAt(rgba, 16 * 3 + 5) == 0x030000ffu);
    CHECK(!dds::decode(file, read, 0, 1, rgba) && rgbaAt(rgba, 4) == 0x050000ffu);
    CHECK(!dds::decode(file, read, 0, 2, rgba) && rgbaAt(rgba, 0) == 0x060000ffu);
}

// Files as the renderer takes them (dds::toTexture): blocks as stored,
// the rest decoded, a cube's missing faces filled.
void testTextures() {
    dds::Texture t;
    t.width = 8, t.height = 4, t.levels = 4, t.format = fourCC(image::kDxt1);
    std::vector<uint8_t> blocks;
    for (const uint16_t c : {0xf800, 0x07e0, 0x001f, 0xffff, 0x0001})
        solidDxt1(blocks, c);
    std::vector<uint8_t> file = dds::write(t, blocks);
    dds::Texture read;
    dds::TextureData data;
    CHECK(!dds::read(file, read) && !dds::toTexture(file, read, data));
    CHECK(data.desc.type == gfx::TextureType::k2D && data.desc.format == gfx::TextureFormat::kBc1);
    CHECK(data.desc.width == 8 && data.desc.height == 4 && data.desc.depth == 1 && data.desc.levels == 4);
    CHECK(data.desc.u == gfx::Address::kWrap && data.desc.sampling.nearest == false);
    CHECK(data.levels.size() == 4 && data.levels[0].size() == 16 && data.levels[3].size() == 8);
    CHECK(data.levels[0] == std::vector<uint8_t>(blocks.begin(), blocks.begin() + 16));
    CHECK(data.levels[3] == std::vector<uint8_t>(blocks.begin() + 32, blocks.end()));
    CHECK(data.pointers().size() == 4 && data.pointers()[2] == data.levels[2].data());
    // DXT3 and DXT5 as BC2 and BC3, and the DXT2 and DXT4 read as them.
    for (const auto &[code, want] :
         {std::pair{image::kDxt2, gfx::TextureFormat::kBc2}, std::pair{image::kDxt3, gfx::TextureFormat::kBc2},
          std::pair{image::kDxt4, gfx::TextureFormat::kBc3}, std::pair{image::kDxt5, gfx::TextureFormat::kBc3}}) {
        t.width = 4, t.height = 4, t.levels = 1, t.format = fourCC(code);
        file = dds::write(t, std::vector<uint8_t>(16, 0x11));
        CHECK(!dds::read(file, read) && !dds::toTexture(file, read, data) && data.desc.format == want);
    }

    // X8R8G8B8 decoded to RGBA8, opaque.
    t.width = 2, t.height = 1, t.format = argb(false);
    std::vector<uint8_t> pixels;
    put32(pixels, 0x00102030);
    put32(pixels, 0x7f405060);
    file = dds::write(t, pixels);
    CHECK(!dds::read(file, read) && !dds::toTexture(file, read, data));
    CHECK(data.desc.format == gfx::TextureFormat::kRgba8 && data.levels.size() == 1);
    CHECK(data.levels[0] == (std::vector<uint8_t>{0x10, 0x20, 0x30, 255, 0x40, 0x50, 0x60, 255}));

    // A cube of +X and -Y: six faces, the four it hasn't zero.
    t.kind = dds::Kind::kCube, t.width = 4, t.height = 4, t.faceMask = 0x09, t.format = fourCC(image::kDxt5);
    blocks.clear();
    solidDxt5(blocks, 0xf800, 10);
    solidDxt5(blocks, 0x001f, 20);
    file = dds::write(t, blocks);
    CHECK(!dds::read(file, read) && !dds::toTexture(file, read, data));
    CHECK(data.desc.type == gfx::TextureType::kCube && data.levels.size() == 6);
    CHECK(data.levels[0] == std::vector<uint8_t>(blocks.begin(), blocks.begin() + 16));
    CHECK(data.levels[3] == std::vector<uint8_t>(blocks.begin() + 16, blocks.end()));
    CHECK(data.levels[1] == std::vector<uint8_t>(16, 0) && data.levels[5] == std::vector<uint8_t>(16, 0));

    // A volume of A8R8G8B8 with its levels, slices one after another.
    t = dds::Texture();
    t.kind = dds::Kind::kVolume, t.width = 2, t.height = 2, t.depth = 2, t.levels = 2, t.format = argb(true);
    pixels.clear();
    for (uint32_t i = 0; i < 8 + 1; ++i)
        put32(pixels, 0x80000000u | i);
    file = dds::write(t, pixels);
    CHECK(!dds::read(file, read) && !dds::toTexture(file, read, data));
    CHECK(data.desc.type == gfx::TextureType::kVolume && data.desc.depth == 2 && data.desc.levels == 2);
    CHECK(data.levels.size() == 2 && data.levels[0].size() == 32 && data.levels[1].size() == 4);
    CHECK(data.levels[0][7 * 4 + 2] == 7 && data.levels[0][7 * 4 + 3] == 0x80 && data.levels[1][2] == 8);

    // Cut short of its pictures after reading: refused, as decode() is.
    file = dds::write(t, pixels);
    CHECK(!dds::read(file, read));
    file.resize(file.size() - 4);
    CHECK(dds::toTexture(file, read, data));
}

void testRefused() {
    dds::Texture t;
    t.width = 4, t.height = 4, t.format = argb(true);
    std::vector<uint8_t> pixels(64, 1);
    std::vector<uint8_t> file = dds::write(t, pixels);
    dds::Texture read;
    CHECK(!dds::read(file, read));
    file.pop_back();
    CHECK(dds::read(file, read)); // cut short
    CHECK(dds::read(std::vector<uint8_t>(file.begin(), file.begin() + 100), read));
    t.levels = 4; // a 4 x 4 has three
    CHECK(dds::read(dds::write(t, std::vector<uint8_t>(200)), read));
    t.levels = 1;
    t.format = fourCC(0x30315844); // DX10
    CHECK(dds::read(dds::write(t, pixels), read));
    t.format = fourCC(0x31495441); // ATI1, which Direct3D 9's DDS readers didn't know
    CHECK(dds::read(dds::write(t, pixels), read));
    t.format = argb(true);
    t.format.bits = 12;
    CHECK(dds::read(dds::write(t, pixels), read));
    t.width = 0;
    t.format = argb(true);
    CHECK(dds::read(dds::write(t, pixels), read));
    CHECK(dds::read(std::vector<uint8_t>{'D', 'D', 'S', ' '}, read) && !dds::isDds({'D', 'D', 'S', ' '}));

    // Damaged files are refused or read, never past their end.
    t.width = 8, t.height = 8, t.levels = 4, t.kind = dds::Kind::kVolume, t.depth = 2;
    const std::vector<uint8_t> good = dds::write(t, std::vector<uint8_t>(8 * 8 * 2 * 4 + 4 * 4 * 4 + 2 * 2 * 4 + 4));
    CHECK(!dds::read(good, read));
    test::eachDamaged(good, 3000, [&](const std::vector<uint8_t> &damaged) {
        dds::Texture any;
        std::vector<uint8_t> rgba;
        if (!dds::read(damaged, any))
            for (uint32_t face = 0; face < any.faces(); ++face)
                for (uint32_t level = 0; level < any.levels; ++level)
                    CHECK(!dds::decode(damaged, any, face, level, rgba));
    });
}

} // namespace

static const test::Suite kSuite("common.unit.dds",
                                {
                                    {"pictures", [](const std::filesystem::path &) { testPictures(); }},
                                    {"compressed", [](const std::filesystem::path &) { testCompressed(); }},
                                    {"volumes", [](const std::filesystem::path &) { testVolumes(); }},
                                    {"textures", [](const std::filesystem::path &) { testTextures(); }},
                                    {"refused", [](const std::filesystem::path &) { testRefused(); }},
                                });
