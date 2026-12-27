// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LZX (common/lzx.h), packed by the test (tests/support/lzx_writer.h).

#include "common/lzx.h"

#include "tests/support/damage.h"
#include "tests/support/lzx_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using test::LzxBlock;
using test::LzxOptions;
using test::LzxStats;

// Text that repeats at a few distances, so that repeated offsets fit.
std::vector<uint8_t> text(size_t n, int seed) {
    std::string out;
    for (int i = 0; out.size() < n; ++i)
        out += "line " + std::to_string((i * seed) % 41) + " of part " + std::to_string(i % 7) + ";\n";
    out.resize(n);
    return {out.begin(), out.end()};
}

// Bytes that don't repeat much, from a linear congruential generator.
std::vector<uint8_t> noise(size_t n, uint32_t seed) {
    std::vector<uint8_t> out(n);
    for (uint8_t &b : out) {
        seed = seed * 1103515245u + 12345u;
        b = uint8_t(seed >> 16);
    }
    return out;
}

// Something like x86 code: calls (E8) to targets near and far, one in a
// frame's last 10 bytes, with text between.
std::vector<uint8_t> code(size_t n) {
    std::vector<uint8_t> out = text(n, 3);
    for (size_t at = 100; at + 5 < n; at += 977) {
        const int32_t relative = int32_t(at % 3 == 0 ? -int32_t(at / 2) : int32_t(at * 3 % 50000));
        out[at] = 0xe8;
        for (int k = 0; k < 4; ++k)
            out[at + 1 + size_t(k)] = uint8_t(uint32_t(relative) >> (8 * k));
    }
    // In range, so that it would change were it looked at.
    if (n > 32768)
        out[32768 - 7] = 0xe8, out[32768 - 6] = 0x10, out[32768 - 5] = 0, out[32768 - 4] = 0, out[32768 - 3] = 0;
    return out;
}

std::vector<uint8_t> unpack(const std::vector<std::vector<uint8_t>> &frames, size_t size, int windowBits, Error &e) {
    LzxDecoder decoder(windowBits);
    std::vector<uint8_t> out;
    for (size_t i = 0; i < frames.size(); ++i) {
        const size_t n = std::min(LzxDecoder::kFrameSize, size - out.size());
        std::vector<uint8_t> frame(n);
        e = decoder.frame(frames[i].data(), frames[i].size(), frame.data(), n);
        if (e)
            return out;
        out.insert(out.end(), frame.begin(), frame.end());
    }
    return out;
}

bool roundTrips(const std::vector<uint8_t> &data, const LzxOptions &options) {
    const auto frames = test::lzxFrames(data, options);
    Error e;
    const std::vector<uint8_t> out = unpack(frames, data.size(), options.windowBits, e);
    if (e)
        std::fprintf(stderr, "LZX: %s\n", e.message.c_str());
    return !e && frames.size() == (data.size() + LzxDecoder::kFrameSize - 1) / LzxDecoder::kFrameSize && out == data;
}

void testBlocks(const std::filesystem::path &) {
    // One verbatim block over several frames, matches running on from one
    // frame into the next, and kept to their frames.
    LzxStats stats;
    LzxOptions options;
    options.stats = &stats;
    const std::vector<uint8_t> data = text(150000, 5);
    CHECK(roundTrips(data, options));
    CHECK(stats.matches > 1000 && stats.longMatches > 0 && stats.acrossFrames > 0);
    CHECK(stats.repeated[0] > 0 && stats.repeated[1] > 0 && stats.repeated[2] > 0);
    options.acrossFrames = false;
    stats = {};
    CHECK(roundTrips(data, options) && stats.acrossFrames == 0);

    // Aligned offset blocks, between and over frames.
    options = {};
    options.stats = &stats;
    stats = {};
    std::vector<uint8_t> mixed = text(60000, 7);
    const std::vector<uint8_t> rough = noise(20000, 9);
    mixed.insert(mixed.end(), rough.begin(), rough.end());
    mixed.insert(mixed.end(), mixed.begin(), mixed.begin() + 40000);
    options.blocks = {{2, 50000}, {1, 30000}, {2, 0}};
    CHECK(roundTrips(mixed, options) && stats.alignedMatches > 0);

    // Uncompressed blocks: odd and even, inside a frame and over one,
    // first and last, their offsets stored and taken up after.
    options.blocks = {{3, 1001}, {1, 40000}, {3, 33000}, {2, 5001}, {3, 0}};
    CHECK(roundTrips(mixed, options));
    options.blocks = {{1, 9000}, {3, 7}, {1, 0}};
    options.storedOffsets = std::array<uint32_t, 3>{39, 41, 43};
    CHECK(roundTrips(mixed, options));
    // Begun on a word's start, which takes a whole word of padding: one of
    // these does.
    options = {};
    options.stats = &stats;
    stats = {};
    for (size_t first = 3000; first < 3040; ++first) {
        options.blocks = {{1, first}, {3, 100}, {1, 0}};
        CHECK(roundTrips(mixed, options));
    }
    CHECK(stats.wholeWordPads > 0);

    // Literals alone, and one byte.
    options = {};
    options.matches = false;
    CHECK(roundTrips(noise(70000, 3), options));
    CHECK(roundTrips({42}, {}));
    // A frame exactly full, and one byte past it.
    CHECK(roundTrips(text(32768, 2), {}));
    CHECK(roundTrips(text(32769, 2), {}));
}

