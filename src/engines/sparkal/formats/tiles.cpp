// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SCURK's tile set (docs/engines/sparkal/games/streets/formats/tiles.md).

#include "engines/sparkal/formats/tiles.h"

#include "common/bytes.h"
#include "common/pe.h"
#include "common/stream.h"

#include <string>
#include <utility>

namespace reluva::sparkal {

namespace {

constexpr size_t kEntry = 10; // its number, 4 bytes not read, its height, its width

// The kinds of a row's header and of a run in it.
constexpr uint8_t kRow = 1;
constexpr uint8_t kEnd = 2;
constexpr uint8_t kNothing = 0;
constexpr uint8_t kSkip = 3;
constexpr uint8_t kPixels = 4;

// Unpacks one tile's rows into `t.picture`, `t.width` wide.
Error unpack(const uint8_t *b, size_t size, Tile &t) {
    Texture &p = t.picture;
    p.width = t.width;
    size_t at = 0;
    bool ended = false;
    while (!ended) {
        if (size - at < 2)
            return Error::fail("it ends without its end mark");
        const size_t length = b[at];
        const uint8_t kind = b[at + 1];
        at += 2;
        if (kind == kEnd)
            break;
        if (kind != kRow)
            return Error::fail("a row of kind " + std::to_string(kind));
        if (size - at < length)
            return Error::fail("a row runs past its end");
        const size_t rowEnd = at + length;
        p.pixels.resize(p.pixels.size() + size_t(p.width), 0);
        uint8_t *row = p.pixels.data() + p.pixels.size() - size_t(p.width);
        int x = 0;
        while (at < rowEnd) {
            if (rowEnd - at < 2)
                return Error::fail("a run cut off by its row's end");
            const int count = b[at];
            const uint8_t run = b[at + 1];
            at += 2;
            if (run == kEnd) {
                // The end mark can be the last run of the last row.
                ended = true;
                break;
            }
            if (run == kNothing)
                continue;
            if (run != kSkip && run != kPixels)
                return Error::fail("a run of kind " + std::to_string(run));
            if (count > p.width - x)
                return Error::fail("a row wider than the tile");
            if (run == kPixels) {
                // Padded to an even length.
                const size_t stored = size_t(count + (count & 1));
                if (rowEnd - at < stored)
                    return Error::fail("a run's pixels past its row's end");
                for (int i = 0; i < count; i++)
                    row[x + i] = b[at + size_t(i)];
                at += stored;
            }
            x += count;
        }
        if (!ended && at != rowEnd)
            return Error::fail("a row's runs past its length");
        at = rowEnd;
        p.height++;
    }
    return Error::success();
}

} // namespace

Error TileSet::open(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes))
        return Error::fail("can't read " + path.string());
    return read(bytes);
}

Error TileSet::read(const std::vector<uint8_t> &bytes) {
    *this = TileSet();
    if (bytes.size() < 2)
        return Error::fail("not a tile set (too short)");
    const size_t count = readLE16(bytes.data());
    // Each tile's entry, then each one's size, then the tiles.
    const size_t sizes = 2 + count * kEntry;
    size_t at = sizes + count * 4;
    if (bytes.size() < at)
        return Error::fail("its " + std::to_string(count) + " tiles' tables don't fit the file");
    for (size_t i = 0; i < count; i++) {
        const uint8_t *entry = bytes.data() + 2 + i * kEntry;
        Tile t;
        t.id = readLE16(entry);
        t.unknown = readLE32(entry + 2);
        t.height = readLE16(entry + 6);
        t.width = readLE16(entry + 8);
        const size_t size = readLE32(bytes.data() + sizes + i * 4);
        const std::string which = "tile " + std::to_string(i) + " (number " + std::to_string(t.id) + ")";
        if (bytes.size() - at < size)
            return Error::fail(which + " runs past the end of the file");
        if (Error e = unpack(bytes.data() + at, size, t))
            return Error::fail(which + ": " + e.message);
        at += size;
        _tiles.push_back(std::move(t));
    }
    if (at != bytes.size())
        return Error::fail("bytes are left after the last tile");
    return Error::success();
}

Error readScurkPalette(const std::vector<uint8_t> &exe, std::array<Color, 256> &palette) {
    PeImage pe;
    if (Error e = parsePe(exe, pe))
        return e;
    // A bitmap resource is a BMP file without its first 14 bytes: its
    // header, then its colours as blue, green, red and a byte unused.
    const std::vector<uint8_t> dib = findResource(pe, exe, 2, 125);
    if (dib.size() < 40 + 256 * 4 || readLE16(dib.data() + 14) != 8)
        return Error::fail("WinSCURK.EXE has no bitmap 125 of 256 colours");
    const size_t at = readLE32(dib.data());
    if (at > dib.size() || dib.size() - at < 256 * 4)
        return Error::fail("WinSCURK.EXE's bitmap 125 is cut off");
    for (size_t i = 0; i < 256; i++)
        palette[i] = {dib[at + i * 4 + 2], dib[at + i * 4 + 1], dib[at + i * 4]};
    return Error::success();
}

} // namespace reluva::sparkal
