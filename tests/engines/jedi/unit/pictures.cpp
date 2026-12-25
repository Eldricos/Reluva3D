// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's pictures: textures, sprites, the cut scenes' pictures,
// fonts and palettes; and its sounds.

#include "engines/jedi/formats/bitmap.h"
#include "engines/jedi/formats/delta.h"
#include "engines/jedi/formats/font.h"
#include "engines/jedi/formats/palettes.h"
#include "engines/jedi/formats/sound.h"
#include "engines/jedi/formats/sprite.h"
#include "tests/engines/jedi/fixtures.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <string>
#include <utility>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

/** Checks that `parse` takes a file whole, refuses it cut short anywhere, and comes to no harm on damaged ones. */
template<typename Out>
void checkCutShort(Error (*parse)(const Bytes &, Out &), const Bytes &whole) {
    Out out;
    CHECK(!parse(whole, out));
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(parse(Bytes(whole.begin(), whole.begin() + std::ptrdiff_t(size)), out));
    eachDamaged(whole, 500, [&](const Bytes &data) { (void)parse(data, out); });
}

/** A picture's rows from the top, each pixel a digit. */
std::string rows(const Picture &picture) {
    std::string out;
    for (int y = 0; y < picture.h; ++y) {
        for (int x = 0; x < picture.w; ++x)
            out += char('0' + picture.at(x, y));
        out += y + 1 < picture.h ? "/" : "";
    }
    return out;
}

/** A .bm's 32 bytes of header. */
Bytes bitmapHeader(int w, int h, int parts, int flags, int packing, size_t size) {
    Bytes out = bytesOf("BM \x1e");
    put16(out, {w, h, parts == 0 ? w : -2, parts == 0 ? h : parts});
    out.insert(out.end(), {uint8_t(flags), 0});
    put16(out, {packing});
    put32(out, {size});
    out.resize(32);
    return out;
}

void testBitmap(const std::filesystem::path &) {
    // Two columns of three, each from the bottom up.
    Bytes file = bitmapHeader(2, 3, 0, 0x3e, 0, 6);
    put(file, {1, 2, 3, 4, 5, 6});
    Bitmap bitmap;
    CHECK(!parseBitmap(file, bitmap));
    CHECK(bitmap.parts.size() == 1 && bitmap.parts[0].seeThrough() && rows(bitmap.parts[0].picture) == "36/25/14");
    checkCutShort(parseBitmap, file);
    file[12] = 0x36;
    CHECK(!parseBitmap(file, bitmap) && !bitmap.parts[0].seeThrough());

    // One by one is a picture; one by more is a file of several.
    Bytes dot = bitmapHeader(1, 1, 0, 0x36, 0, 1);
    dot.push_back(7);
    CHECK(!parseBitmap(dot, bitmap) && rows(bitmap.parts[0].picture) == "7");
}

void testPackedBitmap(const std::filesystem::path &) {
    // The second column comes first, its offsets counted from the header's end.
    const auto packed = [](int packing, const Bytes &second, const Bytes &first) {
        Bytes file = bitmapHeader(2, 5, 0, 0x36, packing, first.size() + second.size());
        put(file, second);
        put(file, first);
        put32(file, {second.size(), 0});
        return file;
    };
    const Bytes runs = packed(1, {5, 1, 2, 3, 4, 5}, {0x83, 9, 2, 6, 7});
    Bitmap bitmap;
    CHECK(!parseBitmap(runs, bitmap) && rows(bitmap.parts[0].picture) == "75/64/93/92/91");
    checkCutShort(parseBitmap, runs);
    const Bytes seeThrough = packed(2, {5, 1, 2, 3, 4, 5}, {0x83, 2, 6, 7});
    CHECK(!parseBitmap(seeThrough, bitmap) && rows(bitmap.parts[0].picture) == "75/64/03/02/01");
    checkCutShort(parseBitmap, seeThrough);

    CHECK(parseBitmap(packed(3, {5, 1, 2, 3, 4, 5}, {0x85, 1}), bitmap));
    // A run past the column's end, and one of nothing.
    CHECK(parseBitmap(packed(1, {5, 1, 2, 3, 4, 5}, {0x86, 1}), bitmap));
    CHECK(parseBitmap(packed(1, {5, 1, 2, 3, 4, 5}, {0, 0x85, 1}), bitmap));
}

void testSeveralPictures(const std::filesystem::path &) {
    Bytes parts;
    for (const int color : {3, 4}) {
        put16(parts, {1, 2, 1, 2});
        put32(parts, {2});
        parts.resize(parts.size() + 12);
        parts.insert(parts.end(), {0x3e, 0, 0, 0, uint8_t(color), 5});
    }
    Bytes file = bitmapHeader(1, int(2 + 8 + parts.size()), 2, 0x36, 0, 0);
    file.insert(file.end(), {9, 2});
    put32(file, {8, 8 + 30});
    put(file, parts);
    Bitmap bitmap;
    CHECK(!parseBitmap(file, bitmap));
    CHECK(bitmap.rate == 9 && bitmap.parts.size() == 2);
    CHECK(bitmap.parts.size() == 2 && bitmap.parts[1].seeThrough() && rows(bitmap.parts[1].picture) == "5/4");
    checkCutShort(parseBitmap, file);
}

