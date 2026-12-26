// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/formats/picture.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::noid {

namespace {

constexpr int kPlanes = 4;
constexpr size_t kSizeWords = 4; // width and height, each less 1
constexpr size_t kSpareWord = 2; // after the rows, unused
constexpr int kLargest = 640;    // no EGA screen is wider

// A picture's place in the file.
struct Block {
    int w = 0;
    int h = 0;
    std::span<const uint8_t> rows;

    int rowSize() const { return (w + 7) / 8; } // of one plane
};

Error nextBlock(std::span<const uint8_t> data, size_t &at, Block &block) {
    if (data.size() - at < kSizeWords)
        return Error::fail("cut short");
    block.w = readLE16(&data[at]) + 1;
    block.h = readLE16(&data[at + 2]) + 1;
    if (block.w > kLargest || block.h > kLargest)
        return Error::fail("a picture is larger than the screen");
    at += kSizeWords;
    const size_t size = size_t(block.rowSize()) * kPlanes * size_t(block.h);
    if (data.size() - at < size + kSpareWord)
        return Error::fail("cut short");
    block.rows = data.subspan(at, size);
    at += size + kSpareWord;
    return Error::success();
}

bool bitAt(std::span<const uint8_t> rows, size_t row, int x) {
    return rows[row + size_t(x / 8)] >> (7 - x % 8) & 1;
}

Picture toPicture(const Block &block) {
    Picture picture = Picture::blank(block.w, block.h);
    const size_t rowSize = size_t(block.rowSize());
    size_t row = 0;
    for (int y = 0; y < block.h; ++y)
        for (int bit = 8; bit; bit >>= 1, row += rowSize) // the plane of the colour's highest bit first
            for (int x = 0; x < block.w; ++x)
                if (bitAt(block.rows, row, x))
                    picture.at(x, y) = uint8_t(picture.at(x, y) | bit);
    return picture;
}

// Calls `set(screen pixel, source index)` for each pixel of a w by h
// picture that falls on the screen, x rounded down to a multiple of `step`.
template<typename Set>
void eachPixel(Picture &screen, int w, int h, int x, int y, Set set, int step = 4) {
    x &= -step;
    for (int row = std::max(0, -y); row < std::min(h, screen.h - y); ++row)
        for (int col = std::max(0, -x); col < std::min(w, screen.w - x); ++col)
            set(screen.at(x + col, y + row), size_t(row) * size_t(w) + size_t(col));
}

} // namespace

Error readPictures(std::span<const uint8_t> data, std::vector<Picture> &out) {
    out.clear();
    for (size_t at = 0; at < data.size();) {
        Block block;
        if (Error e = nextBlock(data, at, block))
            return e;
        out.push_back(toPicture(block));
    }
    return Error::success();
}

Error readSprites(std::span<const uint8_t> data, std::vector<Sprite> &out) {
    out.clear();
    for (size_t at = 0; at < data.size();) {
        Block picture;
        Block mask;
        if (Error e = nextBlock(data, at, picture))
            return e;
        if (at == data.size())
            return Error::fail("a picture has no mask");
        if (Error e = nextBlock(data, at, mask))
            return e;
        // The mask is one plane as high as the picture; its own height only
        // makes room for that many rows, as four planes (03be:05c9).
        const size_t rowSize = size_t(picture.rowSize());
        if (mask.w != picture.w || mask.rows.size() < rowSize * size_t(picture.h))
            return Error::fail("a mask isn't its picture's size");
        Sprite &sprite = out.emplace_back();
        sprite.picture = toPicture(picture);
        sprite.clear.reserve(sprite.picture.pixels.size());
        for (int y = 0; y < picture.h; ++y)
            for (int x = 0; x < picture.w; ++x)
                sprite.clear.push_back(bitAt(mask.rows, rowSize * size_t(y), x) ? 1 : 0);
    }
    return Error::success();
}

void toCga(Picture &picture) {
    constexpr uint8_t kBecomes[16] = {0, 3, 0, 1, 2, 2, 0, 3, 0, 1, 1, 1, 2, 2, 3, 3}; // 0c5c:000a
    for (uint8_t &p : picture.pixels)
        p = kBecomes[p & 15];
    picture.card = Card::kCga;
}

void copyPicture(Picture &screen, const Picture &picture, int x, int y) {
    eachPixel(screen, picture.w, picture.h, x, y, [&](uint8_t &p, size_t i) { p = picture.pixels[i]; });
}

void maskPicture(Picture &screen, const Picture &mask, int x, int y) {
    eachPixel(screen, mask.w, mask.h, x, y, [&](uint8_t &p, size_t i) { p = uint8_t(p & mask.pixels[i]); });
}

void addPicture(Picture &screen, const Picture &picture, int x, int y) {
    eachPixel(screen, picture.w, picture.h, x, y, [&](uint8_t &p, size_t i) { p = uint8_t(p | picture.pixels[i]); });
}

void invertPicture(Picture &screen, const Picture &picture, int x, int y) {
    eachPixel(screen, picture.w, picture.h, x, y, [&](uint8_t &p, size_t i) { p = uint8_t(p ^ picture.pixels[i]); });
}

void drawSprite(Picture &screen, const Sprite &sprite, int x, int y) {
    // It shifts a sprite by half a byte only if the whole of it is on the
    // screen, give or take 3 pixels on the right (0d6e:0064). The CGA has no
    // half bytes (0c83:0028, 0ca6:000e).
    const bool inside = x >= 0 && x + sprite.picture.w <= screen.w + 3;
    eachPixel(
        screen, sprite.picture.w, sprite.picture.h, x, y,
        [&](uint8_t &p, size_t i) {
            if (!sprite.clear[i])
                p = sprite.picture.pixels[i];
        },
        inside || screen.card != Card::kEga ? 4 : 8);
}

void copyArea(Picture &screen, const Picture &from, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0 || &screen == &from) // on the Hercules two of the game's screens are one
        return;
    const bool ega = screen.card == Card::kEga;
    const int cell = cellOf(screen.card);
    const int left = x & -cell;
    const int copied = ((w + cell) & -cell) + (ega && (x & 7) >= 4 ? 8 : 0); // 0dc1:0000, 0d63:001e
    const int right = std::min(left + copied, screen.w);
    for (int row = std::max(y, 0); row < std::min(y + h + (ega ? 0 : 1), screen.h); ++row)
        for (int col = std::max(left, 0); col < right; ++col)
            screen.at(col, row) = from.at(col, row);
}

Picture cutPicture(const Picture &screen, int x, int y, int w, int h) {
    Picture part = Picture::blank(w, h, screen.card);
    const int left = x & -cellOf(screen.card);
    for (int row = std::max(0, -y); row < std::min(h, screen.h - y); ++row)
        for (int col = std::max(0, -left); col < std::min(w, screen.w - left); ++col)
            part.at(col, row) = screen.at(left + col, y + row);
    return part;
}

} // namespace reluva::noid
