// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::image {

/**
 * A decoded picture: rows top to bottom, 4 bytes per pixel in memory order
 * R, G, B, A (opaque formats get A = 255).
 */
struct Image {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> rgba;

    /** The pixel at (x, y)'s 4 bytes; not checked against the size. */
    ///@{
    uint8_t *pixel(int x, int y) { return rgba.data() + (static_cast<size_t>(y) * w + x) * 4; }
    const uint8_t *pixel(int x, int y) const { return rgba.data() + (static_cast<size_t>(y) * w + x) * 4; }
    ///@}
};

/**
 * Decodes a TGA (uncompressed or RLE; true-colour, grey or colour-mapped,
 * either row order), JPEG (baseline or progressive), PNG, BMP, GIF (its
 * first frame), Photoshop (its flattened picture) or uncompressed TIFF
 * file, told apart by their
 * contents. Uses stb_image (third_party/stb), but for TIFFs.
 * @return An error with the reason if it can't; `out` is then empty.
 */
Error decode(const std::vector<uint8_t> &data, Image &out);

/**
 * Encodes the image as an uncompressed TGA (bottom row first, as most
 * programs write them): 24-bit, alpha dropped, or 32-bit keeping it.
 */
std::vector<uint8_t> encodeTga(const Image &img, bool alpha = false);

/**
 * Encodes the image as a PNG (8-bit RGBA, its rows stored without
 * compression: larger than a compressing encoder's, read by every program).
 */
std::vector<uint8_t> encodePng(const Image &img);

/**
 * Encodes the image as a baseline JPEG (JFIF, 4:2:0 chroma), alpha
 * dropped; empty for an empty image or one over 65535 pixels a side.
 * @param quality 1-100: 50 gives T.81 Annex K's example tables, 100 the
 *                finest steps.
 */
std::vector<uint8_t> encodeJpeg(const Image &img, int quality = 85);

/**
 * Copies the image into an RGBA32 surface with its top-left corner at
 * (x, y), clipped to it, blending by alpha over what's there; the pixels
 * written are left opaque. A surface of another format is left as it is.
 * @param opacity 0-255: the whole image made that much see-through on top.
 */
void blit(Surface &dst, const Image &img, int x, int y, int opacity = 255);
/**
 * The same over a surface that may be transparent (an overlay): blended
 * by both alphas, the result's kept, so it can go over something else.
 * Over an opaque surface it comes to blit's.
 */
void blitOver(Surface &dst, const Image &img, int x, int y);

} // namespace reluva::image
