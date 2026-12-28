// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// 4X movies (video/fourxm.h), on frames and files built here.
//
//   reluva-tests common.unit.fourxm

#include "video/fourxm.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace reluva;

namespace {

void put32(std::vector<uint8_t> &out, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<uint8_t>(v >> (i * 8)));
}

void put16(std::vector<uint8_t> &out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v));
    out.push_back(static_cast<uint8_t>(v >> 8));
}

// Bits as the predicted frames hold them: 32-bit little-endian words, each
// filled from its top bit.
struct WordBits {
    std::vector<uint32_t> words;
    int used = 32;
    void put(const char *bits) {
        for (; *bits; ++bits) {
            if (used == 32) {
                words.push_back(0);
                used = 0;
            }
            if (*bits == '1')
                words.back() |= 1u << (31 - used);
            ++used;
        }
    }
};

// A predicted frame: its five-word header, then the bits, the 16-bit
// words, the move bytes.
std::vector<uint8_t> predicted(const WordBits &bits, const std::vector<uint16_t> &words,
                               const std::vector<uint8_t> &moves) {
    std::vector<uint8_t> out;
    put32(out, 0);
    put32(out, 0);
    put32(out, static_cast<uint32_t>(bits.words.size() * 4));
    put32(out, static_cast<uint32_t>(words.size() * 2));
    put32(out, static_cast<uint32_t>(moves.size()));
    for (uint32_t w : bits.words)
        put32(out, w);
    for (uint16_t w : words)
        put16(out, w);
    out.insert(out.end(), moves.begin(), moves.end());
    return out;
}

// One 16x16 macroblock. Symbols, Huffman-coded: block 0's DC of 8 bits
// (200), one AC of 6 bits (63) after a zero, end; blocks 1-3 a DC of 0
// bits; block 4 a DC of 2 bits (-2, so 198: one prediction runs through
// the colour blocks too); block 5 none. The expected pixels came from a
// prototype whose every frame of the game's movies matched game.exe's own
// decoder.
const std::vector<uint8_t> kIntra = {
    0x02, 0x00, 0x00, 0x00, 0xc8, 0xfd, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x0a,
    0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x16, 0x16, 0x01, 0x00, 0x00, 0x00, 0xec, 0xf8, 0x2b,
};

uint32_t fnv(const std::vector<uint16_t> &pixels) {
    uint32_t h = 2166136261u;
    for (uint16_t v : pixels)
        h = (h ^ v) * 16777619u;
    return h;
}

void testIntra() {
    std::vector<uint16_t> out(16 * 16);
    CHECK(!fourxm::decodeIntraFrame(kIntra.data(), kIntra.size(), 16, 16, out.data()));
    CHECK(out[0] == 0xf4a4 && out[1] == 0xf4a4 && out[16] == 0xf484 && out[7 * 16] == 0xd3a0);
    CHECK(out[8] == 0xe422 && out[8 * 16] == 0xe422 && out[255] == 0xe422);
    CHECK(fnv(out) == 0x02100ad5u);

    // Cut short: the symbols' table, then the bits' size past the end.
    CHECK(fourxm::decodeIntraFrame(kIntra.data(), 20, 16, 16, out.data()));
    std::vector<uint8_t> bad = kIntra;
    bad[0] = 0xff;
    CHECK(fourxm::decodeIntraFrame(bad.data(), bad.size(), 16, 16, out.data()));
    CHECK(fourxm::decodeIntraFrame(kIntra.data(), kIntra.size(), 24, 16, out.data()));
}

