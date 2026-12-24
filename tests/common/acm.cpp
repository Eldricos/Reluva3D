// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The ADPCM codecs, and the Audio Compression Manager as a program calls
// it: its drivers and formats found, and waves converted.
//
//   reluva-tests common.unit.acm

#include "audio/adpcm.h"
#include "audio/wav.h"
#include "common/maths.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

// Two tones, the right channel's higher and quieter.
std::vector<int16_t> tones(size_t frames, int channels) {
    std::vector<int16_t> out;
    for (size_t i = 0; i < frames; ++i)
        for (int c = 0; c < channels; ++c)
            out.push_back(int16_t((c ? 4000 : 9000) * maths::sin(double(i) * (c ? 0.09 : 0.05))));
    return out;
}

// The loudness of what's wrong with `got`, against that of `wanted`.
double noise(const std::vector<int16_t> &wanted, const std::vector<int16_t> &got) {
    double off = 0;
    double all = 0;
    for (size_t i = 0; i < std::min(wanted.size(), got.size()); ++i) {
        off += maths::pow(double(wanted[i]) - got[i], 2);
        all += maths::pow(double(wanted[i]), 2);
    }
    return std::sqrt(off / all);
}

void testCodecs() {
    // Microsoft's, worked by hand from its description: predictor 1 (twice
    // the last less the one before), step 16, 100 then 110, then the codes
    // 1, -1, 7 and -8, each of which changes the step.
    const std::vector<uint8_t> block = {1, 16, 0, 110, 0, 100, 0, 0x1f, 0x78};
    audio::Sound s;
    CHECK(!audio::decodeMsAdpcm(block.data(), block.size(), 1, 8000, 9, 0, audio::msAdpcmPredictors(), s));
    CHECK((s.samples == std::vector<int16_t>{100, 110, 136, 146, 268, 86}));
    const std::vector<uint8_t> bad = {7, 16, 0, 0, 0, 0, 0};
    CHECK(audio::decodeMsAdpcm(bad.data(), bad.size(), 1, 8000, 7, 0, audio::msAdpcmPredictors(), s));

    CHECK(audio::msAdpcmBlockFrames(1, 256) == 500 && audio::msAdpcmBlockFrames(2, 1024) == 1012);
    CHECK(audio::imaBlockFrames(1, 256) == 505 && audio::imaBlockFrames(2, 1024) == 1017);
    for (const int channels : {1, 2}) {
        const std::vector<int16_t> in = tones(1500, channels);
        const std::vector<uint8_t> ms = audio::encodeMsAdpcm(in.data(), 1500, channels, 256);
        const std::vector<uint8_t> ima = audio::encodeImaAdpcm(in.data(), 1500, channels, 256);
        CHECK(!audio::decodeMsAdpcm(ms.data(), ms.size(), channels, 8000, 256, 1500, audio::msAdpcmPredictors(), s));
        CHECK(s.samples.size() == in.size() && noise(in, s.samples) < 0.02);
        CHECK(!audio::decodeImaAdpcm(ima.data(), ima.size(), channels, 8000, 256, 1500, s));
        CHECK(s.samples.size() == in.size() && noise(in, s.samples) < 0.05);
    }
}

// A WAV file of Microsoft ADPCM, with a predictor of its own, an eighth.
void testWavFile() {
    std::vector<uint8_t> b;
    const auto put = [&b](uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i)
            b.push_back(uint8_t(v >> (8 * i)));
    };
    const auto tag = [&b](const char *t) { b.insert(b.end(), t, t + 4); };
    tag("RIFF");
    put(0, 4);
    tag("WAVE");
    tag("fmt ");
    put(54, 4);
    for (const uint32_t v : {2u, 1u})
        put(v, 2);
    put(8000, 4);
    put(8000, 4);
    for (const uint32_t v : {8u,   4u,  36u,  4u, 8u,   256u,    0u,   512u,    0xff00u, 0u, 0u,
                             192u, 64u, 240u, 0u, 460u, 0xff30u, 392u, 0xff18u, 128u,    0u})
        put(v, 2);
    tag("data");
    put(8, 4);
    b.insert(b.end(), {7, 16, 0, 200, 0, 50, 0, 0x01});
    audio::Sound s;
    CHECK(!audio::decodeWav(b, s) && s.format == 2 && s.rate == 8000);
    CHECK((s.samples == std::vector<int16_t>{50, 200, 100, 66}));
}

