// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectDraw Surface files, from Microsoft's documentation of DDS_HEADER,
// DDS_PIXELFORMAT and the files' layout.

#include "image/dds.h"

#include "common/bytes.h"
#include "graphics/bc_decode.h"
#include "image/dxt.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <string>

namespace reluva::image::dds {

namespace {

constexpr uint32_t kMagic = 0x20534444; // "DDS "
constexpr size_t kHeader = 4 + 124;
constexpr uint32_t kDx10 = 0x30315844; // "DX10": DDS_HEADER_DXT10 follows, Direct3D 10's
// dwFlags
constexpr uint32_t kCapsFlags = 0x1 | 0x2 | 0x4 | 0x1000; // DDSD_CAPS, HEIGHT, WIDTH, PIXELFORMAT
constexpr uint32_t kMipMapCount = 0x20000;
constexpr uint32_t kLinearSize = 0x80000;
constexpr uint32_t kPitch = 0x8;
constexpr uint32_t kDepth = 0x800000;
// dwCaps and dwCaps2
constexpr uint32_t kComplex = 0x8;
constexpr uint32_t kTexture = 0x1000;
constexpr uint32_t kMipMap = 0x400000;
constexpr uint32_t kCubeMap = 0x200;
constexpr uint32_t kCubeFaces = 0xfc00;
constexpr uint32_t kVolume = 0x200000;
// Past this a side, a file is taken as damaged.
constexpr uint32_t kLargest = 16384;

size_t levelBytes(const PixelFormat &f, uint32_t width, uint32_t height, uint32_t depth) {
    if (f.compressed())
        return size_t(std::max(1u, (width + 3) / 4)) * std::max(1u, (height + 3) / 4) * dxtBlockBytes(f.fourCC) * depth;
    return size_t((width * f.bits + 7) / 8) * height * depth;
}

uint32_t fullChain(uint32_t width, uint32_t height, uint32_t depth) {
    return uint32_t(std::bit_width(std::max({width, height, depth})));
}

// A channel by its mask, scaled to 0 to 255.
uint8_t channel(uint32_t pixel, uint32_t mask) {
    if (!mask)
        return 0;
    const uint32_t max = mask >> std::countr_zero(mask);
    const uint32_t v = (pixel & mask) >> std::countr_zero(mask);
    return uint8_t((uint64_t(v) * 255 + max / 2) / max);
}

} // namespace

bool PixelFormat::compressed() const {
    return (flags & kFourCC) && isDxt(fourCC);
}

bool isDds(const std::vector<uint8_t> &file) {
    return file.size() >= kHeader && readLE32(file.data()) == kMagic && readLE32(file.data() + 4) == 124;
}

Error read(const std::vector<uint8_t> &file, Texture &out) {
    out = Texture();
    if (!isDds(file))
        return Error::fail("Not a DDS file");
    const uint8_t *h = file.data() + 4;
    out.flags = readLE32(h + 4);
    out.height = readLE32(h + 8);
    out.width = readLE32(h + 12);
    out.depth = readLE32(h + 20);
    const uint32_t mips = readLE32(h + 24);
    PixelFormat &f = out.format;
    f.flags = readLE32(h + 76);
    f.fourCC = readLE32(h + 80);
    f.bits = readLE32(h + 84);
    f.r = readLE32(h + 88);
    f.g = readLE32(h + 92);
    f.b = readLE32(h + 96);
    f.a = readLE32(h + 100);
    out.caps = readLE32(h + 104);
    out.caps2 = readLE32(h + 108);
    if (out.width == 0 || out.height == 0 || out.width > kLargest || out.height > kLargest)
        return Error::fail("A DDS file of " + std::to_string(out.width) + " x " + std::to_string(out.height));
    if (f.flags & PixelFormat::kFourCC) {
        if (f.fourCC == kDx10)
            return Error::fail("A DDS file with a DX10 header, which Direct3D 9 doesn't read");
        if (!isDxt(f.fourCC))
            return Error::fail("A DDS file of FourCC " + std::to_string(f.fourCC) + ", which isn't read");
    } else if ((f.bits != 8 && f.bits != 16 && f.bits != 24 && f.bits != 32) ||
               !(f.flags & (PixelFormat::kRgb | PixelFormat::kLuminance | PixelFormat::kAlpha)) ||
               (f.flags & PixelFormat::kYuv)) {
        return Error::fail("A DDS file of " + std::to_string(f.bits) + " bits a pixel in a format that isn't read");
    }
    // Writers don't always set the flags that say which fields hold, so
    // the caps decide, and a count of mipmaps is taken as it is.
    if (out.caps2 & kVolume) {
        out.kind = Kind::kVolume;
        if (out.depth == 0 || out.depth > kLargest)
            return Error::fail("A volume of depth " + std::to_string(out.depth));
    } else {
        out.depth = 1;
        out.kind = out.caps2 & kCubeMap ? Kind::kCube : Kind::k2d;
    }
    out.levels = std::max(1u, mips);
    if (out.levels > fullChain(out.width, out.height, out.depth))
        return Error::fail("A DDS file of " + std::to_string(out.levels) + " levels, more than its size has");
    // A cube's faces as its caps list them; a cube naming none is taken as
    // having all six (inferred: Direct3D 9 allows fewer).
    out.faceMask = out.kind == Kind::kCube ? (out.caps2 & kCubeFaces) >> 10 : 0;
    if (out.kind == Kind::kCube && !out.faceMask)
        out.faceMask = 0x3f;
    const uint32_t faces = out.kind == Kind::kCube ? uint32_t(std::popcount(out.faceMask)) : 1;
    size_t at = kHeader;
    for (uint32_t face = 0; face < faces; ++face) {
        uint32_t w = out.width;
        uint32_t ht = out.height;
        uint32_t d = out.depth;
        for (uint32_t level = 0; level < out.levels; ++level) {
            Level l{w, ht, d, at, levelBytes(f, w, ht, d)};
            if (l.size > file.size() - std::min(file.size(), at))
                return Error::fail("A DDS file cut short of its pictures");
            at += l.size;
            out.pictures.push_back(l);
            w = std::max(1u, w / 2), ht = std::max(1u, ht / 2), d = std::max(1u, d / 2);
        }
    }
    return Error::success();
}

Error decode(const std::vector<uint8_t> &file, const Texture &texture, uint32_t face, uint32_t level,
             std::vector<uint8_t> &rgba) {
    rgba.clear();
    if (face >= texture.faces() || level >= texture.levels)
        return Error::fail("No such face or level");
    const Level &l = texture.at(face, level);
    if (l.offset + l.size > file.size())
        return Error::fail("A DDS file cut short of its pictures");
    const PixelFormat &f = texture.format;
    const uint8_t *src = file.data() + l.offset;
    rgba.assign(size_t(l.width) * l.height * l.depth * 4, 0);
    if (f.compressed()) {
        gfx::decodeLevel(dxtFormat(f.fourCC), int(l.width), int(l.height), int(l.depth), src, rgba.data());
        return Error::success();
    }
    const uint32_t bytes = f.bits / 8;
    const bool grey = f.flags & PixelFormat::kLuminance;
    const bool alpha = f.flags & (PixelFormat::kAlphaPixels | PixelFormat::kAlpha);
    const bool alphaOnly = (f.flags & PixelFormat::kAlpha) && !(f.flags & (PixelFormat::kRgb | grey));
    const size_t count = size_t(l.width) * l.height * l.depth;
    for (size_t i = 0; i < count; ++i, src += bytes) {
        uint32_t p = 0;
        for (uint32_t b = 0; b < bytes; ++b)
            p |= uint32_t(src[b]) << (8 * b);
        uint8_t *out = &rgba[i * 4];
        if (alphaOnly) {
            out[0] = out[1] = out[2] = 0;
        } else if (grey) {
            out[0] = out[1] = out[2] = channel(p, f.r);
        } else {
            out[0] = channel(p, f.r), out[1] = channel(p, f.g), out[2] = channel(p, f.b);
        }
        out[3] = alpha && f.a ? channel(p, f.a) : 255;
    }
    return Error::success();
}

std::vector<const uint8_t *> TextureData::pointers() const {
    std::vector<const uint8_t *> out;
    out.reserve(levels.size());
    for (const std::vector<uint8_t> &l : levels)
        out.push_back(l.data());
    return out;
}

Error toTexture(const std::vector<uint8_t> &file, const Texture &texture, TextureData &out) {
    out = TextureData();
    gfx::TextureDesc &d = out.desc;
    d.type = texture.kind == Kind::kCube     ? gfx::TextureType::kCube
             : texture.kind == Kind::kVolume ? gfx::TextureType::kVolume
                                             : gfx::TextureType::k2D;
    const bool compressed = texture.format.compressed();
    d.format = compressed ? dxtFormat(texture.format.fourCC) : gfx::TextureFormat::kRgba8;
    d.width = int(texture.width);
    d.height = int(texture.height);
    d.depth = int(texture.depth);
    d.levels = int(texture.levels);
    const uint32_t faces = d.type == gfx::TextureType::kCube ? 6 : 1;
    uint32_t stored = 0; // the file's face for this one
    for (uint32_t face = 0; face < faces; ++face) {
        const bool present = d.type != gfx::TextureType::kCube || (texture.faceMask >> face & 1);
        for (uint32_t level = 0; level < texture.levels; ++level) {
            std::vector<uint8_t> &bytes = out.levels.emplace_back();
            if (!present) {
                bytes.assign(gfx::textureBytes(d.format, gfx::levelSize(d.width, int(level)),
                                               gfx::levelSize(d.height, int(level)), 1),
                             0);
            } else if (compressed) {
                const Level &l = texture.at(stored, level);
                if (l.offset + l.size > file.size())
                    return Error::fail("A DDS file cut short of its pictures");
                bytes.assign(file.begin() + std::ptrdiff_t(l.offset), file.begin() + std::ptrdiff_t(l.offset + l.size));
            } else if (Error err = decode(file, texture, stored, level, bytes)) {
                return err;
            }
        }
        stored += present;
    }
    return gfx::checkTexture(d, out.pointers());
}

std::vector<uint8_t> write(const Texture &texture, const std::vector<uint8_t> &pixels) {
    std::vector<uint8_t> file(kHeader, 0);
    uint8_t *h = file.data() + 4;
    writeLE32(file.data(), kMagic);
    const PixelFormat &f = texture.format;
    const bool volume = texture.kind == Kind::kVolume;
    const bool cube = texture.kind == Kind::kCube;
    writeLE32(h, 124);
    writeLE32(h + 4, kCapsFlags | (texture.levels > 1 ? kMipMapCount : 0) | (volume ? kDepth : 0) |
                         (f.compressed() ? kLinearSize : kPitch));
    writeLE32(h + 8, texture.height);
    writeLE32(h + 12, texture.width);
    writeLE32(h + 16, f.compressed() ? uint32_t(levelBytes(f, texture.width, texture.height, 1))
                                     : (texture.width * f.bits + 7) / 8);
    writeLE32(h + 20, volume ? texture.depth : 0);
    writeLE32(h + 24, texture.levels);
    writeLE32(h + 72, 32);
    writeLE32(h + 76, f.flags);
    writeLE32(h + 80, f.fourCC);
    writeLE32(h + 84, f.bits);
    writeLE32(h + 88, f.r);
    writeLE32(h + 92, f.g);
    writeLE32(h + 96, f.b);
    writeLE32(h + 100, f.a);
    const bool many = texture.levels > 1 || volume || cube;
    writeLE32(h + 104, kTexture | (many ? kComplex : 0) | (texture.levels > 1 ? kMipMap : 0));
    writeLE32(h + 108, (volume ? kVolume : 0) | (cube ? kCubeMap | (texture.faceMask & 0x3f) << 10 : 0));
    file.insert(file.end(), pixels.begin(), pixels.end());
    return file;
}

} // namespace reluva::image::dds