void testTransform() {
    // Inputs and outputs from game.exe's own transform (0x464d70), run
    // under an emulator: one coefficient on its odd part, then a busy
    // block whose products wrap at 32 bits.
    std::vector<int32_t> block(64, 0);
    block[3] = 100;
    fourxm::inverseTransform(block.data());
    const std::vector<int32_t> row0 = {29, -7, -36, -20, 19, 35, 6, -30};
    CHECK(std::equal(row0.begin(), row0.end(), block.begin()));
    CHECK(std::equal(row0.begin(), row0.end(), block.begin() + 56));

    block = {257, 185, 0,  -287, 0, 0, 0, 181, 0,    0,   0,    0, -145, 0, 0, 0,    0, -257, 0,  -25, 0, 0,
             0,   0,   0,  0,    0, 0, 0, 0,   -161, 0,   146,  0, 0,    0, 0, 0,    0, 0,    44, 0,   0, 0,
             0,   0,   34, 0,    0, 0, 0, 287, -173, 195, -232, 0, 0,    0, 0, -254, 0, 0,    0,  0};
    const std::vector<int32_t> expected = {
        -174, 444, 2,     82,   148,   -410, 1366,  -515,  -61, -396,  -159, 443,   -434, 972,   -1605, 1236,
        -49,  69,  500,   -909, 433,   -327, 1514,  -1012, 864, -436,  445,  372,   -354, 744,   -797,  157,
        -668, 391, -766,  442,  58,    616,  -570,  1179,  796, -1561, 2443, -2253, 2584, -1974, 2441,  -2332,
        -570, 634, -1374, 2105, -1787, 2147, -2963, 2174,  422, -301,  1034, -1181, 1273, -827,  740,   -427};
    fourxm::inverseTransform(block.data());
    CHECK(block == expected);
}

void testPredicted() {
    // 8x16: the top block split into halves, the upper copied, the lower
    // skipped; the bottom block copied from a row up, plus 0x8000.
    std::vector<uint16_t> previous(8 * 16);
    for (size_t i = 0; i < previous.size(); ++i)
        previous[i] = static_cast<uint16_t>(i);
    previous[56] = 0x9000;
    std::vector<uint16_t> out(8 * 16, 0xaaaa);
    WordBits bits;
    bits.put("10"
             "0"
             "1110");  // split; copy; skip
    bits.put("11110"); // copy and add
    // Moves 0 (none) and 1 (a row up).
    auto data = predicted(bits, {0x8000}, {0, 1});
    CHECK(!fourxm::decodePredictedFrame(data.data(), data.size(), 8, 16, previous.data(), out.data()));
    CHECK(out[0] == 0 && out[31] == 31 && out[32] == 0xaaaa && out[63] == 0xaaaa);
    // The add is 32 bits over two pixels: 0x9000 + 0x8000 carries into
    // its neighbour.
    CHECK(out[64] == 0x1000 && out[65] == static_cast<uint16_t>(57 + 0x8001));
    CHECK(out[66] == static_cast<uint16_t>(58 + 0x8000) && out[127] == static_cast<uint16_t>(119 + 0x8000));

    // Down to a pair of pixels, given a colour each; the rest skipped.
    std::vector<uint16_t> pair(8 * 8, 0x5555);
    WordBits deep;
    deep.put("10"
             "110"
             "10"
             "110"
             "10");   // 8x8 > 8x4 > 4x4 > 4x2 > 2x2 > 2x1
    deep.put("1111"); // two colours
    deep.put("10"
             "1110"
             "1110"
             "1110"
             "1110");
    data = predicted(deep, {0x1234, 0x5678}, {});
    CHECK(!fourxm::decodePredictedFrame(data.data(), data.size(), 8, 8, previous.data(), pair.data()));
    CHECK(pair[0] == 0x1234 && pair[1] == 0x5678 && pair[2] == 0x5555 && pair[8] == 0x5555);

    // A move outside the picture, and bits that run out.
    WordBits outside;
    outside.put("0");
    data = predicted(outside, {}, {1});
    CHECK(fourxm::decodePredictedFrame(data.data(), data.size(), 8, 8, previous.data(), pair.data()));
    data = predicted(WordBits{}, {}, {});
    CHECK(fourxm::decodePredictedFrame(data.data(), data.size(), 8, 8, previous.data(), pair.data()));
}

