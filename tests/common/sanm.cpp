// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LucasArts' VIMA sound (audio/vima.h) and SANM movies (video/sanm.h), on
// data built here.
//
//   reluva-tests common.unit.sanm

#include "audio/vima.h"
#include "common/bytes.h"
#include "common/stream.h"
#include "tests/support/test.h"
#include "video/sanm.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Bytes = std::vector<uint8_t>;

// Bits from the top of each byte down, as VIMA has them.
struct TopBits {
    Bytes data;
    int used = 8;
    void put(unsigned v, int n) {
        for (int i = n - 1; i >= 0; --i) {
            if (used == 8) {
                data.push_back(0);
                used = 0;
            }
            data.back() = uint8_t(data.back() | (v >> i & 1) << (7 - used++));
        }
    }
};

void testVima() {
    // One channel from sample 100 at step 7: up by a whole step, down by a
    // quarter and an eighth of 8, then the sample itself, whose code moves
    // the step on by 6.
    TopBits bits;
    bits.put(0b0100, 4);
    bits.put(0b1001, 4);
    bits.put(0b0111, 4);
    bits.put(uint16_t(-20000), 16);
    bits.put(0b0100, 4);
    Bytes block = {0, 0, 100};
    block.insert(block.end(), bits.data.begin(), bits.data.end());
    std::vector<int16_t> out = {5};
    CHECK(audio::vimaChannels(block.data(), block.size()) == 1);
    CHECK(audio::decodeVima(block.data(), block.size(), 4, out) == 1);
    CHECK((out == std::vector<int16_t>{5, 107, 104, -20000, -19986}));
    // Asked for more than it holds, it adds nothing.
    CHECK(audio::decodeVima(block.data(), block.size(), 100, out) == 0 && out.size() == 5);

    // Two channels: the second's codes follow the first's in the same byte.
    // Step 45 is where codes grow to 5 bits, and 74 to 7.
    TopBits two;
    two.put(0b10000, 5);
    two.put(0b0000000, 7);
    two.put(0b1111111, 7);
    two.put(1234, 16);
    block = {uint8_t(~45), 0, 10, 80, 0xff, 0xff};
    block.insert(block.end(), two.data.begin(), two.data.end());
    out.clear();
    CHECK(audio::vimaChannels(block.data(), block.size()) == 2);
    CHECK(audio::decodeVima(block.data(), block.size(), 1, out) == 2);
    CHECK((out == std::vector<int16_t>{10, -1}));
    CHECK(audio::vimaChannels(block.data(), 0) == 0 && audio::decodeVima(block.data(), 5, 0, out) == 0);
}

void add16(Bytes &out, unsigned v) {
    out.push_back(uint8_t(v));
    out.push_back(uint8_t(v >> 8));
}

Bytes chunk(const std::string &tag, const Bytes &data) {
    Bytes out(tag.begin(), tag.end());
    out.resize(8);
    writeBE32(&out[4], uint32_t(data.size()));
    out.insert(out.end(), data.begin(), data.end());
    if (data.size() & 1)
        out.push_back(0);
    return out;
}

constexpr uint16_t kRed = 0xf800;
constexpr uint16_t kGreen = 0x07e0;
constexpr uint16_t kBlue = 0x001f;
constexpr uint16_t kWhite = 0xffff;

// A picture of 16 by 8: the first of the small palette green, the
// background blue, and colour 7 of the codebook white.
Bytes picture(int sequence, int kind, int turn, const Bytes &data) {
    Bytes out(0x230);
    writeLE32(&out[8], 16);
    writeLE32(&out[12], 8);
    writeLE16(&out[0x10], uint16_t(sequence));
    out[0x12] = uint8_t(kind);
    out[0x13] = uint8_t(turn);
    writeLE16(&out[0x18], kGreen);
    writeLE16(&out[0x20], kBlue);
    writeLE16(&out[0x28 + 7 * 2], kWhite);
    out.insert(out.end(), data.begin(), data.end());
    return chunk("Bl16", out);
}

// A movie of 16 by 12, so the pictures stand 2 rows down, with one-channel
// sound in its first frame.
Bytes movie(const std::vector<Bytes> &pictures) {
    Bytes header(0x426);
    writeLE16(&header[8], 16);
    writeLE16(&header[10], 12);
    writeLE32(&header[14], 66667);
    Bytes rate(8);
    writeLE32(&rate[0], 22050);
    writeLE32(&rate[4], 1);
    Bytes all = chunk("SHDR", header);
    auto append = [&](const Bytes &b) { all.insert(all.end(), b.begin(), b.end()); };
    append(chunk("FLHD", chunk("Wave", rate)));
    bool first = true;
    for (const Bytes &p : pictures) {
        // The count of samples follows a mark and another number.
        Bytes frame = first ? chunk("Wave", {0xff, 0xff, 0xff, 0xff, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 50, 0}) : Bytes();
        first = false;
        frame.insert(frame.end(), p.begin(), p.end());
        append(chunk("FRME", frame));
    }
    return chunk("SANM", all);
}

