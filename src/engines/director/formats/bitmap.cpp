// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/bitmap.h"

#include "engines/director/formats/chunk_reader.h"
#include "engines/director/formats/palette.h"

#include <algorithm>
#include <string>
#include <vector>

namespace reluva::director {

namespace {

constexpr uint16_t kHasDepth = 0x8000; // in the bytes of a row: it isn't a 1-bit picture

/** The rows, unpacked if they are packed; empty if they aren't `size` bytes. */
std::vector<uint8_t> unpackRows(std::span<const uint8_t> bits, size_t size) {
    if (bits.size() == size)
        return {bits.begin(), bits.end()};
    std::vector<uint8_t> rows;
    rows.reserve(size);
    ChunkReader reader(bits);
    while (reader.left() > 0 && rows.size() < size) {
        const size_t code = reader.byte();
        if (code < 128) {
            const std::span<const uint8_t> plain = reader.bytes(code + 1);
            rows.insert(rows.end(), plain.begin(), plain.end());
        } else if (code > 128) {
            rows.insert(rows.end(), 257 - code, reader.byte());
        }
    }
    if (reader.failed() || reader.left() > 0 || rows.size() != size)
        return {};
    return rows;
}

uint8_t fromFiveBits(int v) {
    return uint8_t(v << 3 | v >> 2);
}

void setColor(uint8_t *pixel, Color color) {
    pixel[0] = color.r;
    pixel[1] = color.g;
    pixel[2] = color.b;
    pixel[3] = 255;
}

/**
 * One row of pixels.
 * @param planes Its pixels' first bytes come first, then their second ones, and so on; otherwise each pixel is whole.
 */
void readRow(const uint8_t *row, int rowBytes, int depth, bool planes, int width, uint8_t *out) {
    const int pixelBytes = depth / 8;
    const auto part = [&](int x, int which) {
        return row[planes ? rowBytes / pixelBytes * which + x : x * pixelBytes + which];
    };
    for (int x = 0; x < width; ++x) {
        if (depth == 1) {
            out[x] = row[x / 8] & (0x80 >> (x % 8)) ? 255 : 0;
        } else if (depth == 8) {
            out[x] = row[x];
        } else if (depth == 16) {
            const int v = part(x, 0) << 8 | part(x, 1);
            setColor(out + ptrdiff_t(x) * 4,
                     {fromFiveBits(v >> 10 & 31), fromFiveBits(v >> 5 & 31), fromFiveBits(v & 31)});
        } else {
            setColor(out + ptrdiff_t(x) * 4, {part(x, 1), part(x, 2), part(x, 3)});
        }
    }
}

} // namespace

Error readBitmapDetails(std::span<const uint8_t> details, Bitmap &out) {
    ChunkReader reader(details);
    const uint16_t rowBytes = reader.u16();
    const int top = reader.s16();
    const int left = reader.s16();
    out.height = reader.s16() - top;
    out.width = reader.s16() - left;
    reader.seek(18);
    out.registrationY = reader.s16() - top;
    out.registrationX = reader.s16() - left;
    out.depth = 1;
    if (rowBytes & kHasDepth) {
        reader.skip(1);
        out.depth = reader.byte();
        out.paletteCast = reader.s16();
        out.palette = reader.s16();
    }
    if (reader.failed() || out.width < 0 || out.height < 0)
        return Error::fail("is damaged");
    if (out.depth != 1 && out.depth != 8 && out.depth != 16 && out.depth != 32)
        return Error::fail("has " + std::to_string(out.depth) + " bits a pixel, which isn't read");
    return Error::success();
}

Error readBitmap(std::span<const uint8_t> details, std::span<const uint8_t> bits, Bitmap &out) {
    if (Error err = readBitmapDetails(details, out))
        return err;
    out.pixels = {};
    if (out.width == 0 || out.height == 0)
        return Error::success();
    const int rowBytes = ChunkReader(details).u16() & ~kHasDepth;
    if (int64_t(rowBytes) * 8 < int64_t(out.width) * out.depth)
        return Error::fail("is damaged");
    const size_t size = size_t(rowBytes) * size_t(out.height);
    const std::vector<uint8_t> rows = unpackRows(bits, size);
    const bool planes = bits.size() != size; // only packed ones are split
    if (rows.empty())
        return Error::fail("has damaged pixels");
    out.pixels.create(out.width, out.height, out.depth <= 8 ? PixelFormat::kCLUT8 : PixelFormat::kRGBA32);
    for (int y = 0; y < out.height; ++y)
        readRow(rows.data() + size_t(y) * size_t(rowBytes), rowBytes, out.depth, planes, out.width, out.pixels.row(y));
    return Error::success();
}

bool toFullColor(const Bitmap &bitmap, Surface &out) {
    if (bitmap.pixels.format == PixelFormat::kRGBA32) {
        out = bitmap.pixels;
        return true;
    }
    // A 1-bit picture is black and white in any palette.
    const Palette *palette = builtInPalette(bitmap.depth == 1 ? -101 : bitmap.palette);
    if (!palette || (bitmap.depth != 1 && bitmap.paletteCast != -1))
        return false;
    out.create(bitmap.width, bitmap.height, PixelFormat::kRGBA32);
    for (size_t i = 0; i < bitmap.pixels.pixels.size(); ++i)
        setColor(out.pixels.data() + i * 4, (*palette)[bitmap.pixels.pixels[i]]);
    return true;
}

} // namespace reluva::director
