// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What DOS games of the CGA's time need: their programs, packed or not, the
// PC's speaker, its letters, the CGA's colours and pictures, and the shape
// of its screen. All made here.
//
//   reluva-tests common.unit.dos

#include "audio/pc_speaker.h"
#include "common/bytes.h"
#include "common/mz.h"
#include "common/screen_shape.h"
#include "graphics/cga.h"
#include "graphics/pc_font.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Bytes = std::vector<uint8_t>;

void add(Bytes &to, const Bytes &more) {
    to.insert(to.end(), more.begin(), more.end());
}

void add16(Bytes &to, size_t v) {
    add(to, {uint8_t(v), uint8_t(v >> 8)});
}

// A program of `image`, started at `entry`, with one relocation and, after
// it, bytes that aren't its own.
Bytes makeProgram(const Bytes &image, MzImage::Address entry) {
    constexpr size_t kHeader = 32;
    const size_t size = kHeader + image.size();
    Bytes file = {'M', 'Z'};
    for (const size_t v :
         {size % 512, (size + 511) / 512, size_t(1), kHeader / 16, size_t(0), size_t(0xffff), size_t(0x12),
          size_t(0x100), size_t(0), size_t(entry.offset), size_t(entry.segment), size_t(28), size_t(0)})
        add16(file, v);
    add16(file, 4); // the relocation, at 0001:0004
    add16(file, 1);
    add(file, image);
    add(file, {'e', 'n', 'd'});
    return file;
}

// What packedProgram unpacks to: 16 bytes that were never packed, 40 of
// 0xaa, and 8 from 'A'.
Bytes unpackedImage() {
    Bytes image;
    for (int i = 0; i < 16; ++i)
        image.push_back(uint8_t(i));
    image.insert(image.end(), 40, 0xaa);
    for (int i = 0; i < 8; ++i)
        image.push_back(uint8_t('A' + i));
    return image;
}

/** How an EXEPACK program is put together here, for the kinds there are and for damaging one. */
struct Packing {
    bool newer = false; // the table with the paragraphs skipped
    uint8_t copy = 0xb2;
    uint8_t lastFill = 0xb1;
    std::string message = "Packed file is corrupt";
    uint16_t relocation = 0x0e;
};

Bytes packedProgram(const Packing &how) {
    const Bytes whole = unpackedImage();
    Bytes image(whole.begin(), whole.begin() + 16);
    add(image, {0xaa, 40, 0, how.lastFill});
    image.insert(image.end(), whole.end() - 8, whole.end());
    add(image, {8, 0, how.copy});
    image.resize(32, 0xff);
    if (how.newer)
        image.resize(48, 0); // skipped
    const size_t table = image.size();

    Bytes code = {0xcb}; // the unpacker's own, whatever it is
    code.insert(code.end(), how.message.begin(), how.message.end());
    add16(code, 1);
    add16(code, how.relocation);
    for (int part = 1; part < 16; ++part)
        add16(code, 0);
    const size_t tableSize = how.newer ? 18 : 16;
    for (const size_t v : {size_t(0x0123), size_t(0x0001), size_t(0), tableSize + code.size(), size_t(0x0200),
                           size_t(0x0003), whole.size() / 16})
        add16(image, v);
    if (how.newer)
        add16(image, 2); // one paragraph skipped, and one more
    add(image, {'R', 'B'});
    add(image, code);
    return makeProgram(image, {uint16_t(table / 16), uint16_t(tableSize)});
}

void testProgram() {
    Bytes image(600);
    for (size_t i = 0; i < image.size(); ++i)
        image[i] = uint8_t(i * 7);
    const Bytes file = makeProgram(image, {0x0002, 0x0010});
    MzImage mz;
    CHECK(!parseMz(file, mz));
    CHECK(mz.image == image && mz.fileSize == file.size() - 3);
    CHECK((mz.entry == MzImage::Address{2, 0x10}) && mz.entry.linear() == 0x30);
    CHECK((mz.stack == MzImage::Address{0x12, 0x100}));
    CHECK(mz.relocations.size() == 1 && mz.relocations[0].linear() == 0x14);
    CHECK(!isExepacked(mz) && unpackExepack(mz) && mz.image == image);

    // A last page that's whole is written as 0 bytes of one.
    const Bytes whole = makeProgram(Bytes(512 - 32, 1), {});
    CHECK(readLE16(&whole[2]) == 0 && !parseMz(whole, mz) && mz.image.size() == 512 - 32);

    CHECK(parseMz(Bytes(file.begin(), file.end() - 4), mz)); // cut short
    CHECK(parseMz({}, mz) && parseMz(Bytes(100, 'M'), mz));
    test::eachDamaged(file, 2000, [](const Bytes &copy) {
        MzImage damaged;
        (void)parseMz(copy, damaged);
    });
}

