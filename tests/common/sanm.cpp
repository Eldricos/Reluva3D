// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LucasArts' later SMUSH video (video/sanm.h), on movies built here.
//
//   reluva-tests common.unit.sanm

#include "common/inflate.h"
#include "tests/support/damage.h"
#include "tests/support/lucasarts_writer.h"
#include "tests/support/test.h"
#include "video/sanm.h"

#include <cstdint>
#include <vector>

using namespace reluva;
using test::Bytes;
using test::MadeUpPicture;

namespace {

/** Decodes pictures of 16x16 one after another. */
struct Pictures {
    sanm::Bl16 decoder;

    Pictures() { decoder.create(16, 16); }
    bool show(const MadeUpPicture &p) { return !decoder.decode(p.bytes()); }
    int at(int x, int y) const { return decoder.pixels()[size_t(y) * 16 + size_t(x)]; }
};

// A picture whose colours are x + 16 y, as they are.
MadeUpPicture counting(int sequence, uint8_t swap) {
    MadeUpPicture p;
    p.sequence = sequence;
    p.swap = swap;
    for (int i = 0; i < 256; ++i)
        p.data.insert(p.data.end(), {uint8_t(i), 0});
    return p;
}

void testWhole() {
    Pictures seen;
    CHECK(seen.show(counting(0, 0)) && seen.at(3, 2) == 35);
    MadeUpPicture p;
    // Runs of 64 of a byte: 0x0101 to 0x0808 by bands of two rows.
    p.codec = 5;
    p.unpacked = 512;
    for (uint8_t i = 1; i <= 8; ++i)
        p.data.insert(p.data.end(), {127, i});
    CHECK(seen.show(p) && seen.at(0, 0) == 0x101 && seen.at(15, 1) == 0x101 && seen.at(0, 2) == 0x202);
    // By the book: 256 bytes as they are, then as runs.
    for (size_t i = 0; i < 256; ++i)
        p.book[i] = uint16_t(i * 256);
    p.codec = 6;
    p.data.assign(256, 7);
    p.data[17] = 9;
    CHECK(seen.show(p) && seen.at(0, 0) == 0x700 && seen.at(1, 1) == 0x900);
    p.codec = 8;
    p.data = {4, 1, 2, 3, 251, 5, 253, 6};
    CHECK(seen.show(p) && seen.at(2, 0) == 0x300 && seen.at(3, 0) == 0x500 && seen.at(0, 8) == 0x500 &&
          seen.at(1, 8) == 0x600);
    p.data.resize(3);
    CHECK(!seen.show(p));
    // Half as large: red 2 and blue 4 beside each other, and below them 6 and 0.
    p = {};
    p.codec = 1;
    p.data.resize(128);
    const auto pixel = [&](size_t i, int v) {
        p.data[i * 2] = uint8_t(v);
        p.data[i * 2 + 1] = uint8_t(v >> 8);
    };
    pixel(0, 2 << 11);
    pixel(1, 4);
    pixel(8, 6 << 11);
    CHECK(seen.show(p) && seen.at(0, 0) == 2 << 11 && seen.at(1, 1) == 2 << 11);
    CHECK(seen.at(2, 1) == ((1 << 11) | 2) && seen.at(3, 0) == 4 && seen.at(4, 1) == 2);
    CHECK(seen.at(1, 2) == 4 << 11 && seen.at(1, 3) == 6 << 11 && seen.at(3, 2) == 2);
    p.codec = 7;
    p.data.assign(64, 3);
    p.book[3] = 0x1234;
    CHECK(seen.show(p) && seen.at(9, 9) == 0x1234);
    p.codec = 9;
    CHECK(!seen.show(p));
    p.width = 8;
    CHECK(!seen.show(p) && !Pictures().decoder.decode({}).message.empty());
}

// Which picture the next is made from.
void testKept() {
    Pictures seen;
    MadeUpPicture last; // the last one again
    last.codec = 3;
    MadeUpPicture before; // the one before it
    before.codec = 4;
    MadeUpPicture first = counting(0, 2);
    first.ground = 99;
    CHECK(seen.show(first));
    last.sequence = 1;
    CHECK(seen.show(last) && seen.at(1, 1) == 17);
    before.sequence = 2;
    CHECK(seen.show(before) && seen.at(1, 1) == 99);
    // Not kept, so 1 and 2 changed nothing; now it is.
    MadeUpPicture plain;
    plain.data.assign(512, 1);
    plain.sequence = 3;
    plain.swap = 1;
    CHECK(seen.show(plain) && seen.at(0, 0) == 0x101);
    last.sequence = 4;
    before.sequence = 5;
    CHECK(seen.show(last) && seen.at(1, 1) == 0x101 && seen.show(before) && seen.at(1, 1) == 99);
    // Blocks out of turn aren't drawn: the picture stays.
    MadeUpPicture blocks;
    blocks.codec = 2;
    blocks.sequence = 9;
    blocks.data = {0xfe, 1, 0, 0xfe, 1, 0, 0xfe, 1, 0, 0xfe, 1, 0};
    CHECK(seen.show(blocks) && seen.at(1, 1) == 99);
    blocks.sequence = 10;
    CHECK(seen.show(blocks) && seen.at(1, 1) == 1);
}

void testBlocks() {
    Pictures seen;
    CHECK(seen.show(counting(0, 1)));
    MadeUpPicture p;
    p.codec = 2;
    p.sequence = 1;
    p.colours = {10, 11, 12, 13};
    for (size_t i = 0; i < 256; ++i)
        p.book[i] = uint16_t(1000 + i);
    // As it was; from 5 to its left; of two colours; in quarters.
    p.data = {0, 0xf5, 0xfb, 0xff, 0xf8, 0, 1, 0, 2, 0, 0xff};
    // The quarters: a colour of the header's, the book's, two of the
    // book's, and quarters again.
    p.data.insert(p.data.end(), {0xfa, 0xfd, 5, 0xf7, 0, 1, 2, 0xff});
    p.data.insert(p.data.end(), {0xf6, 0xf7, 1, 2, 3, 4, 0xf8, 1, 0, 2, 0, 3, 0, 4, 0, 0xfe, 77, 0});
    CHECK(seen.show(p) && seen.at(5, 6) == 101);
    CHECK(seen.at(8, 0) == 3 && seen.at(15, 7) == 0x7a);
    // Shape 0 is a point at the top left, filled upwards.
    CHECK(seen.at(0, 8) == 1 && seen.at(1, 8) == 2 && seen.at(7, 15) == 2);
    CHECK(seen.at(8, 8) == 11 && seen.at(11, 11) == 11 && seen.at(12, 8) == 1005);
    CHECK(seen.at(8, 12) == 1001 && seen.at(9, 12) == 1002);
    CHECK(seen.at(12, 12) == 0 && seen.at(14, 12) == 1001 && seen.at(15, 12) == 1002 && seen.at(14, 13) == 1003);
    CHECK(seen.at(12, 14) == 1 && seen.at(13, 15) == 4 && seen.at(14, 14) == 77);
    // The line from the top right corner to the bottom left, filled
    // rightwards; and one down the left side, which fills the block but for
    // the first pixel.
    p.sequence = 2;
    p.data = {0xf8, 0x3b, 1, 0, 2, 0, 0xf8, 0x0b, 1, 0, 2, 0, 0xf9, 0xf9};
    CHECK(seen.show(p) && seen.at(6, 0) == 2 && seen.at(7, 0) == 1 && seen.at(0, 6) == 2 && seen.at(0, 7) == 1);
    CHECK(seen.at(7, 7) == 1 && seen.at(8, 0) == 2 && seen.at(9, 0) == 1 && seen.at(8, 1) == 1 && seen.at(15, 7) == 1);
    // Cut short, and from outside the picture.
    p.data.pop_back();
    p.sequence = 3;
    CHECK(!seen.show(p));
    p.sequence = 4;
    p.data = {0xf5, 0, 0x80, 0xf9, 0xf9, 0xf9};
    CHECK(!seen.show(p));
}

Bytes movieFile() {
    // Its sound starts ahead: 30 frames of it with the first picture, then
    // 10, whose chunk says another number first.
    std::vector<int16_t> samples;
    for (int i = 0; i < 80; ++i)
        samples.push_back(int16_t(i * 100));
    test::BigEndianWriter first;
    first.u32(30).add(test::makeVima({samples.begin(), samples.begin() + 60}, 2));
    test::BigEndianWriter second;
    second.u32(0xffffffff).u32(4).u32(10).add(test::makeVima({samples.begin() + 60, samples.end()}, 2));
    MadeUpPicture red;
    red.data.resize(512);
    for (size_t i = 1; i < 512; i += 2)
        red.data[i] = 0x80; // the top bit of red's five
    test::BigEndianWriter a;
    a.add(test::chunk("Wave", first.data)).add(test::chunk("Bl16", red.bytes()));
    return test::makeSanm(16, 16, {a.data, test::chunk("Wave", second.data), {}});
}

void testMovie() {
    const Bytes file = movieFile();
    for (const Bytes &data : {file, test::makeGzip(file, 1000)}) {
        sanm::Decoder movie;
        CHECK(!movie.load(data));
        CHECK(movie.width() == 16 && movie.height() == 16 && movie.frameCount() == 3 && movie.frameMicros() == 66667);
        CHECK(movie.hasAudio() && movie.audioRate() == 22050 && movie.audioStereo() && movie.annotation() == "made");
        CHECK(!movie.decodeNextFrame() && movie.currentFrame() == 0);
        const uint8_t *p = movie.surface().row(7) + 7 * 4;
        CHECK(p[0] == 0x84 && p[1] == 0 && p[2] == 0 && p[3] == 255);
        CHECK(movie.takeAudio().size() == 60 && movie.takeAudio().empty());
        CHECK(!movie.decodeNextFrame() && movie.surface().row(7)[0] == 0x84);
        const std::vector<int16_t> sound = movie.takeAudio();
        CHECK(sound.size() == 20 && sound[0] == 6000 && sound[19] == 7900);
        CHECK(!movie.decodeNextFrame() && movie.endOfVideo() && movie.decodeNextFrame());
    }
    sanm::Decoder movie;
    CHECK(movie.load({}) && movie.load({1, 2, 3}) && movie.load({0x1f, 0x8b, 8}));
    CHECK(!movie.load(test::makeSanm(16, 16, {{}}, 0)) && !movie.hasAudio());
    CHECK(movie.load(test::makeSanm(15, 16, {{}})));
}

void testGzip() {
    Bytes data;
    for (int i = 0; i < 3000000; ++i)
        data.push_back(uint8_t(i * 7 + i / 1000));
    GzipReader reader;
    CHECK(!reader.open(test::makeGzip(data)));
    Bytes out;
    CHECK(!reader.read(1000, out) && out == Bytes(data.begin(), data.begin() + 1000));
    CHECK(!reader.read(2500000, out) && out == Bytes(data.begin() + 1000, data.begin() + 2501000));
    CHECK(!reader.read(0, out) && out.empty());
    CHECK(reader.read(1000000, out) && out == Bytes(data.begin() + 2501000, data.end()));
    CHECK(reader.open({}) && reader.open({0x1f, 0x8b, 8, 4, 0, 0, 0, 0, 0, 0, 0xff, 0xff}));
}

void testDamaged() {
    MadeUpPicture p;
    p.codec = 2;
    p.data = {0, 0xf5, 0, 0, 0xf8, 0x38, 1, 0, 2, 0, 0xff, 0xfa, 0xfd, 5, 0xf7, 0, 1, 2, 0xfb};
    test::eachDamaged(p.bytes(), 3000, [](const Bytes &copy) {
        sanm::Bl16 decoder;
        decoder.create(16, 16);
        (void)decoder.decode(copy);
    });
    const Bytes file = movieFile();
    const auto play = [](const Bytes &copy) {
        sanm::Decoder movie;
        if (movie.load(copy))
            return;
        for (int i = 0; i < 10 && !movie.endOfVideo(); ++i)
            (void)movie.decodeNextFrame();
    };
    test::eachDamaged(file, 2000, play);
    test::eachDamaged(test::makeGzip(file, 1000), 1000, play);
}

} // namespace

static const test::Suite kSuite("common.unit.sanm",
                                {
                                    {"whole pictures", [](const std::filesystem::path &) { testWhole(); }},
                                    {"pictures kept", [](const std::filesystem::path &) { testKept(); }},
                                    {"blocks", [](const std::filesystem::path &) { testBlocks(); }},
                                    {"movie", [](const std::filesystem::path &) { testMovie(); }},
                                    {"gzip", [](const std::filesystem::path &) { testGzip(); }},
                                    {"damaged", [](const std::filesystem::path &) { testDamaged(); }},
                                });
