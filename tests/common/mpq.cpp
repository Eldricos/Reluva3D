// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MPQ archives (docs/common/mpq.md), made in code.

#include "common/bytes.h"
#include "common/mpq.h"
#include "common/mpq_sound.h"
#include "common/stream.h"
#include "tests/support/mpq_writer.h"
#include "tests/support/test.h"

#include <span>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Bytes = std::vector<uint8_t>;
using Packing = test::MpqEntry::Packing;

// Made-up tones as StarCraft's storm.dll packs them (0x15008060), at the qualities that start from each set of
// weights, and the samples its own code gives back (0x15008220): mono, stereo, mono.
const uint8_t kPacked6[] = {0x41, 0x06, 0x81, 0x4d, 0xd8, 0x6c, 0xbb, 0x47, 0xec, 0xfe, 0x9c, 0x39, 0x67, 0x4e, 0x63,
                            0x0c, 0x8e, 0x30, 0x15, 0x11, 0x23, 0xa2, 0x43, 0xa1, 0xb2, 0x87, 0xac, 0x08, 0x86, 0xa2,
                            0xa5, 0x5b, 0xe5, 0x16, 0x52, 0xef, 0xed, 0xd7, 0x57, 0xc2, 0xdb, 0xb7, 0x6d, 0x07};
const int16_t kSamples6[] = {-4500, -4439, -4383, -4128, -3897, -3603, -3182, -2673, -2168, -1551, -803,  -63,   841,
                             13588, 15023, 16328, -6565, -4022, -1710, 392,   392,   2129,  3708,  -3470, -2165, 1394,
                             2472,  5413,  -2610, 10762, 12341, 16647, -2931, -619,  1483,  -4250, -2513, 2224,  3659,
                             -2867, 692,   3927,  -2936, 1521,  3952,  10582, 14265, 8238,  -468,  2473,  -1984, 2068,
                             -3088, 260,   4520,  -461,  3413,  -1116, 3413,  -2122, 2138,  10440, 15342, 10885};
const uint8_t kPacked7[] = {0x81, 0x07, 0x19, 0x4a, 0x61, 0xeb, 0xb4, 0x7b, 0x27, 0x9d, 0xca, 0x19, 0x80,
                            0xf9, 0x4e, 0x6d, 0xff, 0xff, 0xfb, 0xff, 0x6f, 0xfe, 0xf7, 0xde, 0x7b, 0x5f,
                            0x96, 0x65, 0xb4, 0x2c, 0xcb, 0x22, 0xe7, 0x2c, 0x1d, 0x9c, 0x25, 0x4b, 0x16,
                            0x81, 0x0c, 0xf2, 0x39, 0x22, 0x20, 0x20, 0x00, 0x45, 0x85, 0x52, 0x23, 0x02,
                            0x32, 0x22, 0xdd, 0x22, 0x59, 0x70, 0x89, 0x00, 0xc8, 0x59, 0xdc, 0xe9};
const int16_t kSamples7[] = {
    -4500, -4500, -4470, -4470, -4330, -4330, -4152, -4152, -3898, -3852, -3583, -3494,  -3181, -3052, -2695, -2568,
    -2106, -1979, -1528, -1333, -814,  -624,  -33,   157,   826,   1016,  14063, -10260, 14852, -9608, 15569, -7829,
    -4661, -4055, -3390, -2585, -2234, -1249, -1183, -34,   1683,  1807,  2551,  3480,   4919,  -4130, -2976, -2794,
    -1019, -768,  760,   1073,  2377,  2746,  4828,  -4254, -2749, -2228, 11583, -12173, 14188, -9207, 16556, -16218,
    -2826, -2000, 642,   605,   1693,  2973,  -4995, -3487, -2390, -1530, 1557,  1436,   3709,  -4496, -2164, -1065};
const uint8_t kPacked8[] = {0x41, 0x08, 0x8d, 0x14, 0x15, 0xb6, 0xf8, 0x76, 0x17, 0xda, 0x30, 0x57, 0x4b, 0xa4, 0x24,
                            0x49, 0xc2, 0x2c, 0xcb, 0xe4, 0x42, 0xe4, 0x37, 0x42, 0x08, 0x01, 0x17, 0x08, 0x7f, 0xed,
                            0xb3, 0x0e, 0xc2, 0x68, 0x08, 0xad, 0xd6, 0xfa, 0xe5, 0x7c, 0x36, 0xa6, 0x38, 0x7c, 0xfe,
                            0xb3, 0x1c, 0xf3, 0xce, 0xfa, 0xbb, 0x9a, 0xaa, 0x49, 0x96, 0xcd, 0x79, 0x1d};
