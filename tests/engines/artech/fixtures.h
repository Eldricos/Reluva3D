// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Builds Artech's files for the tests, laid out as the game's are: data
// archives, UAP sprites, BMPs, WAVs and puzzle files.

#include "common/bytes.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::test::artech {

inline void put16(std::vector<uint8_t> &out, uint16_t v) {
    out.push_back(uint8_t(v));
    out.push_back(uint8_t(v >> 8));
}

inline void put32(std::vector<uint8_t> &out, uint32_t v) {
    put16(out, uint16_t(v));
    put16(out, uint16_t(v >> 16));
}

/** A zlib stream of stored (not compressed) deflate blocks. */
inline std::vector<uint8_t> zlibStored(const std::vector<uint8_t> &data) {
    std::vector<uint8_t> out{0x78, 0x01};
    size_t pos = 0;
    do {
        const size_t n = std::min<size_t>(data.size() - pos, 0xffff);
        out.push_back(pos + n == data.size() ? 1 : 0);
        put16(out, uint16_t(n));
        put16(out, uint16_t(~n));
        out.insert(out.end(), data.begin() + std::ptrdiff_t(pos), data.begin() + std::ptrdiff_t(pos + n));
        pos += n;
    } while (pos < data.size());
    uint32_t a = 1;
    uint32_t b = 0;
    for (const uint8_t byte : data) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    const uint32_t adler = (b << 16) | a;
    for (int shift = 24; shift >= 0; shift -= 8)
        out.push_back(uint8_t(adler >> shift));
    return out;
}

struct DatItem {
    uint32_t type;
    std::vector<uint8_t> data;
};

/** An archive of version 2.3 holding the items, each zlib-packed. */
inline std::vector<uint8_t> buildDat(const std::vector<DatItem> &items, uint32_t unknown = 0x12345678) {
    std::vector<uint8_t> out{'A', 'r', 't', 'e', 'c', 'h', 0, 0};
    put16(out, 2);
    put16(out, 3);
    put16(out, 1);
    put16(out, 0);
    put32(out, 0);
    put32(out, uint32_t(items.size()));
    put32(out, unknown);
    std::vector<std::vector<uint8_t>> packed;
    uint32_t offset = uint32_t(out.size() + items.size() * 16);
    for (const auto &item : items) {
        packed.push_back(zlibStored(item.data));
        put32(out, offset);
        put32(out, uint32_t(item.data.size()));
        put32(out, item.type);
        put32(out, uint32_t(packed.back().size()));
        offset += uint32_t(packed.back().size());
    }
    for (const auto &p : packed)
        out.insert(out.end(), p.begin(), p.end());
    return out;
}

struct UapColour {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};

/**
 * A sprite of kind 6 (colours from index 1, with alpha) or 5 (from index 0,
 * opaque), its pixels the palette indices given row by row.
 */
inline std::vector<uint8_t> buildUap(uint32_t kind, int w, int h, int x, int y, const std::vector<UapColour> &colours,
                                     const std::vector<uint8_t> &pixels) {
    std::vector<uint8_t> out;
    put16(out, uint16_t(w));
    put16(out, uint16_t(h));
    put16(out, uint16_t(x));
    put16(out, uint16_t(y));
    put32(out, kind);
    if (kind == 5) {
        put32(out, uint32_t(colours.size()));
    } else {
        put16(out, uint16_t(colours.size() + 1));
        put16(out, 1);
        put16(out, 255);
        put16(out, 255);
        put32(out, 0);
    }
    for (const auto &c : colours) {
        out.insert(out.end(), {c.b, c.g, c.r, 0});
        put32(out, kind == 5 ? 0 : c.a);
    }
    const int stride = (w + 3) & ~3;
    for (int row = 0; row < h; ++row) {
        out.insert(out.end(), pixels.begin() + row * w, pixels.begin() + (row + 1) * w);
        out.resize(out.size() + size_t(stride - w));
    }
    return out;
}

/** A 24-bit BMP of one colour. */
inline std::vector<uint8_t> buildBmp(int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    const uint32_t stride = (uint32_t(w) * 3 + 3) & ~3u;
    std::vector<uint8_t> out{'B', 'M'};
    put32(out, 54 + stride * uint32_t(h));
    put32(out, 0);
    put32(out, 54);
    put32(out, 40);
    put32(out, uint32_t(w));
    put32(out, uint32_t(h));
    put16(out, 1);
    put16(out, 24);
    put32(out, 0);
    put32(out, stride * uint32_t(h));
    for (int i = 0; i < 4; ++i)
        put32(out, 0);
    for (int row = 0; row < h; ++row) {
        for (int i = 0; i < w; ++i)
            out.insert(out.end(), {b, g, r});
        out.resize(out.size() + (stride - uint32_t(w) * 3));
    }
    return out;
}

/** A mono 16-bit PCM WAV of the samples, at 22050 Hz as the game's are. */
inline std::vector<uint8_t> buildWav(const std::vector<int16_t> &samples) {
    std::vector<uint8_t> out{'R', 'I', 'F', 'F'};
    put32(out, uint32_t(36 + samples.size() * 2));
    out.insert(out.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    put32(out, 16);
    put16(out, 1);
    put16(out, 1);
    put32(out, 22050);
    put32(out, 44100);
    put16(out, 2);
    put16(out, 16);
    out.insert(out.end(), {'d', 'a', 't', 'a'});
    put32(out, uint32_t(samples.size() * 2));
    for (const int16_t s : samples)
        put16(out, uint16_t(s));
    return out;
}

struct PuzzleItem {
    std::array<std::string, 4> rows; // each at most its row's length: 12, 14, 14, 12
    uint8_t category;
    std::string choices; // "A/*B/C", or empty
};

/** A puzzle file: the count high byte first, the header line, 175-byte records. */
inline std::vector<uint8_t> buildPuzzles(const std::vector<PuzzleItem> &puzzles) {
    std::vector<uint8_t> out{uint8_t(puzzles.size() >> 8), uint8_t(puzzles.size())};
    const std::string header = "\xafh/l records +reclen+37+2 BYTES";
    out.insert(out.end(), header.begin(), header.end());
    out.resize(40);
    out.insert(out.end(), {'\r', '\n'});
    constexpr std::array kLengths{12, 14, 14, 12};
    for (const auto &puzzle : puzzles) {
        std::vector<uint8_t> record(175);
        size_t cell = 0;
        for (size_t row = 0; row < 4; ++row) {
            for (size_t i = 0; i < puzzle.rows[row].size(); ++i)
                record[cell + i] = puzzle.rows[row][i] == ' ' ? 0 : uint8_t(puzzle.rows[row][i]);
            cell += size_t(kLengths[row]);
        }
        record[52] = puzzle.category;
        std::copy(puzzle.choices.begin(), puzzle.choices.end(), record.begin() + 53);
        out.insert(out.end(), record.begin(), record.end());
    }
    return out;
}

} // namespace reluva::test::artech
