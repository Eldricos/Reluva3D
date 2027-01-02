// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// James Bond 007: Nightfire's music decoded natively, without the game:
// vorbisfile.dll's three calls stood in for, with a made-up tone as the
// stream a program's callback reads, and what the program reads back.
// How the samples differ from the game's own decoder's is measured with
// the game (docs/engines/nightfire/KNOWN_DIFFERENCES.md).
//
//   reluva-tests nightfire.unit.music

#include "audio/compressed.h"
#include "audio/sound.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "engines/nightfire/host/vorbis_file.h"
#include "tests/common/data/tone440_ogg.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

using namespace reluva;
using x86::Cpu;

namespace {

constexpr uint32_t kInvalid = uint32_t(-131);
constexpr uint32_t kNotVorbis = uint32_t(-132);

// A process with the stand-ins, and a program's callbacks over `stream`.
struct Program {
    Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    nightfire::VorbisFile music;
    std::vector<uint8_t> stream;
    size_t at = 0;
    uint32_t read = 0;
    uint32_t others = 0; // seek, close and tell, which aren't to be called
    uint32_t otherCalls = 0;
    uint32_t vf = 0;
    uint32_t buffer = 0;

    explicit Program(std::vector<uint8_t> bytes) : stream(std::move(bytes)) {
        music.provide(process);
        // read_func(ptr, size, nmemb, datasource), giving at most 1000
        // bytes a call, as a program's might.
        read = cpu.addNative("read", [this](Cpu &c) {
            CHECK(c.arg(1) == 1 && c.arg(3) == 0x1234);
            const size_t n = std::min<size_t>({c.arg(2), stream.size() - at, 1000});
            std::copy_n(stream.begin() + std::ptrdiff_t(at), n, c.toWrite(c.arg(0), uint32_t(n)));
            at += n;
            c.reg[Cpu::EAX] = uint32_t(n);
            return 0u;
        });
        others = cpu.addNative("others", [this](Cpu &c) {
            ++otherCalls;
            c.reg[Cpu::EAX] = 0;
            return 0u;
        });
        vf = process.memory().alloc(0x2d0);
        buffer = process.memory().alloc(0x10000);
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(process.provided("vorbisfile.dll", name), args, result));
        return result;
    }
    uint32_t open() { return call("ov_open_callbacks", {0x1234, vf, 0, 0, read, others, others, others}); }
    // ov_read as the game calls it: 16-bit, signed, little-endian.
    uint32_t read16(uint32_t length, uint32_t word = 2, uint32_t sgned = 1, uint32_t big = 0) {
        return call("ov_read", {vf, buffer, length, big, word, sgned, buffer + 0xfff0});
    }
};

std::vector<int16_t> tone() {
    audio::Sound whole;
    CHECK(!audio::decodeVorbis(std::vector<uint8_t>(std::begin(kTone440Ogg), std::end(kTone440Ogg)), whole));
    return whole.samples;
}

// Opened: the whole stream read through the callback, and the vorbis_info
// the program reads: 1 channel, 22050 Hz, the header's nominal 24000 bits
// a second (the made-up file's).
void testOpen() {
    Program p(std::vector<uint8_t>(std::begin(kTone440Ogg), std::end(kTone440Ogg)));
    CHECK(p.open() == 0);
    CHECK(p.at == p.stream.size() && p.otherCalls == 0);
    const uint32_t info = p.cpu.read32(p.vf + 0x48);
    CHECK(info != 0 && p.cpu.read32(p.vf) == 0x1234);
    CHECK(p.cpu.read32(info) == 0 && p.cpu.read32(info + 4) == 1 && p.cpu.read32(info + 8) == 22050);
    CHECK(p.cpu.read32(info + 0xc) == 0 && p.cpu.read32(info + 0x10) == 24000 && p.cpu.read32(info + 0x14) == 0);
    CHECK(p.music.counts().opened == 1 && p.music.counts().refused == 0);
    // Not Ogg Vorbis.
    Program junk(std::vector<uint8_t>(5000, 7));
    CHECK(junk.open() == kNotVorbis && junk.music.counts().refused == 1 && junk.music.counts().opened == 0);
}

// Read as the game reads, a piece at a time: the decoder's samples, whole
// frames only, 0 at the end; then from the start again.
void testRead() {
    const std::vector<int16_t> whole = tone();
    Program p(std::vector<uint8_t>(std::begin(kTone440Ogg), std::end(kTone440Ogg)));
    CHECK(p.read16(1000) == kInvalid); // not opened
    CHECK(p.open() == 0);
    p.cpu.write32(p.buffer + 0xfff0, 7);
    std::vector<int16_t> got;
    for (uint32_t n; (n = p.read16(1001)) != 0;) {
        CHECK(n == 1000 || (n < 1000 && n % 2 == 0));
        if (n > 1000 || n % 2)
            break;
        for (uint32_t i = 0; i < n; i += 2)
            got.push_back(int16_t(p.cpu.read16(p.buffer + i)));
    }
    CHECK(got == whole && p.cpu.read32(p.buffer + 0xfff0) == 0);
    CHECK(p.music.counts().frames == whole.size());
    CHECK(p.call("ov_raw_seek", {p.vf, 5}) == kInvalid);
    CHECK(p.call("ov_raw_seek", {p.vf, 0}) == 0);
    CHECK(p.read16(8) == 8);
    for (uint32_t i = 0; i < 4; ++i)
        CHECK(int16_t(p.cpu.read16(p.buffer + 2 * i)) == whole[i]);
    CHECK(p.read16(1) == 0);           // less than a frame
    CHECK(p.read16(8, 3) == kInvalid); // no 24-bit samples
    CHECK(p.call("ov_raw_seek", {p.vf + 4, 0}) == kInvalid);
}

// The other forms ov_read takes: 8-bit unsigned, 16-bit big-endian or unsigned.
void testForms() {
    const std::vector<int16_t> whole = tone();
    Program p(std::vector<uint8_t>(std::begin(kTone440Ogg), std::end(kTone440Ogg)));
    CHECK(p.open() == 0);
    // Past the silence at its start.
    for (int i = 0; i < 4; ++i)
        CHECK(p.read16(500) == 500);
    size_t at = 1000;
    CHECK(p.read16(100, 1, 0) == 100);
    bool eight = true;
    for (uint32_t i = 0; i < 100; ++i)
        eight = eight && p.cpu.read8(p.buffer + i) == uint8_t((whole[at + i] >> 8) + 128);
    CHECK(eight);
    at += 100;
    CHECK(p.read16(100, 2, 1, 1) == 100);
    bool big = true;
    for (uint32_t i = 0; i < 50; ++i)
        big = big && p.cpu.read8(p.buffer + 2 * i) == uint8_t(uint16_t(whole[at + i]) >> 8) &&
              p.cpu.read8(p.buffer + 2 * i + 1) == uint8_t(whole[at + i]);
    CHECK(big);
    at += 50;
    CHECK(p.read16(100, 2, 0) == 100);
    bool unsignedSamples = true;
    for (uint32_t i = 0; i < 50; ++i)
        unsignedSamples = unsignedSamples && p.cpu.read16(p.buffer + 2 * i) == uint16_t(whole[at + i] + 32768);
    CHECK(unsignedSamples);
}

const test::Suite kSuite("nightfire.unit.music", {
                                                     {"open", [](const std::filesystem::path &) { testOpen(); }},
                                                     {"read", [](const std::filesystem::path &) { testRead(); }},
                                                     {"forms", [](const std::filesystem::path &) { testForms(); }},
                                                 });

} // namespace