struct Program : test::ComProgram {
    x86::MediaLibraries media{process, {}};
    uint32_t acm(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0xffffffff;
        CHECK(!cpu.call(process.provided("MSACM32.dll", name), args, r));
        return r;
    }
    uint32_t pcm(int channels, int rate, int bits) {
        const uint32_t f = memory(50);
        cpu.write32(f, uint32_t(channels) << 16 | 1);
        cpu.write32(f + 4, uint32_t(rate));
        cpu.write32(f + 8, uint32_t(rate * channels * bits / 8));
        cpu.write32(f + 12, uint32_t(bits) << 16 | uint32_t(channels * bits / 8));
        return f;
    }
    // Converts, in a stream of its own, into as much as acmStreamSize says it needs.
    std::vector<uint8_t> convert(uint32_t from, uint32_t to, const std::vector<uint8_t> &data, uint32_t flags = 0x34) {
        const uint32_t out = memory(4);
        CHECK(acm("acmStreamOpen", {0, 0, from, to, 0, 0, 0, 1}) == 0);
        CHECK(acm("acmStreamOpen", {out, 0, from, to, 0, 0, 0, 0}) == 0);
        const uint32_t stream = cpu.read32(out);
        CHECK(acm("acmStreamSize", {stream, uint32_t(data.size()), out, 0}) == 0);
        const uint32_t room = cpu.read32(out);
        const uint32_t header = memory(84);
        const uint32_t source = memory(uint32_t(data.size()));
        const uint32_t made = memory(room);
        std::copy(data.begin(), data.end(), cpu.memory().data() + source);
        cpu.write32(header, 84);
        cpu.write32(header + 12, source);
        cpu.write32(header + 16, uint32_t(data.size()));
        cpu.write32(header + 28, made);
        cpu.write32(header + 32, room);
        CHECK(acm("acmStreamConvert", {stream, header, flags}) == 514);
        CHECK(acm("acmStreamPrepareHeader", {stream, header, 0}) == 0);
        CHECK(acm("acmStreamConvert", {stream, header, flags}) == 0);
        CHECK(cpu.read32(header + 4) == 0x30000);
        used = cpu.read32(header + 20);
        const uint8_t *at = cpu.memory().data() + made;
        const std::vector<uint8_t> result(at, at + cpu.read32(header + 36));
        CHECK(acm("acmStreamUnprepareHeader", {stream, header, 0}) == 0);
        CHECK(acm("acmStreamClose", {stream, 0}) == 0 && acm("acmStreamClose", {stream, 0}) == 5);
        return result;
    }
    uint32_t used = 0;
};

std::vector<uint8_t> bytesOf(const std::vector<int16_t> &samples) {
    std::vector<uint8_t> out;
    for (const int16_t s : samples) {
        out.push_back(uint8_t(s));
        out.push_back(uint8_t(s >> 8));
    }
    return out;
}
std::vector<int16_t> samplesOf(const std::vector<uint8_t> &bytes) {
    std::vector<int16_t> out;
    for (size_t i = 0; i + 1 < bytes.size(); i += 2)
        out.push_back(int16_t(bytes[i] | bytes[i + 1] << 8));
    return out;
}

void testFormats() {
    Program p;
    const uint32_t out = p.memory(4);
    CHECK(p.acm("acmGetVersion", {}) >= 0x03320000);
    CHECK(p.acm("acmMetrics", {0, 50, out}) == 0 && p.cpu.read32(out) == 50);
    std::vector<std::string> names;
    p.process.provideStdcall("TEST.dll", "Driver", 3, [&](x86::Cpu &c) {
        CHECK(c.arg(1) == 7);
        const uint32_t details = p.memory(920);
        c.write32(details, 920);
        CHECK(p.acm("acmDriverDetailsA", {c.arg(0), details, 0}) == 0);
        names.push_back(c.string(details + 40));
        return 1u;
    });
    CHECK(p.acm("acmDriverEnum", {p.process.provided("TEST.dll", "Driver"), 7, 0}) == 0);
    CHECK((names == std::vector<std::string>{"PCM Converter", "MS-ADPCM", "IMA-ADPCM"}));

    const uint32_t tag = p.memory(72);
    p.cpu.write32(tag, 72);
    p.cpu.write32(tag + 8, 2);
    CHECK(p.acm("acmFormatTagDetailsA", {0, tag, 1}) == 0 && p.cpu.read32(tag + 12) == 50 &&
          p.cpu.read32(tag + 20) == 8);
    p.cpu.write32(tag + 8, 0x55); // MP3
    CHECK(p.acm("acmFormatTagDetailsA", {0, tag, 1}) == 512);

    // The formats stereo of 22,050 Hz and 16 bits may be compressed to.
    int found = 0;
    const uint32_t format = p.pcm(2, 22050, 16);
    const uint32_t details = p.memory(152);
    p.cpu.write32(details, 152);
    p.cpu.write32(details + 16, format);
    p.cpu.write32(details + 20, 50);
    p.process.provideStdcall("TEST.dll", "Format", 4, [&](x86::Cpu &c) {
        if (c.read32(c.arg(1) + 8) != 1) {
            ++found;
            CHECK(c.string(c.arg(1) + 24) == "22.050 kHz, 4 Bit, Stereo" && c.read16(format + 12) == 1024);
        }
        return 1u;
    });
    CHECK(p.acm("acmFormatEnumA", {0, details, p.process.provided("TEST.dll", "Format"), 0, 0x100000}) == 0 &&
          found == 2);
    // No codec has 16 bits.
    p.cpu.write16(format + 14, 16);
    CHECK(p.acm("acmFormatSuggest", {0, p.pcm(1, 8000, 16), format, 50, 0x90000}) == 512);
}