// The pixel of the picture (not the movie) as its 16-bit colour.
unsigned pixel(const sanm::Decoder &d, int x, int y) {
    const uint8_t *p = d.surface().row(y + 2) + size_t(x) * 4;
    return unsigned(p[0] >> 3 << 11 | p[1] >> 2 << 5 | p[2] >> 3);
}

void testMovie(const std::filesystem::path &tmp) {
    Bytes blocks = {0xfe};
    add16(blocks, kRed); // the left block one colour
    // The right in quarters: a glyph (a line along the top, filled up from
    // it), the small palette, the codebook, and four 2x2s of which the last
    // has a colour for each pixel.
    blocks.insert(blocks.end(), {0xff, 0xf8, 0x03});
    add16(blocks, kWhite);
    add16(blocks, kRed);
    blocks.insert(blocks.end(), {0xf9, 0xfd, 7, 0xff, 0xf9, 0xf6, 0xf7, 7, 0, 0, 7, 0xff});
    for (uint16_t c : {kRed, kGreen, kBlue, kWhite})
        add16(blocks, c);

    // The next, from the last: the left block from 8 pixels to its right;
    // the right from two frames back, which is the background.
    const Bytes moved = {0xf5, 8, 0, 0xf6};
    // Runs: 256 bytes of one value.
    const Bytes runs = {0xff, 0xff, 0xff, 0xff};
    // Half the size each way: a red column, then blue ones.
    Bytes half;
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 8; ++x)
            add16(half, x == 0 ? kRed : kBlue);

    const std::filesystem::path path = tmp / "a.snm";
    CHECK(writeFile(
        path, movie({picture(0, 2, 1, blocks), picture(1, 2, 1, moved), picture(5, 2, 1, blocks),
                     picture(6, 5, 2, runs), picture(7, 3, 0, {}), picture(8, 1, 0, half), picture(9, 2, 0, {0xfe})})));
    sanm::Decoder d;
    CHECK(d.open(path));
    CHECK(d.width() == 16 && d.height() == 12 && d.frameCount() == 7 && d.frameMicros() == 66667);
    CHECK(d.hasAudio() && d.audioRate() == 22050 && !d.audioStereo());

    CHECK(d.decodeNextFrame());
    CHECK((d.takeAudio() == std::vector<int16_t>{50, 50}) && d.takeAudio().empty());
    CHECK(d.surface().row(1)[0] == 0 && d.surface().row(1)[3] == 255); // above the picture
    CHECK(pixel(d, 0, 0) == kRed && pixel(d, 7, 7) == kRed);
    CHECK(pixel(d, 8, 0) == kWhite && pixel(d, 11, 0) == kWhite && pixel(d, 8, 1) == kRed);
    CHECK(pixel(d, 12, 0) == kGreen && pixel(d, 8, 4) == kWhite);
    CHECK(pixel(d, 12, 4) == kGreen && pixel(d, 14, 4) == kBlue);
    CHECK(pixel(d, 12, 6) == kWhite && pixel(d, 13, 6) == 0 && pixel(d, 13, 7) == kWhite);
    CHECK(pixel(d, 14, 6) == kRed && pixel(d, 15, 6) == kGreen && pixel(d, 15, 7) == kWhite);

    CHECK(d.decodeNextFrame());
    CHECK(pixel(d, 0, 0) == kWhite && pixel(d, 4, 0) == kGreen && pixel(d, 7, 7) == kWhite);
    CHECK(pixel(d, 8, 0) == kBlue && pixel(d, 15, 7) == kBlue);
    // Blocks out of their turn leave the last picture.
    CHECK(d.decodeNextFrame() && pixel(d, 0, 0) == kWhite && pixel(d, 8, 0) == kBlue);
    CHECK(d.decodeNextFrame() && pixel(d, 9, 3) == kWhite);
    // The last picture kept again.
    CHECK(d.decodeNextFrame() && pixel(d, 9, 3) == kWhite);
    // Between a red pixel and a blue one, half of each.
    CHECK(d.decodeNextFrame() && pixel(d, 0, 0) == kRed && pixel(d, 1, 7) == kRed && pixel(d, 2, 3) == 0x780f &&
          pixel(d, 3, 3) == kBlue);
    // Cut short.
    CHECK(!d.endOfVideo() && !d.decodeNextFrame() && d.endOfVideo() && !d.decodeNextFrame());

    CHECK(!d.open(tmp / "none.snm"));
    Bytes cut = movie({picture(0, 2, 1, blocks)});
    cut.resize(cut.size() - 4);
    CHECK(writeFile(path, cut) && !d.open(path));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.sanm",
                                        {
                                            {"VIMA sound", [](const std::filesystem::path &) { testVima(); }},
                                            {"movies", testMovie},
                                        });
