// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/graphics.h"

#include "common/bytes.h"
#include "engines/keen/vorticons/lzw.h"

#include <algorithm>
#include <cstddef>

namespace reluva::keen::vorticons {

namespace {

constexpr size_t kHeaderSize = 48;
constexpr size_t kPictureEntry = 16;
constexpr size_t kSpriteEntry = 128; // four of 32 bytes, the last three for the game to fill in
constexpr int kSpritePlanes = ega::kPlanes + 1;
constexpr int kHitboxUnits = 256; // to a pixel

struct Header {
    explicit Header(const uint8_t *p)
        : latchPlane(readLE32(p)), spritPlane(readLE32(p + 4)), pictureTable(readLE32(p + 8)),
          spriteTable(readLE32(p + 12)), glyphs(readLE16(p + 16)), glyphsAt(readLE32(p + 18)), tiles(readLE16(p + 28)),
          tilesAt(readLE32(p + 30)), pictures(readLE16(p + 34)), picturesAt(readLE32(p + 36)),
          sprites(readLE16(p + 40)), packed(readLE16(p + 46)) {}

    size_t latchPlane;
    size_t spritPlane;
    size_t pictureTable;
    size_t spriteTable;
    size_t glyphs;
    size_t glyphsAt;
    size_t tiles;
    size_t tilesAt;
    size_t pictures;
    size_t picturesAt;
    size_t sprites;
    uint16_t packed; // whether the other two files are: the game looks for 0 or not (0x6e1b)
};

std::string readName(std::span<const uint8_t> field) {
    return {field.begin(), std::find(field.begin(), field.end(), uint8_t(0))};
}

// One of the two files as it is in memory, checked to be all its planes.
Error unpack(std::span<const uint8_t> file, bool packed, size_t size, const std::string &name,
             std::vector<uint8_t> &out) {
    if (packed) {
        if (Error err = unpackLzw(file, out))
            return Error::fail(name + ": " + err.message);
    } else {
        out.assign(file.begin(), file.end());
    }
    return out.size() == size ? Error::success() : Error::fail(name + " isn't the size that EGAHEAD gives");
}

// A picture of the latch file from `at` in each of its planes.
bool readLatch(std::span<const uint8_t> latch, size_t plane, size_t at, int widthBytes, int height, Picture &out) {
    const size_t size = size_t(widthBytes) * size_t(height);
    if (at > plane || size > plane - at)
        return false;
    out = readPicture(latch.subspan(at), plane, widthBytes, height, Mask::kNone);
    return !out.pixels.empty();
}

} // namespace

Error readGraphics(std::span<const uint8_t> head, std::span<const uint8_t> latch, std::span<const uint8_t> sprit,
                   Graphics &out) {
    out = {};
    const auto table = [&](size_t at, size_t count, size_t entry) {
        return at <= head.size() && count <= (head.size() - at) / entry;
    };
    if (head.size() < kHeaderSize)
        return Error::fail("EGAHEAD is too short");
    const Header header(head.data());
    if (!table(header.pictureTable, header.pictures, kPictureEntry) ||
        !table(header.spriteTable, header.sprites, kSpriteEntry))
        return Error::fail("EGAHEAD's lists don't fit in it");
    std::vector<uint8_t> latchPlanes;
    std::vector<uint8_t> spritPlanes;
    if (Error err = unpack(latch, header.packed != 0, header.latchPlane * ega::kPlanes, "EGALATCH", latchPlanes))
        return err;
    if (Error err = unpack(sprit, header.packed != 0, header.spritPlane * kSpritePlanes, "EGASPRIT", spritPlanes))
        return err;

    out.glyphs.resize(header.glyphs);
    out.tiles.resize(header.tiles);
    bool fits = true;
    for (size_t i = 0; i < header.glyphs; ++i)
        fits &= readLatch(latchPlanes, header.latchPlane, header.glyphsAt + i * 8, 1, 8, out.glyphs[i]);
    for (size_t i = 0; i < header.tiles; ++i)
        fits &= readLatch(latchPlanes, header.latchPlane, header.tilesAt + i * 32, 2, 16, out.tiles[i]);
    for (size_t i = 0; i < header.pictures; ++i) {
        const auto entry = head.subspan(header.pictureTable + i * kPictureEntry, kPictureEntry);
        NamedPicture &picture = out.pictures.emplace_back();
        picture.name = readName(entry.subspan(8));
        fits &= readLatch(latchPlanes, header.latchPlane, header.picturesAt + readLE32(&entry[4]), readLE16(&entry[0]),
                          readLE16(&entry[2]), picture.picture);
    }
    if (!fits)
        return Error::fail("EGALATCH hasn't all that EGAHEAD lists");
    for (size_t i = 0; i < header.sprites; ++i) {
        const auto entry = head.subspan(header.spriteTable + i * kSpriteEntry, kSpriteEntry);
        Sprite &sprite = out.sprites.emplace_back();
        const int widthBytes = readLE16(&entry[0]);
        const int height = readLE16(&entry[2]);
        const size_t at = readLE16(&entry[4]) + size_t(readLE16(&entry[6])) * 16;
        if (at > header.spritPlane || size_t(widthBytes) * size_t(height) > header.spritPlane - at)
            return Error::fail("EGASPRIT hasn't all that EGAHEAD lists");
        sprite.picture = readPicture(std::span<const uint8_t>(spritPlanes).subspan(at), header.spritPlane, widthBytes,
                                     height, Mask::kLast);
        sprite.left = readLE16(&entry[8]) / kHitboxUnits;
        sprite.top = readLE16(&entry[10]) / kHitboxUnits;
        sprite.right = readLE16(&entry[12]) / kHitboxUnits;
        sprite.bottom = readLE16(&entry[14]) / kHitboxUnits;
        sprite.name = readName(entry.subspan(16, 12));
    }
    return Error::success();
}

} // namespace reluva::keen::vorticons
