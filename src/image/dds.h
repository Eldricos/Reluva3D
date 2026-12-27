// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/gfx3d.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::image::dds {

/** A DDS file's DDS_PIXELFORMAT. */
struct PixelFormat {
    uint32_t flags = 0; // DDPF_*: Flags' values
    uint32_t fourCC = 0;
    uint32_t bits = 0;
    uint32_t r = 0; // the channels' masks; a luminance format's grey is r's
    uint32_t g = 0;
    uint32_t b = 0;
    uint32_t a = 0;

    /** DDS_PIXELFORMAT's flags. */
    enum Flags : uint32_t {
        kAlphaPixels = 0x1,
        kAlpha = 0x2, // alpha alone
        kFourCC = 0x4,
        kRgb = 0x40,
        kYuv = 0x200,
        kLuminance = 0x20000,
    };
    /** Whether its pixels are DXT1 to DXT5's blocks. */
    bool compressed() const;
};

/** What a file holds: one picture, a cube's faces, or a volume's slices. */
enum class Kind { k2d, kCube, kVolume };

/** A level of a face: its size, and where its pixels are in the file. */
struct Level {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t depth = 1; // a volume's slices at this level
    size_t offset = 0;
    size_t size = 0;
};

/**
 * A DDS file's header and where each picture is in it
 * (docs/common/graphics/dds.md). Faces are a cube's, in the order +X, -X,
 * +Y, -Y, +Z, -Z, only those the file holds; a picture or a volume has one.
 */
struct Texture {
    Kind kind = Kind::k2d;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t depth = 1;
    uint32_t levels = 1;   // of each face, the first the largest
    uint32_t faceMask = 0; // a cube's faces, a bit each from +X (DDSCAPS2_CUBEMAP_POSITIVEX >> 10)
    PixelFormat format;
    uint32_t flags = 0; // the header's dwFlags
    uint32_t caps = 0;
    uint32_t caps2 = 0;
    std::vector<Level> pictures; // faces() x levels, face by face

    /** How many faces it has. */
    uint32_t faces() const { return levels ? uint32_t(pictures.size()) / levels : 0; }
    /** A face's level. */
    const Level &at(uint32_t face, uint32_t level) const { return pictures[size_t(face) * levels + level]; }
};

/** Whether the bytes start as a DDS file does ("DDS " and a header of 124 bytes). */
bool isDds(const std::vector<uint8_t> &file);

/**
 * Reads a DDS file's header, and finds each face's levels in it.
 * @return An error if it isn't DDS, is cut short of its pictures, has a
 *         DX10 header, or is in a format decode() can't read; the reason
 *         says which.
 */
Error read(const std::vector<uint8_t> &file, Texture &out);

/**
 * A face's level as RGBA8 (bytes R, G, B, A), rows top to bottom, a
 * volume's slices one after another. Formats without alpha are opaque.
 * DXT2 and DXT4 keep their colours multiplied by the alpha, as stored.
 */
Error decode(const std::vector<uint8_t> &file, const Texture &texture, uint32_t face, uint32_t level,
             std::vector<uint8_t> &rgba);

/** A file's pictures as the renderer takes them (gfx::Renderer3D::createTexture). */
struct TextureData {
    gfx::TextureDesc desc;
    std::vector<std::vector<uint8_t>> levels; // a cube's all six faces', face by face
    /** Each level's bytes, as createTexture takes them. */
    std::vector<const uint8_t *> pointers() const;
};

/**
 * A file read by read() as a texture: DXT blocks as they're stored (DXT2
 * and DXT4 as BC2 and BC3, their colours left multiplied by the alpha),
 * other formats decoded to RGBA8, and a cube's faces the file hasn't
 * given as zero bytes. Sampled linearly between its levels, wrapping.
 */
Error toTexture(const std::vector<uint8_t> &file, const Texture &texture, TextureData &out);

/**
 * Writes a DDS file of one uncompressed 2D picture or volume, or of DXT
 * blocks given as they're stored, with `levels` levels laid one after
 * another in `pixels` as read() finds them: for tests and tools.
 */
std::vector<uint8_t> write(const Texture &texture, const std::vector<uint8_t> &pixels);

} // namespace reluva::image::dds