void testConversion() {
    Program p;
    const std::vector<int16_t> in = tones(2200, 2);
    const uint32_t pcm = p.pcm(2, 22050, 16);
    for (const uint32_t tag : {2u, 0x11u}) {
        // The compressed format suggested, a wave made of it, and back.
        const uint32_t packed = p.memory(50);
        p.cpu.write16(packed, uint16_t(tag));
        CHECK(p.acm("acmFormatSuggest", {0, pcm, packed, 50, 0x10000}) == 0);
        CHECK(p.cpu.read16(packed + 14) == 4 && p.cpu.read32(packed + 4) == 22050);
        const std::vector<uint8_t> small = p.convert(pcm, packed, bytesOf(in));
        CHECK(p.used == 8800 && small.size() == 3 * 1024);
        // Whole blocks only: what's left is for the next time.
        CHECK(p.convert(pcm, packed, bytesOf(in), 0x4).size() == 2 * 1024 && p.used < 8800);
        const uint32_t back = p.memory(18);
        CHECK(p.acm("acmFormatSuggest", {0, packed, back, 18, 0}) == 0 && p.cpu.read16(back + 14) == 16);
        const std::vector<int16_t> got = samplesOf(p.convert(packed, back, small));
        CHECK(got.size() >= in.size() && noise(in, got) < 0.05);
        // Not to another rate at once.
        CHECK(p.acm("acmStreamOpen", {0, 0, packed, p.pcm(2, 11025, 16), 0, 0, 0, 1}) == 512);
    }
    // PCM's own: half the rate, one channel, 8 bits.
    std::vector<int16_t> level;
    for (int i = 0; i < 1000; ++i)
        level.insert(level.end(), {4096, 8192});
    const std::vector<uint8_t> small = p.convert(pcm, p.pcm(1, 11025, 8), bytesOf(level));
    CHECK(small == std::vector<uint8_t>(500, 128 + 24));
    CHECK(samplesOf(p.convert(p.pcm(1, 11025, 8), pcm, small)) == std::vector<int16_t>(2000, 6144));
}

// A stream that tells a function of its start, each buffer done, and its end.
void testCallback() {
    Program p;
    std::vector<uint32_t> told;
    p.process.provideStdcall("TEST.dll", "Told", 5, [&](x86::Cpu &c) {
        told.push_back(c.arg(1));
        CHECK(c.arg(2) == 9);
        return 0u;
    });
    const uint32_t out = p.memory(4);
    const uint32_t format = p.pcm(1, 8000, 16);
    CHECK(p.acm("acmStreamOpen", {out, 0, format, format, 0, p.process.provided("TEST.dll", "Told"), 9, 0x30002}) == 0);
    const uint32_t stream = p.cpu.read32(out);
    const uint32_t header = p.memory(84);
    p.cpu.write32(header, 84);
    p.cpu.write32(header + 12, format);
    p.cpu.write32(header + 16, 16);
    p.cpu.write32(header + 28, p.memory(16));
    p.cpu.write32(header + 32, 16);
    CHECK(p.acm("acmStreamPrepareHeader", {stream, header, 0}) == 0);
    CHECK(p.acm("acmStreamConvert", {stream, header, 0}) == 0 && p.cpu.read32(header + 36) == 16);
    CHECK(p.acm("acmStreamPrepareHeader", {stream, header, 0}) == 0 && p.cpu.read32(header + 4) == 0x30000);
    CHECK(p.acm("acmStreamClose", {stream, 0}) == 0);
    CHECK((told == std::vector<uint32_t>{0x3d4, 0x3d6, 0x3d5}));
}

test::Case plain(const char *name, void (*function)()) {
    return {name, [function](const std::filesystem::path &) { function(); }};
}

const test::Suite kSuite("common.unit.acm",
                         {plain("codecs", testCodecs), plain("wav file", testWavFile), plain("formats", testFormats),
                          plain("conversion", testConversion), plain("callback", testCallback)});

} // namespace
