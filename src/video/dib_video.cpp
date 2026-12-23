// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/dib_video.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::video {

namespace {

// Bytes to a row, which starts on a multiple of 4.
size_t rowBytes(int width, int bits) {
    return (size_t(width) * size_t(bits) + 31) / 32 * 4;
}

uint32_t pixelAt(const uint8_t *row, int x, int bits) {
    const uint8_t *p = row + size_t(x) * size_t(bits) / 8;
    switch (bits) {
    case 1:
        return *p >> (7 - x % 8) & 1;
    case 4:
        return x % 2 ? *p & 15 : *p >> 4;
    case 8:
        return *p;
    case 16:
        return rgb555(readLE16(p));
    default:
        return uint32_t(p[0] | p[1] << 8 | p[2] << 16);
    }
}

// As many whole rows as there are; whether that was all.
bool drawRows(Picture &picture, const uint8_t *data, uint32_t size, int bits, bool topDown) {
    const size_t stride = rowBytes(picture.width(), bits);
    const int rows = int(std::min<size_t>(size / stride, size_t(picture.height())));
    for (int row = 0; row < rows; ++row)
        for (int x = 0; x < picture.width(); ++x)
            picture.set(x, topDown ? row : picture.height() - 1 - row, pixelAt(data + size_t(row) * stride, x, bits));
    return rows == picture.height();
}

} // namespace

DibVideoDecoder::DibVideoDecoder(int width, int height, int bits, bool topDown)
    : _bits(bits), _topDown(topDown), _picture(width, height, bits <= 8) {
}

bool DibVideoDecoder::takes(int bits) {
    return bits == 1 || bits == 4 || bits == 8 || bits == 16 || bits == 24 || bits == 32;
}

bool DibVideoDecoder::decode(const uint8_t *data, uint32_t size) {
    return size == 0 || drawRows(_picture, data, size, _bits, _topDown);
}

RleVideoDecoder::RleVideoDecoder(int width, int height, int bits) : _bits(bits), _picture(width, height, true) {
}

bool RleVideoDecoder::decode(const uint8_t *data, uint32_t size) {
    if (size == 0)
        return true;
    if (size == rowBytes(_picture.width(), _bits) * size_t(_picture.height()))
        return drawRows(_picture, data, size, _bits, false);
    const uint8_t *p = data;
    const uint8_t *const end = data + size;
    int x = 0;
    int y = _picture.height() - 1;
    while (end - p >= 2) {
        const int count = *p++;
        const uint8_t value = *p++;
        if (count) {
            for (int i = 0; i < count; ++i)
                _picture.set(x++, y, _bits == 8 ? value : i % 2 ? value & 15 : value >> 4);
            continue;
        }
        if (value == 0) { // the end of a row
            x = 0;
            --y;
        } else if (value == 1) { // of the frame
            return true;
        } else if (value == 2) { // a move, right and up
            if (end - p < 2)
                return false;
            x += *p++;
            y -= *p++;
        } else { // that many pixels, padded to 16 bits
            const int bytes = _bits == 8 ? value : (value + 1) / 2;
            if (end - p < bytes)
                return false;
            for (int i = 0; i < value; ++i)
                _picture.set(x++, y, pixelAt(p, i, _bits));
            p += std::min<std::ptrdiff_t>(bytes + bytes % 2, end - p);
        }
        if (y < 0 && x > 0) // above the picture
            return false;
    }
    // Some writers leave the end of the frame off.
    return y <= 0;
}

} // namespace reluva::video
