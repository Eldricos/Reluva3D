// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder's unit tests: .mgs sprites and .mgFont fonts,
// made up as docs/engines/surfacethunder/formats/mgs.md and mgfont.md lay
// them out.

#include "engines/surfacethunder/formats/sprite.h"

#include "common/bytes.h"
#include "tests/support/test.h"

#include <vector>

using namespace reluva;
using namespace reluva::surfacethunder;

namespace {

void add(std::vector<uint8_t> &to, const std::vector<uint8_t> &bytes) {
    to.insert(to.end(), bytes.begin(), bytes.end());
}

void addWords(std::vector<uint8_t> &to, const std::vector<uint16_t> &words) {
    for (uint16_t w : words) {
        to.push_back(uint8_t(w));
        to.push_back(uint8_t(w >> 8));
    }
}

/**
 * A sprite 4 x 4 with one frame: row 0 three pixels from x 1 (an odd
 * count, so padded), row 1 empty, row 2 skipped, row 3 two pixels from 0;
 * with `alpha`, an alpha for each. Its offsets count from its start; `mark`
 * is put at 0x04, and its size at 0x00 is that of the block.
 */
std::vector<uint8_t> makeSprite(uint32_t mark, bool alpha) {
    std::vector<uint8_t> s(0x38, 0);
    writeLE32(s.data() + 0x04, mark);
    writeLE32(s.data() + 0x08, 0x01000002);
    writeLE32(s.data() + 0x0c, alpha ? 0x2209 : 0x2201);
    writeLE16(s.data() + 0x1c, 4);
    writeLE16(s.data() + 0x1e, 4);
    writeLE16(s.data() + 0x22, 1);
    writeLE32(s.data() + 0x28, 0x2c);
    writeLE32(s.data() + 0x30, 0x38);
    addWords(s, {1, 3});
    add(s, {5, 6, 0, 0});
    addWords(s, {0xffff, 0xfffe, 1, 0, 2});
    add(s, {7, 8});
    if (alpha) {
        writeLE32(s.data() + 0x34, uint32_t(s.size()));
        add(s, {10, 20, 30, 0, 40, 50});
    } else
        writeLE32(s.data() + 0x34, 0xffffffff);
    writeLE32(s.data(), uint32_t(s.size()));
    return s;
}

// The palette after the block: three entries from index 5.
void addPalette(std::vector<uint8_t> &file) {
    std::vector<uint8_t> pal = {2, 0, 3, 0, 5, 0, 0xff, 0xff, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    std::vector<uint8_t> len(4);
    writeLE32(len.data(), uint32_t(pal.size()));
    add(file, len);
    add(file, pal);
}

void testSprite() {
    std::vector<uint8_t> file = makeSprite(0x7851de34, true);
    addPalette(file);
    Sprite sprite;
    CHECK(!parseSprite(file, sprite));
    CHECK(sprite.w == 4 && sprite.h == 4 && sprite.frames.size() == 1);
    const Sprite::Frame &f = sprite.frames[0];
    CHECK(f.index == std::vector<uint8_t>({0, 5, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 8, 0, 0}));
    CHECK(f.alpha == std::vector<uint8_t>({0, 10, 20, 30, 0, 0, 0, 0, 0, 0, 0, 0, 40, 50, 0, 0}));
    CHECK(sprite.palette[5].r == 1 && sprite.palette[6].g == 5 && sprite.palette[7].b == 9);
    CHECK(sprite.palette[8].r == 0 && sprite.palette[0].r == 0);

    const image::Image img = spriteFrameToImage(sprite, 0);
    CHECK(img.pixel(1, 0)[0] == 1 && img.pixel(1, 0)[3] == 10 && img.pixel(0, 3)[3] == 40);

    // Without alpha, index 0 is see-through and the rest opaque.
    std::vector<uint8_t> plain = makeSprite(0x7851de34, false);
    addPalette(plain);
    CHECK(!parseSprite(plain, sprite));
    CHECK(sprite.frames[0].alpha == std::vector<uint8_t>({0, 255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 0, 0}));
}

// No mark, a span past the edge, a frame or palette cut short: refused.
void testSpriteDamaged() {
    Sprite sprite;
    std::vector<uint8_t> file = makeSprite(0x7851de34, false);
    addPalette(file);
    CHECK(parseSprite(makeSprite(0x12345678, false), sprite));
    CHECK(parseSprite(std::vector<uint8_t>(file.begin(), file.end() - 1), sprite));
    std::vector<uint8_t> wide = file;
    writeLE16(wide.data() + 0x38, 2); // three pixels from x 2: past 4
    CHECK(parseSprite(wide, sprite));
    std::vector<uint8_t> frames = file;
    writeLE16(frames.data() + 0x22, 100);
    CHECK(parseSprite(frames, sprite));
    std::vector<uint8_t> kind = file;
    kind[readLE32(file.data()) + 4] = 1;
    CHECK(parseSprite(kind, sprite));
}

// A font: its header, a glyph each for '0' and '1', then the sprite.
std::vector<uint8_t> makeFont() {
    std::vector<uint8_t> file(0x24, 0);
    writeLE32(file.data() + 0x04, 0x29de4a12);
    writeLE16(file.data() + 0x08, 1);
    writeLE16(file.data() + 0x0a, 1);
    writeLE32(file.data() + 0x10, 3);
    writeLE16(file.data() + 0x14, '0');
    writeLE16(file.data() + 0x16, '1');
    writeLE16(file.data() + 0x18, 2);
    writeLE16(file.data() + 0x1a, 4);
    writeLE32(file.data() + 0x1c, 0x24);
    addWords(file, {5, 1, 6, 0xffff});
    writeLE32(file.data() + 0x20, uint32_t(file.size()));
    std::vector<uint8_t> sprite = makeSprite(0, false);
    // Two frames, the second the first's rows again.
    std::vector<uint8_t> table(12, 0);
    writeLE32(table.data() + 4, 0x38);
    writeLE32(table.data() + 8, 0xffffffff);
    writeLE32(sprite.data() + 0x28, uint32_t(sprite.size()));
    writeLE16(sprite.data() + 0x22, 2);
    add(sprite, std::vector<uint8_t>(sprite.begin() + 0x2c, sprite.begin() + 0x38));
    add(sprite, table);
    add(file, sprite);
    writeLE32(file.data(), uint32_t(file.size()));
    addPalette(file);
    return file;
}

void testFont() {
    Font font;
    std::vector<uint8_t> file = makeFont();
    CHECK(!parseFont(file, font));
    CHECK(font.first == '0' && font.last == '1' && font.height == 4);
    CHECK(font.glyphs.size() == 2 && font.glyphs[0].advance == 5 && font.glyphs[0].offset == 1);
    CHECK(font.glyphs[1].advance == 6 && font.glyphs[1].offset == -1);
    CHECK(font.sprite.frames.size() == 2 && font.sprite.frames[1].index[1] == 5);
    CHECK(font.sprite.palette[5].r == 1);

    // The older layout, without the mark: named as such.
    std::vector<uint8_t> old = file;
    writeLE32(old.data() + 4, 0);
    writeLE32(old.data() + 8, 3);
    Error err = parseFont(old, font);
    CHECK(err && err.message.find("older") != std::string::npos);
    std::vector<uint8_t> count = file;
    writeLE16(count.data() + 0x18, 3);
    CHECK(parseFont(count, font));
}

} // namespace

static const reluva::test::Suite
    kSuite("surfacethunder.unit.sprite",
           {
               {"sprite", [](const std::filesystem::path &) { testSprite(); }},
               {"sprite damaged", [](const std::filesystem::path &) { testSpriteDamaged(); }},
               {"font", [](const std::filesystem::path &) { testFont(); }},
           });