void testExepack() {
    for (const bool newer : {false, true}) {
        MzImage mz;
        CHECK(!parseMz(packedProgram({.newer = newer}), mz));
        CHECK(isExepacked(mz) && !unpackExepack(mz));
        CHECK(mz.image == unpackedImage() && !isExepacked(mz));
        CHECK((mz.entry == MzImage::Address{1, 0x123}) && (mz.stack == MzImage::Address{3, 0x200}));
        CHECK(mz.relocations.size() == 1 && mz.relocations[0].linear() == 0x0e);
    }
    // Damaged ones are refused, and left as they were: a command there isn't,
    // blocks that end too early or not at all, no relocations, and one
    // outside the program.
    for (const Packing &how : {Packing{.copy = 0xb4}, Packing{.copy = 0xb3}, Packing{.lastFill = 0xb0},
                               Packing{.message = "Something else"}, Packing{.relocation = 0xff00}}) {
        MzImage mz;
        CHECK(!parseMz(packedProgram(how), mz));
        const Bytes before = mz.image;
        CHECK(isExepacked(mz) && unpackExepack(mz));
        CHECK(mz.image == before && isExepacked(mz));
    }
    test::eachDamaged(packedProgram({.newer = true}), 5000, [](const Bytes &copy) {
        MzImage damaged;
        if (!parseMz(copy, damaged))
            (void)unpackExepack(damaged);
    });
}

// At the timer's own rate a sample is one of its counts, so the wave is seen as it is.
void testSpeakerWave() {
    using audio::PCSpeaker;
    constexpr int kRate = int(PCSpeaker::kClock);
    const auto play = [](PCSpeaker &speaker, int frames) {
        std::vector<int16_t> out(size_t(frames) * 2);
        speaker.read(out.data(), frames, kRate);
        std::string wave;
        for (int i = 0; i < frames; ++i) {
            CHECK(out[size_t(i) * 2] == out[size_t(i) * 2 + 1]);
            wave += out[size_t(i) * 2] > 0 ? '^' : out[size_t(i) * 2] < 0 ? '_' : '.';
        }
        return wave;
    };
    PCSpeaker speaker;
    CHECK(!speaker.playing() && play(speaker, 4) == "....");
    // An odd count is high for one longer; silence; and a new wave after it.
    speaker.play({{5, 12}, {0, 3}, {4, 6}});
    CHECK(speaker.playing());
    CHECK(play(speaker, 24) == "^^^__^^^__^^...^^__^^...");
    CHECK(!speaker.playing());
    // Straight after another, a note waits for the half that's playing to end.
    speaker.play({{8, 6}, {2, 6}});
    CHECK(play(speaker, 13) == "^^^^____^_^_.");
    // Over and over, passing over a note of no length.
    speaker.play({{2, 2}, {7, 0}, {0, 1}}, true);
    CHECK(play(speaker, 8) == "^_.^_.^_" && speaker.playing());
    // Another tune takes its place at once, and stopping is at once too.
    speaker.play({{6, 100}});
    CHECK(play(speaker, 7) == "^^^___^");
    speaker.stop();
    CHECK(!speaker.playing() && play(speaker, 3) == "...");
    // Nothing to play, however often.
    speaker.play({}, true);
    CHECK(!speaker.playing());
    speaker.play({{100, 0}}, true);
    CHECK(!speaker.playing() && play(speaker, 2) == "..");
}

// At a sound card's rate: in tune and in time, the edges between samples.
void testSpeakerRate() {
    using audio::PCSpeaker;
    constexpr int kRate = 44100;
    PCSpeaker speaker;
    // A second of 440 Hz, near enough, then a tenth of one of a note too high to hear.
    speaker.play({{2712, PCSpeaker::kClock}, {2, PCSpeaker::kClock / 10}});
    std::vector<int16_t> out(size_t(kRate) * 2);
    // In uneven pieces, as a sound card asks.
    for (int at = 0, piece = 1; at < kRate; at += piece, piece = std::min(piece * 2 + 1, kRate - at))
        speaker.read(&out[size_t(at) * 2], piece, kRate);
    int rises = 0;
    int between = 0;
    int16_t peak = 0;
    for (int i = 1; i < kRate; ++i) {
        rises += out[size_t(i) * 2 - 2] < 0 && out[size_t(i) * 2] >= 0;
        peak = std::max(peak, out[size_t(i) * 2]);
    }
    for (int i = 0; i < kRate; ++i)
        between += out[size_t(i) * 2] != peak && out[size_t(i) * 2] != -peak;
    CHECK(rises == 439 || rises == 440);
    CHECK(between > 700 && between < 900); // nearly two to a wave
    CHECK(speaker.playing());
    // The half of a wave the first ended in takes up to 51 frames more.
    std::vector<int16_t> high(4359 * 2);
    speaker.read(high.data(), 51, kRate);
    speaker.read(high.data(), 4359, kRate);
    CHECK(std::all_of(high.begin(), high.end(), [&](int16_t s) { return s > -peak / 20 && s < peak / 20; }));
    speaker.read(high.data(), 2, kRate);
    CHECK(!speaker.playing());
}