/** A sprite's picture: 24 bytes of header and its pixels. */
Bytes cell(int w, int h, bool packed, const Bytes &pixels) {
    Bytes out;
    put32(out, {size_t(w), size_t(h), packed, packed ? pixels.size() : 0, 0, 0});
    put(out, pixels);
    return out;
}

void testStillSprite(const std::filesystem::path &) {
    Bytes file;
    put32(file, {size_t(-1), size_t(-2), 1, 32, 0, 0, 0, 0});
    Bytes packed = file;
    put(file, cell(2, 2, false, {1, 2, 3, 4}));
    StillSprite still;
    CHECK(!parseStillSprite(file, still));
    CHECK(still.frame.x == -1 && still.frame.y == -2 && still.frame.flipped && rows(still.cell) == "24/13");
    checkCutShort(parseStillSprite, file);

    // Columns' offsets count from the picture's start.
    put(packed, cell(2, 3, true, {32, 0, 0, 0, 34, 0, 0, 0, 0x82, 1, 7, 0x83}));
    packed[32 + 24] = 32;
    packed[32 + 28] = 35;
    CHECK(!parseStillSprite(packed, still) && rows(still.cell) == "70/00/00");
    checkCutShort(parseStillSprite, packed);

    file[32 + 3] = 0x7f; // a picture far too wide
    CHECK(parseStillSprite(file, still));
}

/**
 * A sprite of two actions: the first seen from the front in two frames, and
 * from every other side in the first of them; the second in that one too.
 */
Bytes makeSprite() {
    constexpr size_t kActions = 160;
    constexpr size_t kSequences = kActions + 2 * 156;
    constexpr size_t kFrames = kSequences + 2 * 144;
    constexpr size_t kCells = kFrames + 2 * 32;
    Bytes file;
    put32(file, {0x11000, 2, 2, 2, 0, 0, 0, 0, kActions, kActions + 156});
    file.resize(kActions);
    for (const size_t rate : {5, 8}) {
        put32(file, {65536, 32768, rate, 0, 0, 0, 0});
        for (int view = 0; view < 32; ++view)
            put32(file, {view == 0 && rate == 5 ? kSequences : kSequences + 144});
    }
    for (const bool both : {true, false}) {
        put32(file, {0, 0, 0, 0, kFrames, both ? kFrames + 32 : 0});
        file.resize(file.size() + 120);
    }
    put32(file, {1, 2, 0, kCells, 0, 0, 0, 0});
    put32(file, {3, 4, 1, kCells + 26, 0, 0, 0, 0});
    put(file, cell(1, 2, false, {1, 2}));
    put(file, cell(1, 1, false, {3}));
    return file;
}

void testSprite(const std::filesystem::path &) {
    const Bytes file = makeSprite();
    Sprite sprite;
    CHECK(!parseSprite(file, sprite));
    CHECK(sprite.actions.size() == 2 && sprite.sequences.size() == 2);
    CHECK(sprite.frames.size() == 2 && sprite.cells.size() == 2);
    if (sprite.actions.size() != 2 || sprite.sequences.size() != 2 || sprite.frames.size() != 2)
        return;
    CHECK(sprite.actions[0].width == 65536 && sprite.actions[0].height == 32768 && sprite.actions[1].rate == 8);
    const std::vector<int> &front = sprite.sequences[size_t(sprite.actions[0].views[0])];
    const std::vector<int> &side = sprite.sequences[size_t(sprite.actions[0].views[31])];
    CHECK(front.size() == 2 && side.size() == 1 && front[0] == side[0]);
    CHECK(sprite.actions[1].views[0] == sprite.actions[0].views[31]);
    const SpriteFrame &second = sprite.frames[size_t(front[1])];
    CHECK(second.x == 3 && second.y == 4 && second.flipped && rows(sprite.cells[size_t(second.cell)]) == "3");
    checkCutShort(parseSprite, file);

    Bytes later = file;
    later[1] = 0x20;
    CHECK(parseSprite(later, sprite));
}

