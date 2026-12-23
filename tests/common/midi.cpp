// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows 3.1's sound files: Microsoft ADPCM, A-law and mu-law WAVs, and
// Creative Voice files.
//
//   reluva-tests common.unit.midi

#include "audio/decode.h"
#include "audio/voc.h"
#include "audio/wav.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <string_view>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::audio;

namespace {

using Bytes = std::vector<uint8_t>;

void put(Bytes &b, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i)
        b.push_back(uint8_t(v >> (8 * i)));
}

void put(Bytes &b, std::string_view text) {
    b.insert(b.end(), text.begin(), text.end());
}

Bytes wav(int tag, int channels, int blockAlign, int bits, const Bytes &data) {
    Bytes b;
    put(b, "RIFF");
    put(b, 0, 4);
    put(b, "WAVEfmt ");
    put(b, 16, 4);
    put(b, uint32_t(tag), 2);
    put(b, uint32_t(channels), 2);
    put(b, 8000, 4);
    put(b, 8000, 4);
    put(b, uint32_t(blockAlign), 2);
    put(b, uint32_t(bits), 2);
    put(b, "data");
    put(b, uint32_t(data.size()), 4);
    b.insert(b.end(), data.begin(), data.end());
    return b;
}

void testWavFormats() {
    // G.711's ends and middles, from its tables.
    CHECK(decodeALaw(0xd5) == 8 && decodeALaw(0x55) == -8 && decodeALaw(0xaa) == 32256 && decodeALaw(0x2a) == -32256);
    CHECK(decodeMuLaw(0xff) == 0 && decodeMuLaw(0x7f) == 0 && decodeMuLaw(0x80) == 32124 && decodeMuLaw(0) == -32124);
    Sound s;
    CHECK(!decodeSound(wav(kWaveMuLaw, 2, 2, 8, {0x80, 0x00}), s));
    CHECK(s.frames() == 1 && s.samples[1] == -32124 && std::string_view(formatName(s.format)) == "mu-law");

    // Microsoft ADPCM, the pair 256, 0 (each sample from the last): the
    // block starts with the older sample; then codes 1 and -1 at step 16,
    // which shrinks to its least, 16.
    const Bytes block = {0, 16, 0, 100, 0, 50, 0, 0x1f};
    CHECK(!decodeSound(wav(kWaveMSADPCM, 1, 8, 4, block), s));
    CHECK(s.samples == std::vector<int16_t>({50, 100, 116, 100}));
    // Stereo: every field for the left and then the right.
    const Bytes stereo = {0, 0, 16, 0, 32, 0, 100, 0, 200, 0, 50, 0, 60, 0, 0x11};
    CHECK(!decodeSound(wav(kWaveMSADPCM, 2, 15, 4, stereo), s));
    CHECK(s.samples == std::vector<int16_t>({50, 60, 100, 200, 116, 232}));
    // A step that only grows, as damage can make it, stays in range.
    Bytes growing = {0, 0xff, 0x7f, 0xff, 0x7f, 0xff, 0x7f};
    growing.resize(200, 0x88);
    CHECK(!decodeWav(wav(kWaveMSADPCM, 1, 200, 4, growing), s) && s.samples.back() == -32768);
    CHECK(decodeWav(wav(kWaveMSADPCM, 1, 8, 4, {7, 16, 0, 0, 0, 0, 0, 0}), s)); // there's no pair 7
    CHECK(decodeWav(wav(kWaveMSADPCM, 1, 6, 4, block), s));                     // blocks smaller than their header
}

Bytes voc(const std::vector<std::pair<int, Bytes>> &blocks) {
    Bytes b;
    put(b, "Creative Voice File\x1a");
    put(b, 26, 2);
    put(b, 0x010a, 2);
    put(b, 0x1129, 2);
    for (const auto &[type, data] : blocks) {
        put(b, uint32_t(type), 1);
        put(b, uint32_t(data.size()), 3);
        b.insert(b.end(), data.begin(), data.end());
    }
    put(b, 0, 1);
    return b;
}

void testVoc() {
    // A time constant of 156 is 10,000 Hz; then more of the same, and
    // silence at half the rate, 2 samples of it.
    Sound s;
    CHECK(!decodeSound(voc({{1, {156, 0, 0x80, 0xc0}}, {2, {0x40}}, {3, {1, 0, 56}}}), s));
    CHECK(s.rate == 10000 && s.channels == 1 && s.sourceBits == 8);
    CHECK(s.samples == std::vector<int16_t>({0, 0x4000, -0x4000, 0, 0, 0, 0}));
    // Repeated twice more; and for ever.
    CHECK(!decodeVoc(voc({{6, {2, 0}}, {1, {156, 0, 0x90}}, {7, {}}}), s) && s.samples.size() == 3 && !s.loopEnd);
    CHECK(!decodeVoc(voc({{1, {156, 0, 0x80}}, {6, {0xff, 0xff}}, {2, {0x90, 0xa0}}, {7, {}}, {2, {0}}}), s));
    CHECK(s.samples.size() == 3 && s.loopStart == 1 && s.loopEnd == 3);
    // The newer block: 16-bit stereo. And stereo by an extended block.
    CHECK(!decodeVoc(voc({{9, {0x44, 0xac, 0, 0, 16, 2, 4, 0, 0, 0, 0, 0, 1, 0, 2, 0}}}), s));
    CHECK(s.rate == 44100 && s.channels == 2 && s.samples == std::vector<int16_t>({1, 2}));
    CHECK(!decodeVoc(voc({{8, {0x00, 0xce, 0, 1}}, {1, {0, 0, 0x80, 0x80}}}), s) && s.channels == 2 && s.rate == 10000);
    // Creative's ADPCM, a changing rate, cut-short blocks, no sound.
    CHECK(decodeVoc(voc({{1, {156, 1, 0}}}), s));
    CHECK(decodeVoc(voc({{1, {156, 0, 0}}, {1, {100, 0, 0}}}), s));
    CHECK(decodeVoc(voc({{1, {156}}}), s) && decodeVoc(voc({{3, {1}}}), s) && decodeVoc(voc({}), s));
    CHECK(decodeVoc(voc({{3, {0xff, 0xff, 0}}, {6, {0xfe, 0xff}}, {3, {0xff, 0xff, 0}}, {7, {}}}), s));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.midi",
                                        {
                                            {"WAV formats", [](const std::filesystem::path &) { testWavFormats(); }},
                                            {"VOC files", [](const std::filesystem::path &) { testVoc(); }},
                                        });
