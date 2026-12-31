// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::factor5 {

/** How a picture's pixels are stored: its format byte. */
enum class PixelCode : uint8_t {
    kIndexed4 = 0,   // into 16 colours; the left pixel in the high half
    kIndexed8 = 1,   // into 256 colours
    kColor16 = 2,    // 5 bits of red, 6 of green and 5 of blue, little-endian
    kColor24 = 3,    // red, green, blue; and alpha with kPixelAlpha
    kIntensity4 = 4, // a grey
    kIntensity8 = 5,
};

/** A picture's flag byte, for the bits whose meaning is known. */
///@{
constexpr uint8_t kPixelAlpha = 0x80;       // colours have an alpha; greys, a second plane of it
constexpr uint8_t kPixelKey = 0x40;         // one colour is see-through
constexpr uint8_t kPixelAlphaPlane4 = 0x08; // kColor16: a plane of 4-bit alpha after the pixels
constexpr uint8_t kPixelAlphaPlane8 = 0x04; // kColor16: one of 8-bit alpha
///@}

/** A picture or texture as its record gives it. */
struct PixelLayout {
    int w = 0;
    int h = 0;
    PixelCode code = PixelCode::kIndexed4;
    uint8_t flags = 0;
    uint32_t key = 0; // red in the lowest byte
};

/** How many bytes the pixels take, with their alpha plane; 0 for a format that isn't known. */
size_t pixelBytes(const PixelLayout &layout);
/** How many bytes a colour of the palette takes, and the whole palette (0 without one). */
///@{
size_t paletteColorBytes(const PixelLayout &layout);
size_t paletteBytes(const PixelLayout &layout);
///@}
/** Decodes pixels, and a palette when the format has one; each must be as long as it says. */
image::Image decodePixels(const PixelLayout &layout, std::span<const uint8_t> pixels, std::span<const uint8_t> palette);

/**
 * A picture on its own, as fonts and backdrops are
 * (docs/engines/factor5/games/rogue/formats/picture.md).
 */
Error parsePicture(std::span<const uint8_t> data, image::Image &out, PixelLayout &layout);

/** A picture with a name. */
struct NamedPicture {
    std::string name;
    PixelLayout layout;
    image::Image image;
};

/** The 52-byte record of a sprite or texture at `at`, its places counted from `base`. */
Error parsePictureRecord(std::span<const uint8_t> data, size_t at, size_t base, NamedPicture &out);
constexpr size_t kPictureRecordSize = 52;

/** A file of sprites: overlays, weapons' pictures, explosions (docs' sprites.md). */
Error parseSprites(std::span<const uint8_t> data, std::vector<NamedPicture> &out);

/** The size of a picture's header. */
constexpr size_t kPictureHeaderSize = 12;

} // namespace reluva::factor5