void testDelta(const std::filesystem::path &) {
    // Three pixels as they are, then five packed: three alike and two.
    Bytes file;
    put16(file, {1, 0, 5, 1, 3 << 1, 1, 0});
    put(file, {1, 2, 3});
    put16(file, {5 << 1 | 1, 1, 1});
    put(file, {3 << 1 | 1, 7, 2 << 1, 8, 9});
    put16(file, {0});
    Delta delta;
    CHECK(!parseDelta(file, delta));
    CHECK(delta.left == 1 && delta.top == 0 && delta.right == 5 && delta.bottom == 1 && delta.runs.size() == 2);
    Bytes screen(18, 0);
    delta.draw(screen, 6, 3);
    CHECK(screen == Bytes({0, 1, 2, 3, 0, 0, 0, 7, 7, 7, 8, 9, 0, 0, 0, 0, 0, 0}));
    // On a smaller screen, what fits.
    Bytes small(3, 0);
    delta.draw(small, 3, 1);
    CHECK(small == Bytes({0, 1, 2}));
    checkCutShort(parseDelta, file);

    Bytes several;
    put16(several, {2});
    put32(several, {file.size()});
    put(several, file);
    put32(several, {10});
    put16(several, {0, 0, -1, -1, 0});
    std::vector<Delta> pictures;
    CHECK(!parseAnimation(several, pictures));
    CHECK(pictures.size() == 2 && pictures[0].runs.size() == 2 && pictures[1].runs.empty());
    checkCutShort(parseAnimation, several);
}

/** A glyph's rows, as rows() has a picture's. */
std::string rows(const Font &font, char c) {
    const Font::Glyph *glyph = font.find(c);
    std::string out;
    for (size_t i = 0; glyph && i < glyph->pixels.size(); ++i)
        out += (i != 0 && i % size_t(glyph->w) == 0 ? "/" : "") + std::to_string(glyph->pixels[i]);
    return out;
}

void testFonts(const std::filesystem::path &) {
    Bytes file = bytesOf("FNT\x15");
    put(file, {2, 1, 2, 2, 'A', 'B'});
    file.resize(32);
    put(file, {2, 1, 2, 3, 4, 1, 5, 6});
    Font font;
    CHECK(!parseFont(file, font));
    CHECK(font.height == 2 && font.glyphs.size() == 2 && rows(font, 'A') == "24/13" && rows(font, 'B') == "6/5");
    CHECK(!font.find('@') && !font.find('C') && !font.find('\xff'));
    checkCutShort(parseFont, file);

    // Rows of 16 bits, the highest the leftmost.
    Bytes menu;
    put16(menu, {'0', 2, 16, 2, 1, 0});
    put(menu, {3, 9, 0xa0, 0, 0x40, 0, 0, 0x80, 0xff, 0xff});
    CHECK(!parseMenuFont(menu, font));
    CHECK(font.first == '0' && font.baseline == 1 && rows(font, '0') == "101/010");
    CHECK(rows(font, '1') == "000000001/111111111");
    checkCutShort(parseMenuFont, menu);
}

void testPalettes(const std::filesystem::path &) {
    Bytes file(768, 0);
    file[3] = 63;
    file[5] = 32;
    Palette palette;
    CHECK(!parsePalette(file, palette));
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    palette.getColor(1, r, g, b);
    CHECK(r == 255 && g == 0 && b > 127 && b < 132);
    checkCutShort(parsePalette, file);

    const Bytes part = {16, 17, 1, 2, 3, 250, 251, 252, 0};
    PartialPalette colors;
    CHECK(!parsePartialPalette(part, colors));
    CHECK(colors.first == 16 && colors.colors.size() == 2 && colors.colors[1].r == 250 && colors.colors[1].b == 252);
    checkCutShort(parsePartialPalette, part);
    CHECK(parsePartialPalette({17, 16, 0}, colors));

    Bytes shades(size_t(32) * 256 + 128, 0);
    shades[256 + 3] = 77;
    shades.back() = 31;
    Colormap map;
    CHECK(!parseColormap(shades, map) && map.shades[256 + 3] == 77 && map.falloff[127] == 31);
    shades.pop_back();
    CHECK(parseColormap(shades, map));
}

void testSound(const std::filesystem::path &) {
    Bytes file = bytesOf("Creative Voice File\x1a");
    put16(file, {26, 0x010a, 0x1129});
    // Sound said to be at 11,111 Hz, which plays as all do: its two bytes, then three samples; and the end.
    put(file, {1, 5, 0, 0, 166, 0, 0x80, 0xff, 0x00, 0});
    audio::Sound sound;
    CHECK(!parseSound(file, sound));
    CHECK(sound.rate == 10989 && sound.frames() == 3);
    CHECK(sound.samples.size() == 3 && sound.samples[0] == 0 && sound.samples[1] > 32000 && sound.samples[2] < -32000);
    // A file with no bytes is silence; any other that stops early isn't whole.
    CHECK(!parseSound({}, sound) && sound.frames() == 0);
    for (size_t size = 1; size < file.size(); ++size)
        CHECK(parseSound(Bytes(file.begin(), file.begin() + std::ptrdiff_t(size)), sound));
    eachDamaged(file, 500, [&](const Bytes &data) { (void)parseSound(data, sound); });
}

} // namespace

static const test::Suite kSuite("jedi.unit.pictures", {{"bitmap", testBitmap},
                                                       {"packed bitmap", testPackedBitmap},
                                                       {"several pictures", testSeveralPictures},
                                                       {"still sprite", testStillSprite},
                                                       {"sprite", testSprite},
                                                       {"delta", testDelta},
                                                       {"fonts", testFonts},
                                                       {"palettes", testPalettes},
                                                       {"sound", testSound}});
