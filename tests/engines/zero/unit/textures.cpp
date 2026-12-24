// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: textures, fonts and texts, on data made here.

#include "engines/zero/formats/texts.h"
#include "engines/zero/formats/textures.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

constexpr uint32_t kDxt1 = tag("DXT1");
constexpr uint32_t kDxt3 = tag("DXT3");

Data level(const Data &body) {
    return chunk(tag("LVL_"), join({chunk(tag("INFO"), u32s({0, uint32_t(body.size())})), chunk(tag("BODY"), body)}));
}

// A format with one mip level a face.
Data format(uint32_t number, int w, int h, int depth, int kind, const std::vector<Data> &faces) {
    Data out = chunk(tag("INFO"), join({u32s({number}), u16s({w, h, depth, 1}), u32s({uint32_t(kind)})}));
    for (const Data &face : faces)
        out = join({out, chunk(tag("FACE"), level(face))});
    return chunk(tag("FMT_"), out);
}

Data texture(const Data &formats) {
    return join({chunk(tag("NAME"), text("wall")), formats});
}

// The pixel at (x, y) of a texture's first level.
uint32_t pixelOf(const Data &data, int x, int y, size_t face = 0, int slice = 0) {
    Texture read;
    Surface out;
    CHECK(!readTexture(as(tag("tex_"), data), read));
    if (read.images.empty() || decodeTexture(read.images[0], face, 0, slice, out))
        return 0xbad;
    return readLE32(out.row(y) + size_t(x) * 4);
}

void testPlainFormats() {
    // As RGBA, red in the lowest byte.
    CHECK(pixelOf(texture(format(21, 1, 1, 1, 1, {{1, 2, 3, 4}})), 0, 0) == 0x04010203u);
    CHECK(pixelOf(texture(format(23, 1, 1, 1, 1, {u16s({0xf800})})), 0, 0) == 0xff0000ffu);
    CHECK(pixelOf(texture(format(25, 1, 1, 1, 1, {u16s({0x001f})})), 0, 0) == 0x00ff0000u);
    CHECK(pixelOf(texture(format(26, 1, 1, 1, 1, {u16s({0x80f0})})), 0, 0) == 0x8800ff00u);
    CHECK(pixelOf(texture(format(50, 2, 1, 1, 1, {{7, 9}})), 1, 0) == 0xff090909u);
    CHECK(pixelOf(texture(format(51, 1, 1, 1, 1, {{5, 6}})), 0, 0) == 0x06050505u);
    // A flat bump map's normal points straight out.
    CHECK(pixelOf(texture(format(60, 1, 1, 1, 1, {{0, 0}})), 0, 0) == 0xffff7f7fu);
}

void testBlocks() {
    // Red and blue, picked 0, 1, 2, 3 along the first row.
    const Data colours = join({u16s({0xf800, 0x001f}), {0xe4, 0, 0, 0}});
    const Data solid = texture(format(kDxt1, 4, 4, 1, 1, {colours}));
    CHECK(pixelOf(solid, 0, 0) == 0xff0000ffu);
    CHECK(pixelOf(solid, 1, 0) == 0xffff0000u);
    CHECK(pixelOf(solid, 2, 0) == 0xff5500aau);
    CHECK(pixelOf(solid, 3, 0) == 0xffaa0055u);
    // The lower colour first: the last pick is see-through.
    const Data cut = texture(format(kDxt1, 4, 4, 1, 1, {join({u16s({0x001f, 0xf800}), {0xe4, 0, 0, 0}})}));
    CHECK(pixelOf(cut, 2, 0) == 0xff7f007fu);
    CHECK(pixelOf(cut, 3, 0) == 0u);
    // DXT3 has its alphas first, and never cuts out.
    const Data alpha = join({{0x80, 0, 0, 0, 0, 0, 0, 0}, u16s({0x001f, 0xf800}), {0xe4, 0, 0, 0}});
    CHECK(pixelOf(texture(format(kDxt3, 4, 4, 1, 1, {alpha})), 0, 0) == 0x00ff0000u);
    CHECK(pixelOf(texture(format(kDxt3, 4, 4, 1, 1, {alpha})), 1, 0) == 0x880000ffu);
}

