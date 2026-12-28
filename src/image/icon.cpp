// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// From Microsoft's documentation of the icon and cursor resource formats.

#include "image/icon.h"

#include "common/bytes.h"
#include "image/bmp.h"

#include <algorithm>
#include <utility>

namespace reluva::image {

namespace {

constexpr int kMaxSide = 256;
constexpr size_t kDirectorySize = 6;
constexpr size_t kFileEntrySize = 16;
constexpr size_t kGroupEntrySize = 14;
constexpr uint16_t kIconType = 1;
constexpr uint16_t kCursorType = 2;

Error decodePng(std::span<const uint8_t> data, Icon &out) {
    // Checked before decoding: the size is the header chunk's first two numbers.
    if (data.size() < 24 || readBE32(data.data() + 16) > kMaxSide || readBE32(data.data() + 20) > kMaxSide)
        return Error::fail("The icon's PNG picture is too large");
    out.bits = 32;
    return decode(std::vector<uint8_t>(data.begin(), data.end()), out.picture);
}

} // namespace

Cursor Icon::cursor() const {
    Cursor c;
    c.w = picture.w;
    c.h = picture.h;
    c.hotX = hotX;
    c.hotY = hotY;
    c.rgba = picture.rgba;
    for (size_t i = 0; i < inverts.size(); ++i)
        if (inverts[i]) {
            uint8_t *p = c.rgba.data() + i * 4;
            p[0] = p[1] = p[2] = 0;
            p[3] = 255;
        }
    return c;
}

Error decodeIcon(std::span<const uint8_t> data, Icon &out) {
    out = Icon{};
    if (data.size() >= 4 && readLE32(data.data()) == tagLE('\x89', 'P', 'N', 'G'))
        return decodePng(data, out);
    if (data.size() < 12)
        return Error::fail("The icon is too short for its header");
    const uint8_t *h = data.data();
    const size_t headerSize = readLE32(h);
    const bool core = headerSize == 12;
    if (!core && (headerSize < 40 || headerSize > data.size()))
        return Error::fail("The icon has a header of " + std::to_string(headerSize) + " bytes");
    const uint32_t width = core ? readLE16(h + 4) : readLE32(h + 4);
    const uint32_t doubled = core ? readLE16(h + 6) : readLE32(h + 8); // the picture, then its mask
    const int bits = readLE16(h + (core ? 10 : 14));
    if (!width || width > kMaxSide || !doubled || doubled > 2 * kMaxSide || doubled % 2)
        return Error::fail("The icon has a size of " + std::to_string(width) + "x" + std::to_string(doubled / 2));
    if (bits != 1 && bits != 4 && bits != 8 && bits != 24 && bits != 32)
        return Error::fail("The icon has " + std::to_string(bits) + " bits a pixel");
    if (!core && readLE32(h + 16) != 0)
        return Error::fail("The icon is compressed");
    const uint32_t height = doubled / 2;

    // The bitmap reader takes the picture alone: its height without the mask's.
    std::vector<uint8_t> dib(data.begin(), data.end());
    if (core)
        writeLE16(dib.data() + 6, uint16_t(height));
    else
        writeLE32(dib.data() + 8, height);
    Bitmap bitmap;
    if (Error err = decodeDib(dib.data(), dib.size(), bitmap))
        return err;

    const size_t palette = size_t(bitmap.paletteColors) * (core ? 3 : 4);
    const size_t pictureSize = (size_t(width) * size_t(bits) + 31) / 32 * 4 * height;
    const size_t maskPitch = (size_t(width) + 31) / 32 * 4;
    const size_t maskAt = headerSize + palette + pictureSize;
    const bool hasMask = maskAt <= data.size() && maskPitch * height <= data.size() - maskAt;
    if (!hasMask && bits != 32)
        return Error::fail("The icon's mask is cut short");

    // 32-bit icons made before Windows XP leave their fourth byte 0.
    bool alpha = false;
    const uint8_t *pixels = data.data() + headerSize + palette;
    if (bits == 32)
        for (size_t i = 0; i < size_t(width) * height; ++i)
            alpha = alpha || pixels[i * 4 + 3] != 0;

    out.bits = bits;
    out.picture.w = int(width);
    out.picture.h = int(height);
    out.picture.rgba.resize(size_t(width) * height * 4);
    std::vector<uint8_t> inverts(size_t(width) * height);
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *row = bitmap.surface.row(int(y));
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t *to = out.picture.pixel(int(x), int(y));
            if (bitmap.indexed())
                bitmap.palette.getColor(row[x], to[0], to[1], to[2]);
            else
                std::copy_n(row + size_t(x) * 4, 3, to);
            to[3] = alpha ? pixels[(size_t(height - 1 - y) * width + x) * 4 + 3] : 255;
            if (hasMask && (data[maskAt + (height - 1 - y) * maskPitch + x / 8] & (0x80 >> (x % 8)))) {
                // Where the mask keeps the screen, the picture is XORed onto it.
                if (!alpha && (to[0] || to[1] || to[2]))
                    inverts[size_t(y) * width + x] = 1;
                to[3] = 0;
            }
        }
    }
    if (std::find(inverts.begin(), inverts.end(), 1) != inverts.end())
        out.inverts = std::move(inverts);
    return Error::success();
}

Error decodeCursorResource(std::span<const uint8_t> data, Icon &out) {
    out = Icon{};
    if (data.size() < 4)
        return Error::fail("The cursor is too short");
    if (Error err = decodeIcon(data.subspan(4), out))
        return err;
    out.hotX = readLE16(data.data());
    out.hotY = readLE16(data.data() + 2);
    return Error::success();
}

Error readIconFile(std::span<const uint8_t> file, std::vector<Icon> &out) {
    out.clear();
    if (file.size() < kDirectorySize || readLE16(file.data()) != 0)
        return Error::fail("Not an icon or cursor file");
    const uint16_t type = readLE16(file.data() + 2);
    const size_t count = readLE16(file.data() + 4);
    if ((type != kIconType && type != kCursorType) || count > (file.size() - kDirectorySize) / kFileEntrySize)
        return Error::fail("Not an icon or cursor file");
    Error first = Error::fail("The file has no icons");
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *entry = file.data() + kDirectorySize + i * kFileEntrySize;
        const size_t size = readLE32(entry + 8);
        const size_t offset = readLE32(entry + 12);
        Icon icon;
        Error err = Error::fail("An icon is past the file's end");
        if (offset <= file.size() && size <= file.size() - offset)
            err = decodeIcon(file.subspan(offset, size), icon);
        if (err) {
            if (i == 0)
                first = std::move(err);
            continue;
        }
        if (type == kCursorType) {
            icon.hotX = readLE16(entry + 4);
            icon.hotY = readLE16(entry + 6);
        }
        out.push_back(std::move(icon));
    }
    return out.empty() ? first : Error::success();
}

std::vector<uint16_t> readIconGroup(std::span<const uint8_t> data) {
    std::vector<uint16_t> ids;
    if (data.size() < kDirectorySize || readLE16(data.data()) != 0)
        return ids;
    const size_t count = std::min<size_t>(readLE16(data.data() + 4), (data.size() - kDirectorySize) / kGroupEntrySize);
    for (size_t i = 0; i < count; ++i)
        ids.push_back(readLE16(data.data() + kDirectorySize + i * kGroupEntrySize + 12));
    return ids;
}

} // namespace reluva::image
