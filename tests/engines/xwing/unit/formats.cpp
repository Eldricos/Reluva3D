// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing's unit tests: the front end's and flight's pictures, the fonts,
// the text and subtitles, and music's map, on files made here.
//
//   reluva-tests xwing.unit.formats

#include "engines/xwing/formats/fonts.h"
#include "engines/xwing/formats/music.h"
#include "engines/xwing/formats/pictures.h"
#include "engines/xwing/formats/text.h"

#include "tests/engines/xwing/bytes.h"
#include "tests/support/test.h"

#include <array>
#include <string>

using namespace reluva;
using namespace reluva::xwing;
using namespace reluva::xwing::testing;

namespace {

std::array<int, 4> pixel(const image::Image &img, int x, int y) {
    const uint8_t *p = &img.rgba[(size_t(y) * size_t(img.w) + size_t(x)) * 4];
    return {p[0], p[1], p[2], p[3]};
}

// A frame's header and palette: colour 1 red, colour 2 blue.
Bytes cbmFrame(uint32_t w, uint32_t h, uint32_t compressed, const Bytes &pixels) {
    Bytes out;
    out.u32({w, h, compressed, uint32_t(pixels.size()), 10, 20, 10 + w, 20 + h, 0}).zeros(0x800);
    out.put(36 + 0x400 + 4, Bytes().u8({200, 0, 0, 0, 0, 0, 100, 0}));
    return out.add(pixels);
}

void testCbm() {
    Bytes file;
    file.u32({2, 0, 10, 20, 14, 22, 0, 0, 0});
    file.add(cbmFrame(2, 1, 0, Bytes().u8({1, 2})));
    // A row of one clear pixel, two of colour 1 and one of colour 2; and a clear one.
    file.add(cbmFrame(4, 2, 1, Bytes().u32({10}).u8({0x41, 0x02, 1, 0x81, 2, 0x80}).u32({6}).u8({0x44, 0x80})));
    std::vector<CbmFrame> frames;
    CHECK(!parseCbm(file.data, frames) && frames.size() == 2);
    if (frames.size() != 2)
        return;
    CHECK(frames[0].left == 10 && frames[0].top == 20);
    CHECK(pixel(frames[0].picture, 0, 0) == (std::array{200, 0, 0, 255}));
    CHECK(pixel(frames[0].picture, 1, 0) == (std::array{0, 0, 100, 255}));
    CHECK(pixel(frames[1].picture, 0, 0)[3] == 0 && pixel(frames[1].picture, 3, 1)[3] == 0);
    CHECK(pixel(frames[1].picture, 2, 0) == (std::array{200, 0, 0, 255}));
    CHECK(pixel(frames[1].picture, 3, 0) == (std::array{0, 0, 100, 255}));

    CHECK(parseCbm(cut(file, file.size() - 1), frames) && frames.empty());
    file.data[file.size() - 2] = 0x45; // a row longer than the picture
    CHECK(parseCbm(file.data, frames));
}

// A picture 3 wide and 1 high, of colours red and blue.
Bytes datPicture(uint32_t type, uint32_t number, const Bytes &pixels) {
    const auto size = uint32_t(44 + 6 + pixels.size());
    Bytes out;
    out.u16({type, 3, 1}).u32({0}).u16({500, number}).u32({size});
    out.u32({size, 44, 50, size, 3, 1, 7, 8, type, 24, 2}).u8({200, 0, 0, 0, 0, 100});
    return out.add(pixels);
}

void testDat() {
    Bytes pictures;
    pictures.add(datPicture(7, 0, Bytes().u8({2, 0x81, 2, 0, 1, 0})));
    pictures.add(datPicture(23, 1, Bytes().u8({3, 0xc1, 0x81, 128, 1, 1, 0, 0})));
    // Its clear pixel names a colour the picture hasn't.
    pictures.add(datPicture(24, 2, Bytes().u8({0, 255, 1, 64, 9, 0})));
    Bytes file;
    file.u32({0x57062357, 0x56022356}).u16({1, 1, 3}).u32({uint32_t(pictures.size()), 0, 0, 0, 24});
    file.u16({500, 3}).u32({uint32_t(pictures.size()), 6, 0, 0, 0});
    file.add(pictures);
    std::vector<ResourcePicture> out;
    CHECK(!parseDat(file.data, out) && out.size() == 3);
    if (out.size() != 3)
        return;
    CHECK(out[1].group == 500 && out[1].number == 1 && out[1].type == 23 && out[1].x == 7 && out[1].y == 8);
    CHECK(pixel(out[0].picture, 0, 0)[3] == 0 && pixel(out[0].picture, 1, 0) == (std::array{200, 0, 0, 255}));
    CHECK(pixel(out[0].picture, 2, 0) == (std::array{0, 0, 100, 255}));
    CHECK(pixel(out[1].picture, 1, 0) == (std::array{0, 0, 100, 128}));
    CHECK(pixel(out[1].picture, 2, 0) == (std::array{200, 0, 0, 255}));
    CHECK(pixel(out[2].picture, 1, 0) == (std::array{0, 0, 100, 64}) && pixel(out[2].picture, 2, 0)[3] == 0);

    CHECK(parseDat(cut(file, file.size() - 1), out) && out.empty());
    CHECK(parseDat(cut(file, 20), out));
}

void testFonts() {
    // One character, "A", 3 by 1: clear, half and full.
    const Bytes glyph = Bytes().u32({9}).u8({0x41, 0x82, 15, 31, 0x80});
    Bytes abp;
    abp.u32({uint32_t(glyph.size())}).zeros(256 * 4 + 256 + 256).u8({10, 0, 0, 0, 1, 0, 1}).add(glyph);
    abp.data[4 + 1024 + 'A'] = 1;
    abp.data[4 + 1024 + 256 + 'A'] = 3;
    Font font;
    CHECK(!parseAbp(abp.data, font) && font.height == 1);
    CHECK(font.glyphs['A'].coverage == (std::vector<uint8_t>{0, 123, 255}) && font.glyphs['B'].w == 0);
    CHECK(parseAbp(cut(abp, abp.size() - 1), font));

    Bytes narrow;
    narrow.u8({3, 1, 0, 0, 2, 2, 0x40, 0xc0, 0x80, 0xc0, 1, 1, 0x80, 0x80});
    CHECK(!parseFnt(narrow.data, font) && font.height == 2 && font.glyphs[' '].w == 3);
    CHECK(font.glyphs['!'].coverage == (std::vector<uint8_t>{0, 255, 255, 0}));
    Bytes wide;
    wide.u8({10, 1}).u32({0x80400000, 0xffc00000});
    CHECK(!parseFnt(wide.data, font) && font.glyphs[' '].coverage[0] == 255 && font.glyphs[' '].coverage[9] == 255);
    CHECK(parseFnt(cut(wide, wide.size() - 1), font));
}

void testText() {
    TextFile text;
    CHECK(!parseText(Bytes().text("// a comment\r\n\r\n!ONE!first, !really!\r\n!EMPTY!\r\n  path\\a.cbm a 1 \n*").data,
                     text));
    CHECK(text.lines.size() == 4);
    if (text.lines.size() != 4)
        return;
    CHECK(text.find("ONE") && *text.find("ONE") == "first, !really!");
    CHECK(text.find("EMPTY") && text.find("EMPTY")->empty() && !text.find("TWO"));
    CHECK(text.lines[2].name.empty() && text.lines[2].text == "path\\a.cbm a 1" && text.lines[3].text == "*");
    CHECK(parseText(Bytes().text("!ONE first\n").data, text) && text.lines.empty());

    std::vector<Subtitle> subtitles;
    const std::string first = "-1, 420\r\n255, 220, 0\r\n30, 75\r\n15\r\n!S1!Words\r\n*\r\n";
    CHECK(!parseSubtitles(Bytes().text(first + "// more\n10,20\n1,2,3\n80,90\n12\nPlain\n*").data, subtitles));
    CHECK(subtitles.size() == 2);
    if (subtitles.size() != 2)
        return;
    const Subtitle &s = subtitles[0];
    CHECK(s.x == -1 && s.y == 420 && s.colour.g == 220 && s.first == 30 && s.last == 75 && s.size == 15);
    CHECK(s.text == "Words" && subtitles[1].text == "Plain" && subtitles[1].x == 10);
    CHECK(parseSubtitles(Bytes().text(first + "10,20\n").data, subtitles) && subtitles.empty());
}

void testMusic() {
    Bytes map;
    map.text("FRMT").be32({20, 0, 1, 16, 22050, 2});
    const uint32_t start = 16 + 28 + 13 + 16 + 24 + 8; // where the sound starts, unpacked
    map.text("TEXT").be32({5, start}).u8({0});
    map.text("REGN").be32({8, start, 40});
    map.text("JUMP").be32({16, start + 40, start + 8, 3, 500});
    Bytes head;
    head.text("iMUS").be32({0}).text("MAP ").be32({uint32_t(map.size())}).add(map).text("DATA").be32({40});
    CHECK(head.size() == start);
    // Ten stereo frames that start at 0 and stay there: each code all zeros.
    Bytes block;
    block.u8({0xff, 0, 0}).u8({0, 0, 0}).zeros(16);
    Bytes file;
    file.text("MCMP").u8({0, 2, 0}).be32({start, start}).u8({1}).be32({40, uint32_t(block.size())});
    file.u8({0, 10}).text("NULL").u8({0}).text("VIMA").u8({0}).add(head).add(block);
    Music music;
    CHECK(!parseMusic(file.data, music, false));
    CHECK(music.sound.rate == 22050 && music.sound.channels == 2 && music.sound.samples.empty());
    CHECK(music.regions.size() == 1 && music.regions[0].start == 0 && music.regions[0].length == 10);
    CHECK(music.jumps.size() == 1 && music.jumps[0].from == 10 && music.jumps[0].to == 2);
    CHECK(music.jumps.size() == 1 && music.jumps[0].hook == 3 && music.jumps[0].fadeMillis == 500);
    CHECK(music.marks.size() == 1);
    CHECK(!parseMusic(file.data, music) && music.sound.frames() == 10);
    CHECK(parseMusic(cut(file, file.size() - 1), music) && music.regions.empty());
    CHECK(parseMusic(cut(file, 5), music));
}

} // namespace

static const test::Suite kTests("xwing.unit.formats", {
                                                          {"CBM", [](const std::filesystem::path &) { testCbm(); }},
                                                          {"DAT", [](const std::filesystem::path &) { testDat(); }},
                                                          {"fonts", [](const std::filesystem::path &) { testFonts(); }},
                                                          {"text", [](const std::filesystem::path &) { testText(); }},
                                                          {"music", [](const std::filesystem::path &) { testMusic(); }},
                                                      });