void testKinds() {
    std::vector<Data> faces;
    for (uint8_t i = 0; i < 6; ++i)
        faces.push_back({i});
    CHECK(pixelOf(texture(format(50, 1, 1, 1, 2, faces)), 0, 0, 4) == 0xff040404u);
    CHECK(pixelOf(texture(format(50, 1, 1, 2, 3, {{8, 9}})), 0, 0, 0, 1) == 0xff090909u);
    CHECK(pixelOf(texture(format(50, 1, 1, 1, 1, {{8}})), 0, 0, 0, 1) == 0xbadu); // one slice only
}

void testBroken() {
    Texture read;
    const Data missing = texture(format(50, 1, 1, 1, 2, {{1}}));
    CHECK(bool(readTexture(as(tag("tex_"), missing), read))); // a cube of one face
    const Data none = texture({});
    CHECK(bool(readTexture(as(tag("tex_"), none), read)));
    CHECK(pixelOf(texture(format(21, 2, 2, 1, 1, {{1, 2, 3, 4}})), 0, 0) == 0xbadu); // cut short
    CHECK(pixelOf(texture(format(99, 1, 1, 1, 1, {{1}})), 0, 0) == 0xbadu);
}

void testBest() {
    Texture read;
    const Data both = texture(join({format(23, 1, 1, 1, 1, {{1, 2}}), format(21, 1, 1, 1, 1, {{1, 2, 3, 4}})}));
    CHECK(!readTexture(as(tag("tex_"), both), read));
    CHECK(read.name == std::string("wall"));
    CHECK(bestImage(read) == &read.images[1]);
    CHECK(formatName(read.images[0].format) == std::string("R5G6B5"));
}

void testTexts() {
    // Two texts, the second padded, then the end.
    const Data body =
        join({u32s({11}), u16s({10, 'H', 0xe9}), u32s({12}), u16s({12, 'a', 0, 0}), u32s({0}), u16s({0})});
    Localization read;
    const Data good = join({chunk(tag("NAME"), text("french")), chunk(tag("BODY"), body)});
    CHECK(!readLocalization(as(tag("Locl"), good), read));
    CHECK(read.language == std::string("french"));
    CHECK(read.texts.size() == 2);
    if (!(read.texts.size() == 2))
        return;
    CHECK(read.texts[0].first == 11u);
    CHECK(read.texts[0].second == std::string("H\xc3\xa9"));
    CHECK(read.texts[1].second == std::string("a"));
    const Data cut =
        join({chunk(tag("NAME"), text("french")), chunk(tag("BODY"), Data(body.begin(), body.begin() + 12))});
    CHECK(bool(readLocalization(as(tag("Locl"), cut), read)));
}

void testFont() {
    const Data page = chunk(tag("tex_"), texture(format(50, 1, 1, 1, 1, {{255}})));
    const auto font = [&](uint8_t onPage) {
        return join({chunk(tag("NAME"), text("small")), chunk(tag("HEAD"), {1, 0, 1, 20, 0, 0}),
                     chunk(tag("FTEX"), join({chunk(tag("NAME"), text("small_0")), page})),
                     chunk(tag("FBOD"), join({u16s({'A'}), {onPage, 9, 1, 8, 2, 18}, floats({0, 0.5f, 0.25f, 1})}))});
    };
    Font read;
    const Data good = font(0);
    CHECK(!readFont(as(tag("font"), good), read));
    CHECK(read.lineHeight == 20);
    const Glyph *a = read.find('A');
    CHECK(a != nullptr);
    if (!(a != nullptr))
        return;
    CHECK(int(a->advance) == 9);
    CHECK(int(a->bottom) == 18);
    CHECK(a->v0 == 0.25f);
    CHECK(!read.find('B'));
    const Data bad = font(1);
    CHECK(bool(readFont(as(tag("font"), bad), read)));
}

const test::Suite kSuite("zero.unit.textures", {
                                                   {"plain formats", [](const auto &) { testPlainFormats(); }},
                                                   {"blocks", [](const auto &) { testBlocks(); }},
                                                   {"kinds", [](const auto &) { testKinds(); }},
                                                   {"broken", [](const auto &) { testBroken(); }},
                                                   {"best", [](const auto &) { testBest(); }},
                                                   {"texts", [](const auto &) { testTexts(); }},
                                                   {"font", [](const auto &) { testFont(); }},
                                               });

} // namespace