const int16_t kSamples8[] = {-4500, -4455, -4357, -4167, -3902, -3577, -3166, -2695, -2120, -1491, -801,  -41,   840,
                             13513, 14945, 16247, -3888, -3253, -1519, 57,    1489,  2791,  4764,  -2772, -1141, 341,
                             2767,  4482,  -2425, 11908, 14079, 16052, -2971, -81,   2546,  -4619, -1580, 1182,  3692,
                             -2507, 755,   3720,  -2408, 933,   3971,  10417, 13861, 8153,  -385,  3119,  -2028, 1760,
                             -3305, 562,   4411,  -612,  3496,  -1346, 3066,  -1776, 2636,  10245, 14904, 10300};

Bytes littleEndian(std::span<const int16_t> samples) {
    Bytes out(samples.size() * 2);
    for (size_t i = 0; i < samples.size(); ++i)
        writeLE16(&out[i * 2], uint16_t(samples[i]));
    return out;
}

/** Bytes that don't repeat from one sector to the next. */
Bytes pattern(size_t size) {
    Bytes out(size);
    for (size_t i = 0; i < size; ++i)
        out[i] = uint8_t(i * 7 + i / 4096);
    return out;
}

Bytes text(const std::string &s) {
    return {s.begin(), s.end()};
}

void testSounds() {
    const auto unpack = [](std::span<const uint8_t> packed, int channels, size_t size) {
        Bytes codes;
        Bytes out;
        CHECK(unpackMpqHuffman(packed.subspan(1), size, codes));
        CHECK(unpackMpqAdpcm(codes, channels, size, out));
        return out;
    };
    CHECK(unpack(kPacked6, 1, sizeof(kSamples6)) == littleEndian(kSamples6));
    CHECK(unpack(kPacked7, 2, sizeof(kSamples7)) == littleEndian(kSamples7));
    CHECK(unpack(kPacked8, 1, sizeof(kSamples8)) == littleEndian(kSamples8));

    Bytes out;
    // Data cut short, and weights no archive has been seen to use.
    CHECK(!unpackMpqHuffman(std::span(kPacked6).subspan(1, 20), 4096, out));
    CHECK(!unpackMpqHuffman(Bytes{1, 2, 3, 4}, 4096, out));
    CHECK(!unpackMpqHuffman({}, 4096, out));
    CHECK(!unpackMpqAdpcm(Bytes{0, 2, 0}, 1, 4096, out));
    CHECK(!unpackMpqAdpcm(Bytes{0, 2, 0, 0}, 2, 4096, out));

    // The codes that aren't samples: 0x81 and 0x82 change the step by 8, 0x80 is the last sample again.
    out.clear();
    CHECK(unpackMpqAdpcm(Bytes{0, 2, 100, 0, 0x81, 0x01, 0x80, 0x82, 0x41}, 1, 8, out));
    // Step 52 is 1060; after the repeat and the 0x82 it's 43, 449.
    const int16_t kExpected[] = {100, 100 + 1060 + 265, 1425, 1425 - 449 - 112};
    CHECK(out == littleEndian(kExpected));
}

void testReading(const std::filesystem::path &tmp) {
    const std::filesystem::path path = tmp / "test.mpq";
    const Bytes big = pattern(9000);
    const Bytes small = pattern(10);
    const Bytes tone = littleEndian(kSamples6);
    const std::vector<test::MpqEntry> files = {
        {"(LISTFILE)", text("Folder\\Stored.bin\r\nabsent.bin\r\n"), Packing::kCompressed, true, true},
        {"FOLDER\\STORED.BIN", big},
        {"FOLDER\\SECRET.BIN", big, Packing::kStored, true},
        {"IMPLODED.BIN", big, Packing::kImploded, true},
        {"PACKED.BIN", big, Packing::kCompressed, true, true},
        {"SMALL.BIN", small, Packing::kSectors, false, false, 0, {small}},
        {"TONE.WAV", tone, Packing::kSectors, true, true, 0, {{std::begin(kPacked6), std::end(kPacked6)}}},
        {"EMPTY.BIN", {}, Packing::kCompressed},
    };
    CHECK(writeFile(path, test::makeMpq(files, 1536)));

    MpqArchive archive;
    CHECK(!archive.open(path));
    CHECK(archive.fileCount() == files.size());
    CHECK(archive.list() == (std::vector<std::string>{"(listfile)", "Folder/Stored.bin"}));
    archive.addNames({"packed.bin", "nothing.bin", ""});
    CHECK(archive.list().size() == 3);
    Bytes out;
    for (const char *name : {"folder/stored.bin", "Folder\\Secret.bin", "imploded.bin", "packed.bin"})
        CHECK(!archive.read(name, out) && out == big);
    CHECK(!archive.read("small.bin", out) && out == small);
    CHECK(!archive.read("tone.wav", out) && out == tone);
    CHECK(!archive.read("empty.bin", out) && out.empty());
    CHECK(!archive.has("absent.bin") && archive.read("absent.bin", out));

    MpqArchive::Entry entry;
    CHECK(archive.stat("folder/secret.bin", entry) && entry.size == 9000 && entry.packedSize == 9000 &&
          entry.encrypted);
    CHECK(!archive.stat("absent.bin", entry));
}