void testAdpcm() {
    // Step 7: 7 adds (3 + 7 * 7) / 8 = 6 and moves the index 8 on; at step
    // 16, 15 takes (8 + 7 * 16) / 8 = 15 off; at step 34, 0 takes 17 / 8.
    std::vector<uint8_t> mono;
    put16(mono, 0);
    put16(mono, 0);
    put32(mono, 0x0f7);
    std::vector<int16_t> out;
    CHECK(!fourxm::decodeAdpcm(mono.data(), mono.size(), 3, false, out));
    CHECK(out.size() == 3 && out[0] == 6 && out[1] == -9 && out[2] == -7);

    // The sample wraps at 16 bits, as the game's does.
    mono[0] = 0xff;
    mono[1] = 0x7f;
    out.clear();
    CHECK(!fourxm::decodeAdpcm(mono.data(), mono.size(), 1, false, out));
    CHECK(out.size() == 1 && out[0] == -32763);

    // Stereo: both first samples, both indices, the left's nibbles, then
    // the right's from the next word.
    std::vector<uint8_t> stereo;
    put16(stereo, 0);
    put16(stereo, 100);
    put16(stereo, 0);
    put16(stereo, 0);
    put32(stereo, 0x7);
    put32(stereo, 0x8);
    out.clear();
    CHECK(!fourxm::decodeAdpcm(stereo.data(), stereo.size(), 1, true, out));
    CHECK(out.size() == 2 && out[0] == 6 && out[1] == 100);

    CHECK(fourxm::decodeAdpcm(mono.data(), 6, 9, false, out));
}

// A chunk: tag, size, data, padded to an even size.
void chunk(std::vector<uint8_t> &out, const char *tag, const std::vector<uint8_t> &data) {
    out.insert(out.end(), tag, tag + 4);
    put32(out, static_cast<uint32_t>(data.size()));
    out.insert(out.end(), data.begin(), data.end());
    if (data.size() & 1)
        out.push_back(0);
}

std::vector<uint8_t> list(const char *kind, const std::vector<uint8_t> &body) {
    std::vector<uint8_t> data(kind, kind + 4);
    data.insert(data.end(), body.begin(), body.end());
    std::vector<uint8_t> out;
    chunk(out, "LIST", data);
    return out;
}

// A chunk's data after its track's number, 0.
std::vector<uint8_t> withTrack(const std::vector<uint8_t> &data) {
    std::vector<uint8_t> out(4 + data.size(), 0);
    std::copy(data.begin(), data.end(), out.begin() + 4);
    return out;
}

