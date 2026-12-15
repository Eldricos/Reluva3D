// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GSM 06.10 (audio/gsm610.h): Microsoft's packing of two frames, and three
// made-up blocks decoded against the values libgsm gives for them (through
// FFmpeg's libgsm_ms; its own gsm_ms decoder differs where samples clip).
//
//   reluva-tests common.unit.gsm610

#include "audio/decode.h"
#include "audio/gsm610.h"
#include "audio/sound.h"
#include "audio/wav.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using audio::Gsm610Decoder;

namespace {

// Three blocks of bytes from a linear congruential generator.
std::vector<uint8_t> madeUpBlocks() {
    std::vector<uint8_t> out;
    uint32_t x = 12345;
    for (size_t i = 0; i < 3 * Gsm610Decoder::kMsBlockBytes; ++i) {
        x = x * 1103515245u + 12345u;
        out.push_back(uint8_t(x >> 16));
    }
    return out;
}

uint64_t fnv1a(const std::vector<int16_t> &samples) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (int16_t s : samples)
        for (int shift : {0, 8}) {
            h ^= uint8_t(uint16_t(s) >> shift);
            h *= 0x100000001b3ull;
        }
    return h;
}

void testPacking() {
    // Each parameter written low bit first, in the frame's order, the
    // second frame straight after the first's 260 bits.
    std::array<Gsm610Decoder::Frame, 2> frames{};
    std::vector<uint8_t> block(Gsm610Decoder::kMsBlockBytes, 0);
    size_t bit = 0;
    int counter = 0;
    const auto put = [&](int &field, int bits) {
        field = (counter++ * 37 + 11) & ((1 << bits) - 1);
        for (int i = 0; i < bits; ++i, ++bit)
            if (field >> i & 1)
                block[bit / 8] |= uint8_t(1 << (bit % 8));
    };
    constexpr int kLarBits[8] = {6, 6, 5, 5, 4, 4, 3, 3};
    for (Gsm610Decoder::Frame &f : frames) {
        for (int i = 0; i < 8; ++i)
            put(f.larc[i], kLarBits[i]);
        for (auto &s : f.subframes) {
            put(s.nc, 7);
            put(s.bc, 2);
            put(s.mc, 2);
            put(s.xmaxc, 6);
            for (int &x : s.xmc)
                put(x, 3);
        }
    }
    CHECK(bit == 520);
    const auto read = Gsm610Decoder::unpackMsBlock(block.data());
    for (size_t n = 0; n < 2; ++n) {
        for (int i = 0; i < 8; ++i)
            CHECK(read[n].larc[i] == frames[n].larc[i]);
        for (int k = 0; k < 4; ++k) {
            const auto &a = read[n].subframes[k];
            const auto &b = frames[n].subframes[k];
            CHECK(a.nc == b.nc && a.bc == b.bc && a.mc == b.mc && a.xmaxc == b.xmaxc);
            for (int i = 0; i < 13; ++i)
                CHECK(a.xmc[i] == b.xmc[i]);
        }
    }
}

void testDecoding() {
    const std::vector<uint8_t> blocks = madeUpBlocks();
    Gsm610Decoder decoder;
    std::vector<int16_t> out(3 * Gsm610Decoder::kMsBlockSamples);
    for (size_t i = 0; i < 3; ++i)
        decoder.decodeMsBlock(blocks.data() + i * Gsm610Decoder::kMsBlockBytes,
                              out.data() + i * Gsm610Decoder::kMsBlockSamples);
    CHECK(fnv1a(out) == 0xf25fe8864a6c0a26ull);
    CHECK(out[160] == 20000 && out[161] == 17976 && out[166] == -4000);
    CHECK(out[320] == -3184 && out[321] == -26336 && out[959] == -32768);
    // After reset() it's as a new decoder: the first block again.
    decoder.reset();
    std::vector<int16_t> again(Gsm610Decoder::kMsBlockSamples);
    decoder.decodeMsBlock(blocks.data(), again.data());
    CHECK(std::equal(again.begin(), again.end(), out.begin()));
}

void testWav() {
    // WAVEFORMATEX with GSM's 2 extra bytes (samples a block), a "fact"
    // of 900 samples, short of the blocks' 960.
    const std::vector<uint8_t> blocks = madeUpBlocks();
    std::vector<uint8_t> wav;
    const auto put = [&](uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i)
            wav.push_back(uint8_t(v >> (8 * i)));
    };
    const auto tag = [&](const char *four) { wav.insert(wav.end(), four, four + 4); };
    tag("RIFF");
    put(4 + 8 + 20 + 8 + 4 + 8 + uint32_t(blocks.size()), 4);
    tag("WAVE");
    tag("fmt ");
    put(20, 4);
    put(0x31, 2);
    put(1, 2);
    put(8000, 4);
    put(1625, 4);
    put(65, 2);
    put(0, 2);
    put(2, 2);
    put(320, 2);
    tag("fact");
    put(4, 4);
    put(900, 4);
    tag("data");
    put(uint32_t(blocks.size()), 4);
    wav.insert(wav.end(), blocks.begin(), blocks.end());
    audio::Sound sound;
    CHECK(!audio::decodeWav(wav, sound));
    CHECK(sound.rate == 8000 && sound.channels == 1 && sound.format == 0x31);
    CHECK(sound.samples.size() == 900 && sound.samples[160] == 20000 && sound.samples[321] == -26336);
    CHECK(std::string(audio::formatName(sound.format)) == "GSM 6.10");
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.gsm610", {
                                     {"Microsoft's packing", [](const std::filesystem::path &) { testPacking(); }},
                                     {"decoding", [](const std::filesystem::path &) { testDecoding(); }},
                                     {"WAV files", [](const std::filesystem::path &) { testWav(); }},
                                 });
