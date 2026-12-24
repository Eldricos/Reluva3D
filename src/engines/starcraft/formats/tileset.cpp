// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/formats/tileset.h"

#include "common/bytes.h"

namespace reluva::starcraft {

namespace {

constexpr size_t kTileBytes = 32;   // 16 squares, two bytes each
constexpr size_t kSquareBytes = 64; // 8 by 8 pixels

} // namespace

std::string Tileset::nameOf(unsigned number) {
    static const char *const kNames[] = {"badlands", "platform", "install", "ashworld", "jungle"};
    // As the game takes it: its low three bits.
    number &= 7;
    return number < std::size(kNames) ? kNames[number] : "";
}

Error Tileset::open(const std::string &name, const ReadFile &readFile) {
    *this = {};
    std::vector<uint8_t> palette;
    const struct {
        const char *extension;
        std::vector<uint8_t> *data;
        size_t record;
    } files[] = {{".cv5", &_groups, kGroupBytes},
                 {".vx4", &_squares, kTileBytes},
                 {".vf4", &_flags, kTileBytes},
                 {".vr4", &_pixels, kSquareBytes},
                 {".wpe", &palette, 4}};
    for (const auto &file : files) {
        const std::string path = "tileset/" + name + file.extension;
        if (Error err = readFile(path, *file.data))
            return err;
        if (file.data->empty() || file.data->size() % file.record != 0)
            return Error::fail(path + " is damaged");
    }
    if (_squares.size() != _flags.size())
        return Error::fail("tileset/" + name + ".vf4 doesn't match its .vx4");
    return readWpe(palette, _palette);
}

long Tileset::record(uint16_t tile) const {
    constexpr size_t kPicturesAt = 20;
    const size_t at = size_t{tile} / 16 * kGroupBytes + kPicturesAt + size_t{tile} % 16 * 2;
    if (at + 2 > _groups.size())
        return -1;
    const size_t record = readLE16(&_groups[at]) * kTileBytes;
    return record < _squares.size() ? long(record) : -1;
}

void Tileset::draw(uint16_t tile, IndexedImage &out, int x, int y) const {
    const long at = record(tile);
    if (at < 0)
        return;
    for (int square = 0; square < 16; ++square) {
        const uint16_t reference = readLE16(&_squares[size_t(at) + size_t(square) * 2]);
        const bool mirrored = reference & 1;
        const size_t pixels = size_t{reference} / 2 * kSquareBytes;
        if (pixels >= _pixels.size())
            continue;
        for (int i = 0; i < 64; ++i) {
            const int column = i % 8;
            const int toX = x + square % 4 * 8 + (mirrored ? 7 - column : column);
            const int toY = y + square / 4 * 8 + i / 8;
            if (toX >= 0 && toX < out.w && toY >= 0 && toY < out.h)
                out.pixels[size_t(toY) * size_t(out.w) + size_t(toX)] = _pixels[pixels + size_t(i)];
        }
    }
}

uint16_t Tileset::square(uint16_t tile, int number) const {
    const long at = record(tile);
    return at < 0 ? uint16_t{0} : readLE16(&_flags[size_t(at) + size_t(number) * 2]);
}

} // namespace reluva::starcraft