void testMovie() {
    std::vector<uint8_t> head;
    std::vector<uint8_t> info;
    std::vector<uint8_t> rate;
    put32(rate, 0);
    put32(rate, 0x41c80000); // 25.0f
    chunk(info, "std_", rate);
    head = list("HNFO", info);
    std::vector<uint8_t> vtrk(68, 0);
    vtrk[28] = 16;
    vtrk[32] = 16;
    std::vector<uint8_t> strk(40, 0);
    strk[4] = 1;
    strk[28] = 1;
    strk[32] = 0x22;
    strk[33] = 0x56; // 22050
    strk[36] = 16;
    std::vector<uint8_t> vt;
    chunk(vt, "vtrk", vtrk);
    std::vector<uint8_t> st;
    chunk(st, "strk", strk);
    // A second sound track, numbered 7: PCM at 11025.
    std::vector<uint8_t> strk7(40, 0);
    strk7[0] = 7;
    strk7[28] = 1;
    strk7[32] = 0x11;
    strk7[33] = 0x2b;
    strk7[36] = 16;
    chunk(st, "strk", strk7);
    std::vector<uint8_t> tracks = list("VTRK", vt);
    const std::vector<uint8_t> strkList = list("STRK", st);
    tracks.insert(tracks.end(), strkList.begin(), strkList.end());
    const std::vector<uint8_t> trk = list("TRK_", tracks);
    head.insert(head.end(), trk.begin(), trk.end());

    // Frame 0: the macroblock and two samples; frames 1 and 2: frame 2's
    // picture in two pieces, its first block filled, the rest copied.
    std::vector<uint8_t> f0;
    chunk(f0, "ifrm", withTrack(kIntra));
    std::vector<uint8_t> sound;
    put32(sound, 4);
    put16(sound, 0);
    put16(sound, 0);
    put32(sound, 0x77);
    chunk(f0, "snd_", withTrack(sound));
    std::vector<uint8_t> sound7;
    put32(sound7, 7); // the track's number, then the size
    put32(sound7, 2);
    put16(sound7, 0x1234);
    chunk(f0, "snd_", sound7);
    WordBits bits;
    bits.put("11111"
             "0"
             "0"
             "0");
    const std::vector<uint8_t> whole = predicted(bits, {0x1234}, {0, 0, 0});
    std::vector<uint8_t> f1;
    std::vector<uint8_t> f2;
    for (int part = 0; part < 2; ++part) {
        std::vector<uint8_t> piece;
        put32(piece, 2);
        put32(piece, static_cast<uint32_t>(whole.size()));
        const size_t half = whole.size() / 2;
        piece.insert(piece.end(), whole.begin() + (part ? half : 0), part ? whole.end() : whole.begin() + half);
        chunk(part ? f2 : f1, "cfrm", withTrack(piece));
    }
    std::vector<uint8_t> movi;
    for (const auto *f : {&f0, &f1, &f2}) {
        const std::vector<uint8_t> fram = list("FRAM", *f);
        movi.insert(movi.end(), fram.begin(), fram.end());
    }
    std::vector<uint8_t> body = list("HEAD", head);
    const std::vector<uint8_t> moviList = list("MOVI", movi);
    body.insert(body.end(), moviList.begin(), moviList.end());
    std::vector<uint8_t> riff;
    const std::vector<uint8_t> top = [&] {
        std::vector<uint8_t> d = {'4', 'X', 'M', 'V'};
        d.insert(d.end(), body.begin(), body.end());
        return d;
    }();
    chunk(riff, "RIFF", top);

    fourxm::Decoder movie;
    CHECK(!movie.open(riff));
    CHECK(movie.width() == 16 && movie.height() == 16 && movie.frameCount() == 3);
    CHECK(movie.frameRate() == 25.0f && movie.hasAudio() && movie.audioRate() == 22050 && !movie.audioStereo());
    CHECK(!movie.decodeNextFrame());
    CHECK(movie.picture()[0] == 0xf4a4);
    const std::vector<int16_t> samples = movie.takeAudio();
    CHECK(samples.size() == 2 && samples[0] == 6 && samples[1] == 21);
    CHECK(!movie.decodeNextFrame());
    CHECK(movie.picture()[0] == 0xf4a4); // still in pieces
    CHECK(!movie.decodeNextFrame());
    CHECK(movie.picture()[0] == 0x1234 && movie.picture()[8] == 0xe422 && movie.endOfVideo());
    Surface surface;
    movie.toSurface(surface);
    CHECK(surface.w == 16 && surface.pixels[0] == 0x10 && surface.pixels[1] == 0x45 && surface.pixels[2] == 0xa5);

    // The second sound track, by its place; its chunks by its number. Past the last, none.
    CHECK(!movie.open(riff, 1) && movie.hasAudio() && movie.audioRate() == 11025);
    CHECK(!movie.decodeNextFrame());
    CHECK(movie.takeAudio() == std::vector<int16_t>({0x1234}));
    CHECK(!movie.open(riff, 2) && !movie.hasAudio());

    CHECK(movie.open(std::vector<uint8_t>(riff.begin(), riff.begin() + 12)));
    riff[8] = 'X';
    CHECK(movie.open(riff));
}

} // namespace

static const test::Suite kSuite("common.unit.fourxm",
                                {
                                    {"intra frame", [](const std::filesystem::path &) { testIntra(); }},
                                    {"transform", [](const std::filesystem::path &) { testTransform(); }},
                                    {"predicted frame", [](const std::filesystem::path &) { testPredicted(); }},
                                    {"adpcm", [](const std::filesystem::path &) { testAdpcm(); }},
                                    {"movie", [](const std::filesystem::path &) { testMovie(); }},
                                });