void testWindows(const std::filesystem::path &) {
    // Every window LZX has; the smaller ones with matches from near their
    // far end, so that they wrap.
    for (int bits = 15; bits <= 21; ++bits) {
        LzxOptions options;
        options.windowBits = bits;
        std::vector<uint8_t> data = noise(size_t(1) << std::min(bits, 17), uint32_t(bits));
        data.insert(data.end(), data.begin(), data.begin() + 20000);
        const std::vector<uint8_t> tail = text(30000, bits);
        data.insert(data.end(), tail.begin(), tail.end());
        CHECK(roundTrips(data, options));
        options.blocks = {{2, 0}};
        CHECK(roundTrips(data, options));
    }
    for (const int bits : {14, 22, 0}) {
        LzxDecoder decoder(bits);
        uint8_t out[16];
        const uint8_t in[16] = {};
        CHECK(!decoder.valid() && decoder.frame(in, sizeof in, out, sizeof out));
    }
}

void testCalls(const std::filesystem::path &) {
    LzxStats stats;
    LzxOptions options;
    options.stats = &stats;
    options.translationSize = 12000000;
    const std::vector<uint8_t> data = code(100000);
    CHECK(roundTrips(data, options) && stats.calls > 50);
    // A small translation size leaves most calls as they are.
    options.translationSize = 3000;
    CHECK(roundTrips(data, options));
    options.blocks = {{3, 40000}, {2, 0}};
    options.translationSize = 12000000;
    CHECK(roundTrips(data, options));
    // Not translated, the stream says so: the calls come out as they went in.
    CHECK(roundTrips(data, {}));
}

void testDamaged(const std::filesystem::path &) {
    LzxOptions options;
    options.blocks = {{2, 30000}, {3, 5001}, {1, 0}};
    const std::vector<uint8_t> data = text(80000, 11);
    const auto frames = test::lzxFrames(data, options);
    Error e;
    CHECK(unpack(frames, data.size(), 21, e) == data && !e);

    LzxDecoder decoder(21);
    std::vector<uint8_t> out(LzxDecoder::kFrameSize);
    // A frame cut short; one of no size, or larger than a frame.
    CHECK(decoder.frame(frames[0].data(), 20, out.data(), out.size()));
    decoder.reset();
    CHECK(decoder.frame(frames[0].data(), frames[0].size(), out.data(), 0));
    decoder.reset();
    std::vector<uint8_t> big(LzxDecoder::kFrameSize + 1);
    CHECK(decoder.frame(frames[0].data(), frames[0].size(), big.data(), big.size()));
    // A frame short of 32 KiB before the folder's last.
    decoder.reset();
    CHECK(!decoder.frame(frames[0].data(), frames[0].size(), out.data(), 1000));
    CHECK(decoder.frame(frames[1].data(), frames[1].size(), out.data(), out.size()));
    // A block of a type LZX hasn't: its first three bits after the header's.
    std::vector<uint8_t> bad = frames[0];
    bad[1] = uint8_t((bad[1] & 0x8f) | 0x70);
    decoder.reset();
    CHECK(decoder.frame(bad.data(), bad.size(), out.data(), out.size()));
    // A match from before the folder's start.
    const std::vector<uint8_t> start = test::lzxFrames(text(2000, 1))[0];
    bad = start;
    for (size_t i = 2; i < bad.size(); i += 2)
        bad[i] = 0xff;
    decoder.reset();
    CHECK(decoder.frame(bad.data(), bad.size(), out.data(), 2000));

    // Damaged copies: refused or made something of, never a crash.
    for (size_t f = 0; f < frames.size(); ++f)
        test::eachDamaged(frames[f], 60, [&](const std::vector<uint8_t> &copy) {
            LzxDecoder d(21);
            std::vector<uint8_t> o(LzxDecoder::kFrameSize);
            for (size_t i = 0; i < frames.size(); ++i) {
                const std::vector<uint8_t> &in = i == f ? copy : frames[i];
                const size_t n = std::min(LzxDecoder::kFrameSize, data.size() - i * LzxDecoder::kFrameSize);
                if (d.frame(in.data(), in.size(), o.data(), n))
                    break;
            }
        });
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.lzx", {
                                                               {"blocks", testBlocks},
                                                               {"windows", testWindows},
                                                               {"x86 calls", testCalls},
                                                               {"damaged frames refused", testDamaged},
                                                           });