void testCga() {
    const auto same = [](Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; };
    // Brown is the one that isn't by the rule: a dim green would be 0xaa.
    CHECK(same(cga::kColors[6], {0xaa, 0x55, 0}) && same(cga::kColors[14], {0xff, 0xff, 0x55}));
    const auto dim = cga::palette(cga::ColorSet::kGreenRedBrown, false);
    CHECK(same(dim[0], {}) && same(dim[1], {0, 0xaa, 0}) && same(dim[2], {0xaa, 0, 0}) &&
          same(dim[3], {0xaa, 0x55, 0}));
    const auto bright = cga::palette(cga::ColorSet::kCyanMagentaWhite, true, 1);
    CHECK(same(bright[0], {0, 0, 0xaa}) && same(bright[1], {0x55, 0xff, 0xff}) && same(bright[2], {0xff, 0x55, 0xff}) &&
          same(bright[3], {0xff, 0xff, 0xff}));
    CHECK(same(cga::palette(cga::ColorSet::kCyanRedWhite, false)[2], {0xaa, 0, 0}));

    // Six pixels to a row, so half of each row's second byte is left over.
    Surface picture;
    CHECK(cga::unpack(Bytes{0x1b, 0xe4, 0xff, 0x0f}, 6, 2, picture));
    CHECK(picture.w == 6 && picture.h == 2 && picture.format == PixelFormat::kCLUT8);
    CHECK((Bytes(picture.row(0), picture.row(0) + 6) == Bytes{0, 1, 2, 3, 3, 2}));
    CHECK((Bytes(picture.row(1), picture.row(1) + 6) == Bytes{3, 3, 3, 3, 0, 0}));
    CHECK(!cga::unpack(Bytes(3), 6, 2, picture) && !cga::unpack(Bytes(4), 0, 2, picture) && picture.w == 6);
}

void testFont() {
    std::set<pc_font::Glyph> seen;
    for (int c = 0; c < 256; ++c) {
        const pc_font::Glyph &glyph = pc_font::glyph(char(c));
        const bool blank = glyph == pc_font::Glyph{};
        CHECK(blank == (c <= ' ' || c > '~'));
        // Letters keep a column clear, so that they don't run together.
        if (c != '_')
            CHECK(std::all_of(glyph.begin(), glyph.end(), [](uint8_t row) { return (row & 1) == 0; }));
        CHECK(blank || seen.insert(glyph).second);
    }
    Surface screen;
    screen.create(20, 10, PixelFormat::kCLUT8);
    std::fill(screen.pixels.begin(), screen.pixels.end(), uint8_t(1));
    pc_font::draw(screen, 1, 1, "|L", 2);
    CHECK((Bytes(screen.row(1), screen.row(1) + 12) == Bytes{1, 1, 1, 2, 2, 1, 1, 1, 1, 2, 2, 1}));
    // Only what's inside is drawn.
    for (const int at : {-9, -4, 15, 19, 40})
        pc_font::draw(screen, at, at, "Wheel", 3);
    CHECK(std::count(screen.pixels.begin(), screen.pixels.end(), 3) > 0);
    Surface colour;
    colour.create(8, 8, PixelFormat::kRGBA32);
    pc_font::draw(colour, 0, 0, "W", 3);
    CHECK(std::count(colour.pixels.begin(), colour.pixels.end(), 0) == 8 * 8 * 4);
}

void testScreenShape() {
    CHECK((shownSize(320, 200, 4, 3) == ShownSize{320, 240}));
    CHECK((shownSize(640, 200, 4, 3) == ShownSize{640, 480}));
    CHECK((shownSize(640, 480, 4, 3) == ShownSize{640, 480}));
    // Wider rather than fewer rows.
    CHECK((shownSize(320, 400, 4, 3) == ShownSize{533, 400}));
    CHECK((shownSize(320, 200, 0, 0) == ShownSize{320, 200}));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.dos",
                                        {
                                            {"program", [](const std::filesystem::path &) { testProgram(); }},
                                            {"exepack", [](const std::filesystem::path &) { testExepack(); }},
                                            {"speaker wave", [](const std::filesystem::path &) { testSpeakerWave(); }},
                                            {"speaker rate", [](const std::filesystem::path &) { testSpeakerRate(); }},
                                            {"cga", [](const std::filesystem::path &) { testCga(); }},
                                            {"font", [](const std::filesystem::path &) { testFont(); }},
                                            {"screen shape", [](const std::filesystem::path &) { testScreenShape(); }},
                                        });
