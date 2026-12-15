// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimCity 2000's cities, as Streets of SimCity reads them
// (docs/engines/sparkal/games/streets/formats/sc2.md).

#include "engines/sparkal/formats/sc2.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <algorithm>
#include <array>
#include <utility>

namespace reluva::sparkal {

namespace {

constexpr size_t kTileCount = size_t(kCityTiles) * kCityTiles;

struct KnownChunk {
    const char *id;
    size_t size; // unpacked
    bool packed;
};

// Each chunk's size once unpacked, the same in all 54 of the CD's cities.
constexpr std::array<KnownChunk, 21> kKnown = {{
    {"CNAM", 32, false},        {"MISC", 4800, true},       {"ALTM", kTileCount * 2, false},
    {"XTER", kTileCount, true}, {"XBLD", kTileCount, true}, {"XZON", kTileCount, true},
    {"XUND", kTileCount, true}, {"XTXT", kTileCount, true}, {"XLAB", 256 * 25, true},
    {"XMIC", 1200, true},       {"XTHG", 480, true},        {"XBIT", kTileCount, true},
    {"XTRF", 64 * 64, true},    {"XPLT", 64 * 64, true},    {"XVAL", 64 * 64, true},
    {"XCRM", 64 * 64, true},    {"XPLC", 32 * 32, true},    {"XFIR", 32 * 32, true},
    {"XPOP", 32 * 32, true},    {"XROG", 32 * 32, true},    {"XGRP", 3328, true},
}};

const KnownChunk *known(std::string_view id) {
    const auto it = std::find_if(kKnown.begin(), kKnown.end(), [&](const KnownChunk &k) { return id == k.id; });
    return it == kKnown.end() ? nullptr : &*it;
}

// A counted string: a length byte, then up to `max` bytes, cut at a 0.
std::string counted(const uint8_t *p, size_t max) {
    const size_t n = std::min<size_t>(p[0], max);
    std::string s(reinterpret_cast<const char *>(p + 1), n);
    if (const size_t end = s.find('\0'); end != std::string::npos)
        s.resize(end);
    return s;
}

} // namespace

std::optional<std::vector<uint8_t>> unpackSc2(const uint8_t *data, size_t size) {
    std::vector<uint8_t> out;
    size_t i = 0;
    while (i < size) {
        const uint8_t n = data[i++];
        if (n == 0 || n == 128)
            return std::nullopt;
        if (n < 128) {
            if (size - i < n)
                return std::nullopt;
            out.insert(out.end(), data + i, data + i + n);
            i += n;
        } else {
            if (i >= size)
                return std::nullopt;
            out.insert(out.end(), size_t(n) - 127, data[i++]);
        }
    }
    return out;
}

Error Sc2City::open(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes))
        return Error::fail("can't read " + path.string());
    return read(bytes);
}

Error Sc2City::read(const std::vector<uint8_t> &bytes) {
    *this = Sc2City();
    if (bytes.size() < 12 || std::string_view(reinterpret_cast<const char *>(bytes.data()), 4) != "FORM" ||
        std::string_view(reinterpret_cast<const char *>(bytes.data()) + 8, 4) != "SCDH")
        return Error::fail("not a SimCity 2000 city (no FORM SCDH)");
    if (readBE32(bytes.data() + 4) != bytes.size() - 8)
        return Error::fail("the file's length isn't the one its header gives");
    size_t at = 12;
    while (at < bytes.size()) {
        if (bytes.size() - at < 8)
            return Error::fail("a chunk's header is cut short");
        Sc2Chunk c;
        c.id.assign(reinterpret_cast<const char *>(bytes.data()) + at, 4);
        const uint32_t size = readBE32(bytes.data() + at + 4);
        at += 8;
        if (bytes.size() - at < size)
            return Error::fail(c.id + " runs past the end of the file");
        const KnownChunk *k = known(c.id);
        if (k && k->packed) {
            std::optional<std::vector<uint8_t>> unpacked = unpackSc2(bytes.data() + at, size);
            if (!unpacked)
                return Error::fail(c.id + "'s packed bytes are damaged");
            c.data = std::move(*unpacked);
        } else {
            c.data.assign(bytes.begin() + std::ptrdiff_t(at), bytes.begin() + std::ptrdiff_t(at + size));
        }
        if (k && c.data.size() != k->size)
            return Error::fail(c.id + " holds " + std::to_string(c.data.size()) + " bytes, not " +
                               std::to_string(k->size));
        at += size;
        _chunks.push_back(std::move(c));
    }
    for (const char *needed : {"CNAM", "ALTM", "XTER", "XBLD", "XZON", "XLAB"})
        if (!chunk(needed))
            return Error::fail(std::string("no ") + needed + " chunk");
    _name = counted(chunk("CNAM")->data.data(), 31);
    const std::vector<uint8_t> &labels = chunk("XLAB")->data;
    for (size_t i = 0; i < 256; i++)
        _labels.push_back(counted(labels.data() + i * 25, 24));
    return Error::success();
}

const Sc2Chunk *Sc2City::chunk(std::string_view id) const {
    const auto it = std::find_if(_chunks.begin(), _chunks.end(), [&](const Sc2Chunk &c) { return c.id == id; });
    return it == _chunks.end() ? nullptr : &*it;
}

int Sc2City::altitude(int row, int column) const {
    const Sc2Chunk *c = chunk("ALTM");
    if (!c || row < 0 || column < 0 || row >= kCityTiles || column >= kCityTiles)
        return 0;
    return c->data[(size_t(row) * kCityTiles + size_t(column)) * 2 + 1] & 31;
}

uint8_t Sc2City::tile(std::string_view id, int row, int column) const {
    const Sc2Chunk *c = chunk(id);
    if (!c || row < 0 || column < 0 || row >= kCityTiles || column >= kCityTiles)
        return 0;
    return c->data[size_t(row) * kCityTiles + size_t(column)];
}

} // namespace reluva::sparkal
