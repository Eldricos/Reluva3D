// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/esi_font.h"

#include "common/bytes.h"

#include <string_view>

namespace reluva {

namespace {

constexpr size_t kHeaderSize = 0x6D;
constexpr size_t kWidthsAt = 0x0D;
constexpr int kMaxCount = 95; // as many as the header has widths for
// XORed over the pictures again and again, each letter with its top bit set.
constexpr std::string_view kKey = "(C)1984WKMASON";

} // namespace

Error EsiFont::load(std::span<const uint8_t> data) {
    *this = {};
    if (data.size() < kHeaderSize)
        return Error::fail("it's cut short");
    const int count = data[1];
    // Codes are counted from the space, which has no picture.
    const int first = ' ' + data[2];
    const int height = data[5];
    const int rowBytes = readLE16(&data[6]);
    const int glyphBytes = readLE16(&data[8]);
    if (count == 0 || count > kMaxCount || first + count > 256 || height == 0 || rowBytes == 0 ||
        rowBytes * height > glyphBytes)
        return Error::fail("it isn't an ESI font");
    const size_t size = size_t(count) * glyphBytes;
    if (data.size() < kHeaderSize + size)
        return Error::fail("it's cut short");

    _firstChar = uint8_t(first);
    _height = height;
    _ascent = data[0];
    _rowBytes = rowBytes;
    _glyphBytes = glyphBytes;
    _widths.assign(data.begin() + kWidthsAt, data.begin() + kWidthsAt + count);
    _bits.assign(data.begin() + kHeaderSize, data.begin() + kHeaderSize + ptrdiff_t(size));
    for (size_t i = 0; i < _bits.size(); ++i)
        _bits[i] ^= uint8_t(kKey[i % kKey.size()] | 0x80);
    return Error::success();
}

int EsiFont::width(uint8_t character) const {
    const int glyph = character - _firstChar;
    return glyph >= 0 && glyph < count() ? _widths[glyph] : 0;
}

bool EsiFont::pixel(uint8_t character, int x, int y) const {
    const int glyph = character - _firstChar;
    if (glyph < 0 || glyph >= count() || x < 0 || x >= pictureWidth() || y < 0 || y >= _height)
        return false;
    const uint8_t bits = _bits[size_t(glyph) * _glyphBytes + size_t(y) * _rowBytes + x / 8];
    return (bits >> (7 - x % 8)) & 1;
}

void EsiFont::draw(Surface &surface, int x, int y, uint8_t character, uint8_t index) const {
    if (surface.format != PixelFormat::kCLUT8)
        return;
    const int top = y - _ascent;
    for (int gy = 0; gy < _height; ++gy)
        for (int gx = 0; gx < pictureWidth(); ++gx) {
            const int px = x + gx;
            const int py = top + gy;
            if (px >= 0 && px < surface.w && py >= 0 && py < surface.h && pixel(character, gx, gy))
                surface.row(py)[px] = index;
        }
}

} // namespace reluva