void testLanguages(const std::filesystem::path &tmp) {
    const std::filesystem::path path = tmp / "languages.mpq";
    CHECK(writeFile(path, test::makeMpq({
                              {"A.TXT", text("neutral")},
                              {"A.TXT", text("deutsch"), Packing::kStored, false, false, 0x407},
                              {"B.TXT", text("francais"), Packing::kStored, false, false, 0x40c},
                              {"(LISTFILE)", text("a.txt"), Packing::kStored, false, false, 0x416},
                          })));
    MpqArchive archive;
    CHECK(!archive.open(path));
    CHECK(archive.list() == (std::vector<std::string>{"(listfile)", "a.txt"}));
    CHECK(archive.languages("a.txt") == (std::vector<uint16_t>{0, 0x407}));
    Bytes out;
    CHECK(!archive.read("a.txt", out) && out == text("neutral"));
    CHECK(!archive.has("b.txt"));
    archive.setLanguage(0x407);
    CHECK(!archive.read("a.txt", out) && out == text("deutsch"));
    archive.setLanguage(0x40c);
    CHECK(!archive.read("a.txt", out) && out == text("neutral"));
    CHECK(!archive.read("b.txt", out) && out == text("francais"));
}

// A table of names whose size isn't a power of two, as some maps' tools make.
void testOddTable(const std::filesystem::path &tmp) {
    const std::filesystem::path path = tmp / "odd.mpq";
    std::vector<test::MpqEntry> files;
    for (const char *name : {"A.TXT", "B.TXT", "FOLDER\\C.TXT", "STAREDIT\\SCENARIO.CHK"})
        files.push_back({name, text(name)});
    CHECK(writeFile(path, test::makeMpq(files, 0, 1000)));
    MpqArchive archive;
    CHECK(!archive.open(path));
    for (const test::MpqEntry &file : files) {
        Bytes data;
        CHECK(!archive.read(file.name, data) && data == file.data);
    }
    CHECK(!archive.has("d.txt"));
}

void testDamaged(const std::filesystem::path &tmp) {
    const std::filesystem::path path = tmp / "damaged.mpq";
    const auto opens = [&](const Bytes &data) {
        CHECK(writeFile(path, data));
        MpqArchive archive;
        return !archive.open(path);
    };
    const Bytes good = test::makeMpq({{"A.TXT", text("text")}});
    CHECK(opens(good));
    CHECK(!opens({}));
    CHECK(!opens(text("not an archive")));
    CHECK(!opens({good.begin(), good.begin() + 40}));
    Bytes later = good;
    later[12] = 1;
    CHECK(!opens(later));
    for (const uint8_t count : {0, 64}) {
        Bytes slots = good;
        slots[24] = count;
        CHECK(!opens(slots));
    }

    // Sectors that are cut short, packed in an unknown way (zlib's 0x02) or marked so (0x01000000: in one piece).
    const Bytes tone = littleEndian(kSamples6);
    CHECK(opens(test::makeMpq({
        {"CUT.BIN", pattern(5000), Packing::kSectors, false, false, 0, {{0x08, 0, 4}, {0x08, 0, 4}}},
        {"ZLIB.BIN", pattern(100), Packing::kSectors, false, false, 0, {{0x02, 1, 2, 3}}},
        {"WHOLE.BIN", pattern(100), Packing::kStored, false, false, 0, {}, 0x01000000},
        {"SHORT.WAV",
         Bytes(tone.size() + 2),
         Packing::kSectors,
         false,
         false,
         0,
         {{std::begin(kPacked6), std::end(kPacked6)}}},
    })));
    MpqArchive archive;
    CHECK(!archive.open(path));
    for (const char *name : {"cut.bin", "zlib.bin", "whole.bin", "short.wav"}) {
        Bytes out;
        CHECK(archive.has(name) && archive.read(name, out) && out.empty());
    }
}

const test::Suite kSuite("common.unit.mpq", {
                                                {"sounds", [](const std::filesystem::path &) { testSounds(); }},
                                                {"reading", testReading},
                                                {"languages", testLanguages},
                                                {"odd table", testOddTable},
                                                {"damaged", testDamaged},
                                            });

} // namespace
