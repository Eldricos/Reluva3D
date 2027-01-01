// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: cast members, and what the kinds of them hold.

#include "engines/director/formats/bitmap.h"
#include "engines/director/formats/cast.h"
#include "engines/director/formats/chunk_reader.h"
#include "engines/director/formats/field.h"
#include "engines/director/formats/palette.h"
#include "engines/director/formats/score.h"
#include "engines/director/formats/sound.h"

#include "tests/engines/director/movie_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

using namespace reluva;
using director::test::Bytes;
using director::test::joined;
using director::test::longs;
using director::test::words;

namespace {

bool is(const uint8_t *pixel, int r, int g, int b) {
    return pixel[0] == r && pixel[1] == g && pixel[2] == b && pixel[3] == 255;
}

bool is(Color color, uint32_t value) {
    return (uint32_t(color.r) << 16 | uint32_t(color.g) << 8 | color.b) == value;
}

void testReader() {
    const Bytes data = {0xff, 0xfe, 0x80, 0, 0, 1, 'a', 'b'};
    director::ChunkReader reader(data);
    CHECK(reader.s16() == -2 && reader.u32() == 0x80000001U && reader.text(2) == "ab" && reader.left() == 0);
    CHECK(!reader.failed() && reader.byte() == 0 && reader.failed());
    director::ChunkReader other(data);
    other.seek(7);
    // Too little left: nothing is read, and it stays where it is.
    CHECK(other.u16() == 0 && other.failed() && other.at() == 7);
    other.seek(9);
    CHECK(other.at() == 7);

    std::vector<std::span<const uint8_t>> pieces;
    const Bytes list = joined({{9}, director::test::makePieces({{}, {2, 'h', 'i'}, {5, 'x'}})});
    CHECK(director::readPieces(list, 1, pieces) && pieces.size() == 3);
    CHECK(director::pieceText(pieces[0]).empty() && director::pieceText(pieces[1]) == "hi" &&
          director::pieceText(pieces[2]).empty());
    for (size_t size = 0; size < list.size(); ++size)
        CHECK(!director::readPieces(std::span(list).first(size), 1, pieces));
    // One that ends before it starts.
    CHECK(!director::readPieces(joined({words({2}), longs({0, 2, 1}), {1, 2, 3}}), 0, pieces));
}

void testCast(const std::filesystem::path &tmp) {
    const std::vector<director::test::MadeMember> members = {
        {41, 1, "first", {1, 2}, {{"BITD", {3}}, {"ABCD", {4, 5}}}, 7},
        {44, 10, "film", {}, {}, 0, "a.avi"},
        {43, 5, "other", {}, {}}};
    test::writeFile(tmp / "a.cxt", director::test::makeMovieFile("MC95", director::test::makeCast(members)));
    director::Cast cast;
    CHECK(!cast.open(tmp / "a.cxt") && cast.members().size() == 3);
    const director::Member *first = cast.find(41);
    const director::Member *film = cast.find(44);
    if (!first || !film || !cast.find(43))
        return test::fail("a member isn't found");
    CHECK(first->name == "first" && first->script == 7 && first->details == Bytes({1, 2}) && first->outside.empty());
    CHECK(cast.media(*first, "BITD").size() == 1 && cast.media(*first, "ABCD").size() == 2 &&
          cast.media(*first, "STXT").empty() && cast.media(*film, "BITD").empty());
    CHECK(film->kind == director::MemberKind::kDigitalVideo && film->outside == "a.avi");
    CHECK(!cast.find(42) && !cast.find(0) && !cast.find(45));
    CHECK(director::kindName(film->kind) == "digital video" && director::kindName(cast.find(43)->kind) == "kind 5");
}

void testDamagedCast(const std::filesystem::path &tmp) {
    director::Cast cast;
    director::test::Chunks chunks = director::test::makeCast({{1, 1, "a", {}, {}}});
    const auto open = [&](size_t chunk, const Bytes &data) {
        director::test::Chunks changed = chunks;
        changed[chunk].second = data;
        test::writeFile(tmp / "a.cxt", director::test::makeMovieFile("MC95", changed));
        return cast.open(tmp / "a.cxt").message;
    };
    CHECK(open(0, {1, 2, 3}) == "has a damaged list of what belongs to what");
    CHECK(open(0, {12, 0, 12, 0, 0, 0, 0, 0, 1, 0, 0, 0}) == "has a damaged list of what belongs to what");
    CHECK(open(1, longs({99})) == "has a damaged cast member, number 1");
    CHECK(open(1, longs({3})) == "has a damaged cast member, number 1");
    CHECK(open(2, {}) == "has no settings");
    CHECK(open(3, longs({1, 999, 0})) == "has a damaged cast member, number 1");
    CHECK(open(3, longs({1, 4, 0, 20})) == "has a damaged cast member, number 1" && cast.members().empty());
    // A list of what belongs to what can name chunks that are gone.
    Bytes keys = {12, 0, 12, 0, 1, 0, 0, 0, 1, 0, 0, 0, 200, 0, 0, 0, 6, 0, 0, 0, 'D', 'T', 'I', 'B'};
    CHECK(open(0, keys).empty() && cast.media(*cast.find(1), "BITD").empty());
    const Bytes links = director::test::makeLinks({"b"});
    chunks.emplace_back("ccl ", links);
    CHECK(open(4, links).empty() && cast.linked().size() == 1);
    CHECK(open(4, {0, 0}) == "has a damaged list of casts");
}

void testBitmaps() {
    director::Bitmap bitmap;
    Surface full;
    // Four pixels in 32 bits: a plane that isn't used, then red, green, blue.
    const Bytes deep = {253, 9, 3, 1, 2, 3, 4, 3, 5, 6, 7, 8, 3, 9, 10, 11, 12};
    CHECK(!director::readBitmap(director::test::bitmapDetails(4, 1, 32, 16), deep, bitmap));
    CHECK(bitmap.width == 4 && bitmap.height == 1 && bitmap.registrationX == 2 && bitmap.registrationY == 0);
    CHECK(is(bitmap.pixels.row(0), 1, 5, 9) && is(bitmap.pixels.row(0) + 12, 4, 8, 12));
    // 16 bits: packed, a row's high bytes and then its low ones; not packed, each pixel's two together.
    for (const Bytes &bits : {Bytes{3, 0x7c, 0x03, 0x01, 0xff}, Bytes{0x7c, 0x01, 0x03, 0xff}}) {
        CHECK(!director::readBitmap(director::test::bitmapDetails(2, 1, 16, 4), bits, bitmap));
        CHECK(is(bitmap.pixels.row(0), 255, 0, 8) && is(bitmap.pixels.row(0) + 4, 0, 255, 255));
    }
    CHECK(!director::readBitmap(director::test::bitmapDetails(2, 1, 32, 8), Bytes{0, 1, 2, 3, 0, 4, 5, 6}, bitmap));
    CHECK(is(bitmap.pixels.row(0), 1, 2, 3) && is(bitmap.pixels.row(0) + 4, 4, 5, 6));
    // 8 bits, with a byte at each row's end that isn't a pixel.
    CHECK(!director::readBitmap(director::test::bitmapDetails(1, 2, 8, 2), Bytes{6, 77, 255, 77}, bitmap));
    CHECK(bitmap.pixels.format == PixelFormat::kCLUT8 && bitmap.pixels.row(0)[0] == 6);
    CHECK(director::toFullColor(bitmap, full) && is(full.row(0), 255, 0, 0) && is(full.row(1), 0, 0, 0));
    // 1 bit: the first pixel in the top bit, and set is black.
    CHECK(!director::readBitmap(director::test::bitmapDetails(10, 1, 1, 2), Bytes{0x80, 0x40}, bitmap));
    CHECK(director::toFullColor(bitmap, full) && is(full.row(0), 0, 0, 0) && is(full.row(0) + 4, 255, 255, 255) &&
          is(full.row(0) + 36, 0, 0, 0));
    // One of no size, with no pixels.
    CHECK(!director::readBitmap(director::test::bitmapDetails(0, 0, 32, 0), {}, bitmap) && bitmap.pixels.w == 0);
}

void testDamagedBitmaps() {
    director::Bitmap bitmap;
    const Bytes details = director::test::bitmapDetails(4, 1, 8, 4);
    for (size_t size = 0; size < details.size(); ++size)
        CHECK(director::readBitmap(std::span(details).first(size), Bytes(4), bitmap));
    // Too few pixels, too many, a run that is cut, bytes left over.
    for (const Bytes &bits : {Bytes{}, Bytes{1, 1, 1}, Bytes{252, 1}, Bytes{3, 1, 2}, Bytes{254, 1, 0, 1, 0}})
        CHECK(director::readBitmap(details, bits, bitmap).message == "has damaged pixels");
    CHECK(director::readBitmap(director::test::bitmapDetails(9, 1, 8, 4), Bytes(4), bitmap).message == "is damaged");
    CHECK(director::readBitmap(director::test::bitmapDetails(-4, 1, 8, 4), Bytes(4), bitmap).message == "is damaged");
    CHECK(director::readBitmap(director::test::bitmapDetails(4, 1, 4, 4), Bytes(4), bitmap)
              .message.find("4 bits a pixel") != std::string::npos);
    Surface full;
    CHECK(!director::readBitmap(director::test::bitmapDetails(4, 1, 8, 4, 12), Bytes(4), bitmap));
    CHECK(!director::toFullColor(bitmap, full));
}

// Windows' own colours are at both ends, from the other end than Windows has them.
void testPalettes() {
    const director::Palette *now = director::builtInPalette(-101);
    const director::Palette *before = director::builtInPalette(-100);
    if (!now || !before)
        return test::fail("no palette");
    CHECK(is((*now)[0], 0xffffff) && is((*now)[6], 0xff0000) && is((*now)[9], 0xfffbf0) && is((*now)[255], 0));
    CHECK(is((*now)[254], 0x800000) && is((*before)[254], 0xbf0000) && is((*now)[247], 0xc0dcc0));
    CHECK(is((*now)[78], 0x99ccff) && is((*now)[66], 0xd408ff) && is((*now)[207], 0x003300) &&
          is((*now)[215], 0x900000) && is((*now)[238], 0x000011));
    int different = 0;
    for (size_t i = 0; i < 256; ++i)
        different += (*now)[i].r != (*before)[i].r || (*now)[i].g != (*before)[i].g || (*now)[i].b != (*before)[i].b;
    CHECK(different == 7);
    CHECK(!director::builtInPalette(-1) && !director::builtInPalette(3));
}

void testSounds() {
    audio::Sound sound;
    CHECK(!director::readSound(director::test::soundHeader(11025, 8, 1, 3), Bytes{0, 128, 255}, sound));
    CHECK(sound.rate == 11025 && sound.channels == 1 && sound.sourceBits == 8 &&
          sound.samples == std::vector<int16_t>({-32768, 0, 32512}));
    CHECK(!director::readSound(director::test::soundHeader(22000, 16, 2, 1), Bytes{0x12, 0x34, 0xff, 0xff}, sound));
    CHECK(sound.channels == 2 && sound.samples == std::vector<int16_t>({0x1234, -1}));
    CHECK(director::readSound(director::test::soundHeader(22000, 16, 2, 1), Bytes{1, 2, 3}, sound).message ==
          "is damaged");
    CHECK(director::readSound(director::test::soundHeader(22000, 4, 1, 1), {}, sound).message.find("isn't read") !=
          std::string::npos);
    CHECK(director::readSound({}, {}, sound));
}

void testFields() {
    director::Field field;
    const Bytes text = director::test::makeText("Player 1");
    CHECK(!director::readField(text, field) && field.text == "Player 1" && field.styles.size() == 1);
    const director::TextStyle &style = field.styles.at(0);
    CHECK(style.first == 0 && style.font == 21 && style.size == 12 && style.lineHeight == 16 && style.ascent == 12);
    CHECK(style.bold && !style.italic && !style.underlined && is(style.color, 0xff0000));
    for (size_t size = 0; size < text.size(); ++size)
        CHECK(director::readField(std::span(text).first(size), field));

    // A box of 14 pixels, kept or not.
    Bytes own = joined({Bytes{0, 0, 0, 3}, Bytes(10, 0), words({5, 0, 19, 60})});
    int height = -1;
    CHECK(!director::readFieldHeight(own, height) && height == 14);
    own[3] = 0;
    CHECK(!director::readFieldHeight(own, height) && height == 0);
    CHECK(director::readFieldHeight(std::span(own).first(18), height) && height == 0);

    // Two names, each after its length in four bytes.
    const Bytes names = joined({longs({5}), test::toBytes("Arial"), longs({7}), test::toBytes("Courier")});
    const Bytes fonts = joined({longs({44, int64_t(names.size()), 0, 0, 2, 2}), words({28, 8}), longs({0, 0}),
                                longs({9}), words({2, 4}), longs({0}), words({2, 21}), names});
    std::map<int, std::string> found;
    CHECK(!director::readFonts(fonts, found) && found.size() == 2 && found[21] == "Arial" && found[4] == "Courier");
    for (size_t size = 0; size < fonts.size(); ++size)
        CHECK(director::readFonts(std::span(fonts).first(size), found));
}

} // namespace

static const reluva::test::Suite
    kSuite("director.unit.members",
           {
               {"reader", [](const std::filesystem::path &) { testReader(); }},
               {"cast", testCast},
               {"damaged cast", testDamagedCast},
               {"bitmaps", [](const std::filesystem::path &) { testBitmaps(); }},
               {"damaged bitmaps", [](const std::filesystem::path &) { testDamagedBitmaps(); }},
               {"palettes", [](const std::filesystem::path &) { testPalettes(); }},
               {"sounds", [](const std::filesystem::path &) { testSounds(); }},
               {"fields", [](const std::filesystem::path &) { testFields(); }},
           });
