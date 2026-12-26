// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// D3DX9's textures, from Microsoft's documentation of each function: made
// from DDS and TGA files in memory, made empty, filled by the program's
// function, filtered into their smaller levels, and saved as DDS files.
// Every texture is made, locked and unlocked through the device's and the
// texture's own vtables, as the program's device is whatever it is.

#include "common/bytes.h"
#include "common/log.h"
#include "emulation/x86/directx/d3dx9_internal.h"
#include "emulation/x86/win32.h"
#include "image/dds.h"
#include "image/dxt.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace reluva::x86::d3dx9 {

namespace {

// D3DXIMAGE_FILEFORMAT
constexpr uint32_t kFileTga = 2;
constexpr uint32_t kFileDds = 4;
// D3DFORMAT
constexpr uint32_t kR8G8B8 = 20;
constexpr uint32_t kA8R8G8B8 = 21;
constexpr uint32_t kX8R8G8B8 = 22;
constexpr uint32_t kR5G6B5 = 23;
constexpr uint32_t kX1R5G5B5 = 24;
constexpr uint32_t kA1R5G5B5 = 25;
constexpr uint32_t kA4R4G4B4 = 26;
constexpr uint32_t kA8 = 28;
constexpr uint32_t kX4R4G4B4 = 30;
constexpr uint32_t kA8B8G8R8 = 32;
constexpr uint32_t kX8B8G8R8 = 33;
constexpr uint32_t kP8 = 41;
constexpr uint32_t kL8 = 50;
constexpr uint32_t kA8L8 = 51;
constexpr uint32_t kR32F = 114;
constexpr uint32_t kG32R32F = 115;
constexpr uint32_t kA32B32G32R32F = 116;

// A D3DFORMAT's texels: bits each, or bytes a 4 x 4 block.
struct Shape {
    uint32_t bits = 0;
    uint32_t blockBytes = 0;
};

std::optional<Shape> shapeOf(uint32_t format) {
    switch (format) {
    case kA8:
    case kL8:
    case kP8:
        return Shape{8, 0};
    case kR5G6B5:
    case kX1R5G5B5:
    case kA1R5G5B5:
    case kA4R4G4B4:
    case kX4R4G4B4:
    case kA8L8:
        return Shape{16, 0};
    case kR8G8B8:
        return Shape{24, 0};
    case kA8R8G8B8:
    case kX8R8G8B8:
    case kA8B8G8R8:
    case kX8B8G8R8:
    case kR32F:
        return Shape{32, 0};
    case kG32R32F:
        return Shape{64, 0};
    case kA32B32G32R32F:
        return Shape{128, 0};
    case image::kDxt1:
        return Shape{0, 8};
    case image::kDxt2:
    case image::kDxt3:
    case image::kDxt4:
    case image::kDxt5:
        return Shape{0, 16};
    default:
        return std::nullopt;
    }
}

// A level's bytes a row (of blocks, for DXT), and its rows.
uint32_t rowBytes(const Shape &s, uint32_t width) {
    return s.blockBytes ? std::max(1u, (width + 3) / 4) * s.blockBytes : width * s.bits / 8;
}

uint32_t rowCount(const Shape &s, uint32_t height) {
    return s.blockBytes ? std::max(1u, (height + 3) / 4) : height;
}

uint32_t pow2(uint32_t n) {
    return n <= 1 ? 1 : std::bit_ceil(n);
}

uint32_t fullChain(uint32_t w, uint32_t h, uint32_t d) {
    return uint32_t(std::bit_width(std::max({w, h, d, 1u})));
}

uint32_t toUnorm(float v, uint32_t most) {
    const float clamped = std::clamp(v, 0.0f, 1.0f);
    return uint32_t(clamped * float(most) + 0.5f);
}

float fromUnorm(uint32_t v, uint32_t most) {
    return float(v) / float(most);
}

// Luminance from a colour by Rec. 709's weights: which weights D3DX uses
// isn't known.
float luminance(const Texel &t) {
    return 0.2126f * t[0] + 0.7152f * t[1] + 0.0722f * t[2];
}

// A DDS file's D3DFORMAT, by its FourCC or its masks; 0 for one D3DX has no name for.
uint32_t formatOf(const image::dds::PixelFormat &f) {
    using PF = image::dds::PixelFormat;
    if (f.flags & PF::kFourCC)
        return f.fourCC;
    const bool alpha = f.flags & PF::kAlphaPixels;
    if (f.flags & PF::kLuminance)
        return f.bits == 8 && !alpha ? kL8 : f.bits == 16 && alpha && f.r == 0xff && f.a == 0xff00 ? kA8L8 : 0;
    if (!(f.flags & PF::kRgb))
        return f.bits == 8 && f.a == 0xff ? kA8 : 0;
    const uint32_t a = alpha ? f.a : 0;
    struct Known {
        uint32_t bits;
        uint32_t r;
        uint32_t g;
        uint32_t b;
        uint32_t a;
        uint32_t format;
    };
    static constexpr Known kKnown[] = {
        {32, 0xff0000, 0xff00, 0xff, 0xff000000u, kA8R8G8B8},
        {32, 0xff0000, 0xff00, 0xff, 0, kX8R8G8B8},
        {32, 0xff, 0xff00, 0xff0000, 0xff000000u, kA8B8G8R8},
        {32, 0xff, 0xff00, 0xff0000, 0, kX8B8G8R8},
        {24, 0xff0000, 0xff00, 0xff, 0, kR8G8B8},
        {16, 0xf800, 0x07e0, 0x001f, 0, kR5G6B5},
        {16, 0x7c00, 0x03e0, 0x001f, 0, kX1R5G5B5},
        {16, 0x7c00, 0x03e0, 0x001f, 0x8000, kA1R5G5B5},
        {16, 0x0f00, 0x00f0, 0x000f, 0xf000, kA4R4G4B4},
        {16, 0x0f00, 0x00f0, 0x000f, 0, kX4R4G4B4},
    };
    for (const Known &k : kKnown)
        if (f.bits == k.bits && f.r == k.r && f.g == k.g && f.b == k.b && a == k.a)
            return k.format;
    return 0;
}

// The DDS_PIXELFORMAT a D3DFORMAT is saved with; nothing for one not saved.
std::optional<image::dds::PixelFormat> pixelFormatOf(uint32_t format) {
    using PF = image::dds::PixelFormat;
    struct Known {
        uint32_t format;
        PF pf;
    };
    static const Known kKnown[] = {
        {kA8R8G8B8, {PF::kRgb | PF::kAlphaPixels, 0, 32, 0xff0000, 0xff00, 0xff, 0xff000000u}},
        {kX8R8G8B8, {PF::kRgb, 0, 32, 0xff0000, 0xff00, 0xff, 0}},
        {kA8B8G8R8, {PF::kRgb | PF::kAlphaPixels, 0, 32, 0xff, 0xff00, 0xff0000, 0xff000000u}},
        {kX8B8G8R8, {PF::kRgb, 0, 32, 0xff, 0xff00, 0xff0000, 0}},
        {kR8G8B8, {PF::kRgb, 0, 24, 0xff0000, 0xff00, 0xff, 0}},
        {kR5G6B5, {PF::kRgb, 0, 16, 0xf800, 0x07e0, 0x001f, 0}},
        {kX1R5G5B5, {PF::kRgb, 0, 16, 0x7c00, 0x03e0, 0x001f, 0}},
        {kA1R5G5B5, {PF::kRgb | PF::kAlphaPixels, 0, 16, 0x7c00, 0x03e0, 0x001f, 0x8000}},
        {kA4R4G4B4, {PF::kRgb | PF::kAlphaPixels, 0, 16, 0x0f00, 0x00f0, 0x000f, 0xf000}},
        {kX4R4G4B4, {PF::kRgb, 0, 16, 0x0f00, 0x00f0, 0x000f, 0}},
        {kL8, {PF::kLuminance, 0, 8, 0xff, 0, 0, 0}},
        {kA8L8, {PF::kLuminance | PF::kAlphaPixels, 0, 16, 0xff, 0, 0, 0xff00}},
        {kA8, {PF::kAlpha, 0, 8, 0, 0, 0, 0xff}},
    };
    for (const Known &k : kKnown)
        if (k.format == format)
            return k.pf;
    if (image::isDxt(format) || format == kR32F || format == kG32R32F || format == kA32B32G32R32F)
        return PF{PF::kFourCC, format, 0, 0, 0, 0, 0};
    return std::nullopt;
}

// D3DXIMAGE_INFO: Width, Height, Depth, MipLevels, Format, ResourceType, ImageFileFormat.
using ImageInfo = std::array<uint32_t, 7>;

std::optional<ImageInfo> ddsInfo(const std::vector<uint8_t> &file) {
    image::dds::Texture t;
    if (image::dds::read(file, t))
        return std::nullopt;
    const uint32_t format = formatOf(t.format);
    if (!format)
        return std::nullopt;
    const uint32_t type = t.kind == image::dds::Kind::kVolume ? kVolumeTexture
                          : t.kind == image::dds::Kind::kCube ? kCubeTexture
                                                              : kTexture;
    return ImageInfo{t.width, t.height, t.depth, t.levels, format, type, kFileDds};
}

// A TGA's, from its 18-byte header: true colour (2, 10), grey (3, 11) or
// colour-mapped (1, 9).
std::optional<ImageInfo> tgaInfo(const std::vector<uint8_t> &file) {
    if (file.size() < 18 || file[1] > 1)
        return std::nullopt;
    const uint32_t type = file[2] & ~8u;
    const uint32_t width = readLE16(&file[12]);
    const uint32_t height = readLE16(&file[14]);
    const uint32_t bits = file[16];
    const uint32_t alphaBits = file[17] & 15;
    uint32_t format = 0;
    if (type == 2) {
        format = bits == 32   ? (alphaBits ? kA8R8G8B8 : kX8R8G8B8)
                 : bits == 24 ? kR8G8B8
                 : bits == 16 ? (alphaBits ? kA1R5G5B5 : kX1R5G5B5)
                 : bits == 15 ? kX1R5G5B5
                              : 0;
    } else if (type == 3 && bits == 8) {
        format = kL8;
    } else if (type == 1 && file[1] == 1 && bits == 8) {
        format = kP8;
    }
    if (!format || !width || !height)
        return std::nullopt;
    return ImageInfo{width, height, 1, 1, format, kTexture, kFileTga};
}

std::optional<ImageInfo> imageInfo(const std::vector<uint8_t> &file) {
    return image::dds::isDds(file) ? ddsInfo(file) : tgaInfo(file);
}

// A true-colour or grey TGA's texels, top row first; nothing for a
// colour-mapped one, or one cut short.
std::optional<std::vector<Texel>> tgaTexels(const std::vector<uint8_t> &file, const ImageInfo &info) {
    const uint32_t type = file[2];
    if (type != 2 && type != 3 && type != 10 && type != 11)
        return std::nullopt;
    const uint32_t width = info[0];
    const uint32_t height = info[1];
    const uint32_t bytes = (uint32_t(file[16]) + 7) / 8;
    const bool alpha = info[4] == kA8R8G8B8 || info[4] == kA1R5G5B5;
    size_t at = 18 + file[0] + (file[1] ? readLE16(&file[5]) * ((uint32_t(file[7]) + 7) / 8) : 0);
    std::vector<uint8_t> raw;
    raw.reserve(size_t(width) * height * bytes);
    const size_t want = size_t(width) * height * bytes;
    while (raw.size() < want) {
        if (type < 9) {
            if (at + want > file.size())
                return std::nullopt;
            raw.insert(raw.end(), file.begin() + ptrdiff_t(at), file.begin() + ptrdiff_t(at + want));
            break;
        }
        if (at >= file.size())
            return std::nullopt;
        const uint8_t packet = file[at++];
        const size_t count = (packet & 0x7f) + 1u;
        const size_t take = packet & 0x80 ? bytes : count * bytes;
        if (at + take > file.size())
            return std::nullopt;
        for (size_t i = 0; i < (packet & 0x80 ? count : 1); ++i)
            raw.insert(raw.end(), file.begin() + ptrdiff_t(at), file.begin() + ptrdiff_t(at + take));
        at += take;
    }
    raw.resize(want);
    const bool topFirst = file[17] & 0x20;
    std::vector<Texel> out(size_t(width) * height);
    for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < width; ++x) {
            const uint8_t *p = &raw[(size_t(y) * width + x) * bytes];
            Texel &t = out[size_t(topFirst ? y : height - 1 - y) * width + x];
            if (bytes == 1) {
                t = {fromUnorm(p[0], 255), fromUnorm(p[0], 255), fromUnorm(p[0], 255), 1};
            } else if (bytes == 2) {
                const uint32_t v = readLE16(p);
                t = {fromUnorm(v >> 10 & 31, 31), fromUnorm(v >> 5 & 31, 31), fromUnorm(v & 31, 31),
                     alpha ? float(v >> 15) : 1.0f};
            } else {
                t = {fromUnorm(p[2], 255), fromUnorm(p[1], 255), fromUnorm(p[0], 255),
                     bytes == 4 && alpha ? fromUnorm(p[3], 255) : 1.0f};
            }
        }
    return out;
}

// DXT's 5:6:5 colours.
uint32_t to565(const Texel &t) {
    return toUnorm(t[0], 31) << 11 | toUnorm(t[1], 63) << 5 | toUnorm(t[2], 31);
}

Texel from565(uint32_t c) {
    return {fromUnorm(c >> 11 & 31, 31), fromUnorm(c >> 5 & 63, 63), fromUnorm(c & 31, 31), 1};
}

float distance2(const Texel &a, const Texel &b) {
    const float r = a[0] - b[0];
    const float g = a[1] - b[1];
    const float bl = a[2] - b[2];
    return r * r + g * g + bl * bl;
}

// A block's colour half: two 5:6:5 colours and 2-bit indices. DXT1 with a
// texel under half alpha takes the three-colour mode, index 3 transparent.
void encodeColours(const Texel block[16], bool dxt1, uint8_t out[8]) {
    bool transparent = false;
    for (int i = 0; i < 16; ++i)
        transparent = transparent || (dxt1 && block[i][3] < 0.5f);
    int first = 0;
    int second = 0;
    float furthest = -1;
    for (int i = 0; i < 16; ++i)
        for (int j = i + 1; j < 16; ++j)
            if (const float d = distance2(block[i], block[j]); d > furthest)
                furthest = d, first = i, second = j;
    uint32_t c0 = to565(block[first]);
    uint32_t c1 = to565(block[second]);
    // Four colours want c0 > c1, three c0 <= c1.
    if (transparent ? c0 > c1 : c0 < c1)
        std::swap(c0, c1);
    const Texel e0 = from565(c0);
    const Texel e1 = from565(c1);
    Texel palette[4] = {e0, e1, {}, {}};
    const bool four = c0 > c1;
    for (int k = 0; k < 3; ++k) {
        palette[2][k] = four ? (2 * e0[k] + e1[k]) / 3 : (e0[k] + e1[k]) / 2;
        palette[3][k] = four ? (e0[k] + 2 * e1[k]) / 3 : 0;
    }
    uint32_t indices = 0;
    for (int i = 0; i < 16; ++i) {
        uint32_t best = 0;
        if (transparent && block[i][3] < 0.5f) {
            best = 3;
        } else {
            float nearest = distance2(block[i], palette[0]);
            for (uint32_t k = 1; k < (four ? 4u : 3u); ++k)
                if (const float d = distance2(block[i], palette[k]); d < nearest)
                    nearest = d, best = k;
        }
        indices |= best << (2 * i);
    }
    writeLE16(out, uint16_t(c0));
    writeLE16(out + 2, uint16_t(c1));
    writeLE32(out + 4, indices);
}

// DXT5's alpha half: its least and most alpha and the 6 between, 3-bit indices.
void encodeAlpha(const Texel block[16], uint8_t out[8]) {
    uint32_t a0 = 0;
    uint32_t a1 = 255;
    for (int i = 0; i < 16; ++i) {
        a0 = std::max(a0, toUnorm(block[i][3], 255));
        a1 = std::min(a1, toUnorm(block[i][3], 255));
    }
    uint64_t indices = 0;
    if (a0 > a1) {
        for (int i = 0; i < 16; ++i) {
            const float a = float(toUnorm(block[i][3], 255));
            uint64_t best = 0;
            float nearest = 1e9f;
            for (uint32_t k = 0; k < 8; ++k) {
                // Index 0 is a0, 1 a1, 2 to 7 the steps from a0 to a1.
                const float v = k == 0 ? float(a0) : k == 1 ? float(a1) : (float(8 - k) * a0 + float(k - 1) * a1) / 7;
                if (const float d = (a - v) * (a - v); d < nearest)
                    nearest = d, best = k;
            }
            indices |= best << (3 * i);
        }
    }
    out[0] = uint8_t(a0);
    out[1] = uint8_t(a1);
    for (int b = 0; b < 6; ++b)
        out[2 + b] = uint8_t(indices >> (8 * b));
}

} // namespace

uint32_t levelBytes(uint32_t format, uint32_t width, uint32_t height, uint32_t depth) {
    const std::optional<Shape> s = shapeOf(format);
    return s ? rowBytes(*s, width) * rowCount(*s, height) * depth : 0;
}

std::optional<std::vector<Texel>> readTexels(Cpu &c, const Locked &l) {
    const std::optional<Shape> s = shapeOf(l.format);
    if (!s || l.format == kP8)
        return std::nullopt;
    std::vector<Texel> out(size_t(l.width) * l.height * l.depth);
    for (uint32_t z = 0; z < l.depth; ++z) {
        const uint32_t slice = l.bits + z * l.slicePitch;
        if (s->blockBytes) {
            for (uint32_t by = 0; by < rowCount(*s, l.height); ++by)
                for (uint32_t bx = 0; bx < std::max(1u, (l.width + 3) / 4); ++bx) {
                    const uint32_t at = slice + by * l.pitch + bx * s->blockBytes;
                    if (!c.valid(at, s->blockBytes))
                        return std::nullopt;
                    uint32_t pixels[16];
                    image::decodeDxtBlock(l.format, c.bytes() + at, pixels);
                    for (uint32_t i = 0; i < 16; ++i) {
                        const uint32_t x = bx * 4 + i % 4;
                        const uint32_t y = by * 4 + i / 4;
                        if (x < l.width && y < l.height)
                            out[(size_t(z) * l.height + y) * l.width + x] = {
                                fromUnorm(pixels[i] >> 16 & 255, 255), fromUnorm(pixels[i] >> 8 & 255, 255),
                                fromUnorm(pixels[i] & 255, 255), fromUnorm(pixels[i] >> 24, 255)};
                    }
                }
            continue;
        }
        for (uint32_t y = 0; y < l.height; ++y) {
            const uint32_t row = slice + y * l.pitch;
            if (!c.valid(row, rowBytes(*s, l.width)))
                return std::nullopt;
            for (uint32_t x = 0; x < l.width; ++x) {
                const uint8_t *p = c.bytes() + row + x * s->bits / 8;
                Texel &t = out[(size_t(z) * l.height + y) * l.width + x];
                const uint32_t v16 = readLE16(p);
                const uint32_t v32 = s->bits >= 32 ? readLE32(p) : 0;
                const auto f = [&](int i) { return std::bit_cast<float>(readLE32(p + 4 * i)); };
                switch (l.format) {
                case kA8R8G8B8:
                case kX8R8G8B8:
                    t = {fromUnorm(v32 >> 16 & 255, 255), fromUnorm(v32 >> 8 & 255, 255), fromUnorm(v32 & 255, 255),
                         l.format == kA8R8G8B8 ? fromUnorm(v32 >> 24, 255) : 1.0f};
                    break;
                case kA8B8G8R8:
                case kX8B8G8R8:
                    t = {fromUnorm(v32 & 255, 255), fromUnorm(v32 >> 8 & 255, 255), fromUnorm(v32 >> 16 & 255, 255),
                         l.format == kA8B8G8R8 ? fromUnorm(v32 >> 24, 255) : 1.0f};
                    break;
                case kR8G8B8:
                    t = {fromUnorm(p[2], 255), fromUnorm(p[1], 255), fromUnorm(p[0], 255), 1};
                    break;
                case kR5G6B5:
                    t = from565(v16);
                    break;
                case kX1R5G5B5:
                case kA1R5G5B5:
                    t = {fromUnorm(v16 >> 10 & 31, 31), fromUnorm(v16 >> 5 & 31, 31), fromUnorm(v16 & 31, 31),
                         l.format == kA1R5G5B5 ? float(v16 >> 15) : 1.0f};
                    break;
                case kA4R4G4B4:
                case kX4R4G4B4:
                    t = {fromUnorm(v16 >> 8 & 15, 15), fromUnorm(v16 >> 4 & 15, 15), fromUnorm(v16 & 15, 15),
                         l.format == kA4R4G4B4 ? fromUnorm(v16 >> 12, 15) : 1.0f};
                    break;
                case kA8:
                    t = {0, 0, 0, fromUnorm(p[0], 255)};
                    break;
                case kL8:
                    t = {fromUnorm(p[0], 255), fromUnorm(p[0], 255), fromUnorm(p[0], 255), 1};
                    break;
                case kA8L8:
                    t = {fromUnorm(p[0], 255), fromUnorm(p[0], 255), fromUnorm(p[0], 255), fromUnorm(p[1], 255)};
                    break;
                case kR32F: // the channels a format hasn't are 1, as the documentation's table of them says
                    t = {f(0), 1, 1, 1};
                    break;
                case kG32R32F:
                    t = {f(0), f(1), 1, 1};
                    break;
                default:
                    t = {f(0), f(1), f(2), f(3)};
                    break;
                }
            }
        }
    }
    return out;
}

bool writeTexels(Cpu &c, const Locked &l, const std::vector<Texel> &texels) {
    const std::optional<Shape> s = shapeOf(l.format);
    if (!s || l.format == kP8 || texels.size() < size_t(l.width) * l.height * l.depth)
        return false;
    for (uint32_t z = 0; z < l.depth; ++z) {
        const uint32_t slice = l.bits + z * l.slicePitch;
        const auto at = [&](uint32_t x, uint32_t y) -> const Texel & {
            return texels[(size_t(z) * l.height + std::min(y, l.height - 1)) * l.width + std::min(x, l.width - 1)];
        };
        if (s->blockBytes) {
            for (uint32_t by = 0; by < rowCount(*s, l.height); ++by)
                for (uint32_t bx = 0; bx < std::max(1u, (l.width + 3) / 4); ++bx) {
                    const uint32_t to = slice + by * l.pitch + bx * s->blockBytes;
                    if (!c.valid(to, s->blockBytes))
                        return false;
                    Texel block[16];
                    for (uint32_t i = 0; i < 16; ++i)
                        block[i] = at(bx * 4 + i % 4, by * 4 + i / 4);
                    uint8_t *out = c.pixels() + to;
                    if (l.format == image::kDxt1) {
                        encodeColours(block, true, out);
                        continue;
                    }
                    if (l.format == image::kDxt2 || l.format == image::kDxt3) {
                        uint64_t alpha = 0;
                        for (uint32_t i = 0; i < 16; ++i)
                            alpha |= uint64_t(toUnorm(block[i][3], 15)) << (4 * i);
                        writeLE32(out, uint32_t(alpha));
                        writeLE32(out + 4, uint32_t(alpha >> 32));
                    } else {
                        encodeAlpha(block, out);
                    }
                    encodeColours(block, false, out + 8);
                }
            continue;
        }
        for (uint32_t y = 0; y < l.height; ++y) {
            const uint32_t row = slice + y * l.pitch;
            if (!c.valid(row, rowBytes(*s, l.width)))
                return false;
            for (uint32_t x = 0; x < l.width; ++x) {
                uint8_t *p = c.pixels() + row + x * s->bits / 8;
                const Texel &t = at(x, y);
                const auto rgb8 = [&](bool bgr) {
                    const uint32_t r = toUnorm(t[0], 255);
                    const uint32_t b = toUnorm(t[2], 255);
                    return (bgr ? b << 16 | r : r << 16 | b) | toUnorm(t[1], 255) << 8;
                };
                const auto f = [&](int i, float v) { writeLE32(p + 4 * i, std::bit_cast<uint32_t>(v)); };
                switch (l.format) {
                case kA8R8G8B8:
                case kX8R8G8B8:
                    writeLE32(p, rgb8(false) | (l.format == kA8R8G8B8 ? toUnorm(t[3], 255) : 255) << 24);
                    break;
                case kA8B8G8R8:
                case kX8B8G8R8:
                    writeLE32(p, rgb8(true) | (l.format == kA8B8G8R8 ? toUnorm(t[3], 255) : 255) << 24);
                    break;
                case kR8G8B8:
                    p[0] = uint8_t(toUnorm(t[2], 255)), p[1] = uint8_t(toUnorm(t[1], 255));
                    p[2] = uint8_t(toUnorm(t[0], 255));
                    break;
                case kR5G6B5:
                    writeLE16(p, uint16_t(to565(t)));
                    break;
                case kX1R5G5B5:
                case kA1R5G5B5:
                    writeLE16(p, uint16_t((l.format == kA1R5G5B5 ? toUnorm(t[3], 1) : 1) << 15 |
                                          toUnorm(t[0], 31) << 10 | toUnorm(t[1], 31) << 5 | toUnorm(t[2], 31)));
                    break;
                case kA4R4G4B4:
                case kX4R4G4B4:
                    writeLE16(p, uint16_t((l.format == kA4R4G4B4 ? toUnorm(t[3], 15) : 15) << 12 |
                                          toUnorm(t[0], 15) << 8 | toUnorm(t[1], 15) << 4 | toUnorm(t[2], 15)));
                    break;
                case kA8:
                    p[0] = uint8_t(toUnorm(t[3], 255));
                    break;
                case kL8:
                    p[0] = uint8_t(toUnorm(luminance(t), 255));
                    break;
                case kA8L8:
                    p[0] = uint8_t(toUnorm(luminance(t), 255)), p[1] = uint8_t(toUnorm(t[3], 255));
                    break;
                case kR32F:
                    f(0, t[0]);
                    break;
                case kG32R32F:
                    f(0, t[0]), f(1, t[1]);
                    break;
                default:
                    f(0, t[0]), f(1, t[1]), f(2, t[2]), f(3, t[3]);
                    break;
                }
            }
        }
    }
    return true;
}

namespace {

// Memory of the process's for a call's out arguments, freed after.
class Scratch {
public:
    Scratch(Win32Process &process, uint32_t size) : _process(process), _at(process.memory().alloc(size)) {}
    ~Scratch() {
        if (_at)
            _process.memory().free(_at);
    }
    Scratch(const Scratch &) = delete;
    Scratch &operator=(const Scratch &) = delete;
    uint32_t operator+(uint32_t offset) const { return _at + offset; }
    explicit operator bool() const { return _at != 0; }

private:
    Win32Process &_process;
    uint32_t _at;
};

// A texture's kind, levels and faces, through its vtable.
struct TextureOf {
    uint32_t type = 0;
    uint32_t levels = 0;
    uint32_t faces = 1;
};

std::optional<TextureOf> textureOf(Shared &s, Cpu &c, uint32_t texture) {
    if (!c.valid(texture, 4))
        return std::nullopt;
    TextureOf t;
    t.type = s.call(c, texture, kResourceGetType, {});
    if (t.type != kTexture && t.type != kCubeTexture && t.type != kVolumeTexture)
        return std::nullopt;
    t.levels = s.call(c, texture, kTextureGetLevelCount, {});
    t.faces = t.type == kCubeTexture ? 6 : 1;
    if (!t.levels || t.levels > 16)
        return std::nullopt;
    return t;
}

// Locks a face's level: its D3DSURFACE_DESC or D3DVOLUME_DESC, then
// LockRect or LockBox.
uint32_t lockLevel(Shared &s, Cpu &c, uint32_t texture, const TextureOf &t, uint32_t face, uint32_t level, Locked &out,
                   uint32_t flags) {
    Scratch m(s.process, 48);
    if (!m)
        return kOutOfMemory;
    if (const uint32_t r = s.call(c, texture, kTextureGetLevelDesc, {level, m + 0}))
        return r;
    const bool volume = t.type == kVolumeTexture;
    out.format = c.read32(m + 0);
    out.width = c.read32(m + (volume ? 16 : 24));
    out.height = c.read32(m + (volume ? 20 : 28));
    out.depth = volume ? c.read32(m + 24) : 1;
    const uint32_t locked = m + 32;
    const uint32_t r = t.type == kCubeTexture ? s.call(c, texture, kTextureLock, {face, level, locked, 0, flags})
                                              : s.call(c, texture, kTextureLock, {level, locked, 0, flags});
    if (r)
        return r;
    out.pitch = c.read32(locked);
    out.slicePitch = volume ? c.read32(locked + 4) : 0;
    out.bits = c.read32(locked + (volume ? 8 : 4));
    return kOk;
}

uint32_t unlockLevel(Shared &s, Cpu &c, uint32_t texture, const TextureOf &t, uint32_t face, uint32_t level) {
    return t.type == kCubeTexture ? s.call(c, texture, kTextureUnlock, {face, level})
                                  : s.call(c, texture, kTextureUnlock, {level});
}

// The next level down by a box filter: each texel the mean of the 2 x 2
// (x 2, for a volume) above it, a side of 1 staying 1.
std::vector<Texel> halve(const std::vector<Texel> &in, uint32_t w, uint32_t h, uint32_t d) {
    const uint32_t w2 = std::max(1u, w / 2);
    const uint32_t h2 = std::max(1u, h / 2);
    const uint32_t d2 = std::max(1u, d / 2);
    std::vector<Texel> out(size_t(w2) * h2 * d2);
    for (uint32_t z = 0; z < d2; ++z)
        for (uint32_t y = 0; y < h2; ++y)
            for (uint32_t x = 0; x < w2; ++x) {
                Texel sum{};
                uint32_t n = 0;
                for (uint32_t dz = 0; dz < (d > 1 ? 2u : 1u); ++dz)
                    for (uint32_t dy = 0; dy < (h > 1 ? 2u : 1u); ++dy)
                        for (uint32_t dx = 0; dx < (w > 1 ? 2u : 1u); ++dx) {
                            const Texel &t = in[(size_t(z * 2 + dz) * h + y * 2 + dy) * w + x * 2 + dx];
                            for (int k = 0; k < 4; ++k)
                                sum[k] += t[k];
                            ++n;
                        }
                Texel &o = out[(size_t(z) * h2 + y) * w2 + x];
                for (int k = 0; k < 4; ++k)
                    o[k] = sum[k] / float(n);
            }
    return out;
}

// Texels to another size by taking the nearest: D3DX's own filters for
// this aren't known in their detail.
std::vector<Texel> resize(const std::vector<Texel> &in, uint32_t w, uint32_t h, uint32_t d, uint32_t w2, uint32_t h2,
                          uint32_t d2) {
    std::vector<Texel> out(size_t(w2) * h2 * d2);
    for (uint32_t z = 0; z < d2; ++z)
        for (uint32_t y = 0; y < h2; ++y)
            for (uint32_t x = 0; x < w2; ++x)
                out[(size_t(z) * h2 + y) * w2 + x] = in[(size_t(z * d / d2) * h + y * h / h2) * w + x * w / w2];
    return out;
}

// What the program asked a texture from a file to be.
struct Wanted {
    uint32_t type;
    uint32_t width = kDefault;
    uint32_t height = kDefault;
    uint32_t depth = kDefault;
    uint32_t levels = kDefault;
    uint32_t usage = 0;
    uint32_t format = 0;
    uint32_t pool = 1; // D3DPOOL_MANAGED
    uint32_t colorKey = 0;
    uint32_t info = 0;
    uint32_t out = 0;
};

uint32_t sizeFrom(uint32_t asked, uint32_t file) {
    if (asked == 0 || asked == kDefault)
        return pow2(file);
    return asked == kDefaultNonPow2 || asked == kFromFile ? file : asked;
}

// D3DXCreate*TextureFromFileInMemory(Ex)'s work: the file read, the texture
// made by the device, and each level filled from the file, or made from the
// one above by the box filter where the file has fewer.
uint32_t fromFile(Shared &s, Cpu &c, uint32_t device, uint32_t data, uint32_t size, const Wanted &w) {
    if (!c.valid(w.out, 4) || !data || !size || !c.valid(data, size) || (w.info && !c.valid(w.info, 28)))
        return kInvalidCall;
    c.write32(w.out, 0);
    const std::vector<uint8_t> file(c.bytes() + data, c.bytes() + data + size);
    const std::optional<ImageInfo> info = imageInfo(file);
    if (!info)
        return kInvalidData;
    const uint32_t fileType = (*info)[5];
    // A volume can be made from a picture, as one slice; a cube only from a cube.
    if ((w.type == kCubeTexture) != (fileType == kCubeTexture) || (w.type == kTexture && fileType == kVolumeTexture))
        return kInvalidData;
    image::dds::Texture dds;
    if ((*info)[6] == kFileDds && image::dds::read(file, dds))
        return kInvalidData;
    if (w.info)
        for (uint32_t i = 0; i < info->size(); ++i)
            c.write32(w.info + 4 * i, (*info)[i]);
    const uint32_t fileFormat = (*info)[4];
    // A file's format a card of 2006 hasn't for textures is taken as the
    // nearest it has, as D3DX's documentation says it picks one.
    const uint32_t asFile = fileFormat == kR8G8B8 ? kX8R8G8B8 : fileFormat == kP8 ? kA8R8G8B8 : fileFormat;
    const uint32_t format = w.format == 0 || w.format == kFromFile ? asFile : w.format;
    const uint32_t width = sizeFrom(w.width, (*info)[0]);
    const uint32_t height = w.type == kCubeTexture ? width : sizeFrom(w.height, (*info)[1]);
    const uint32_t depth = w.type == kVolumeTexture ? sizeFrom(w.depth, (*info)[2]) : 1;
    const uint32_t chain = fullChain(width, height, depth);
    const uint32_t levels = w.levels == 0 || w.levels == kDefault ? chain
                            : w.levels == kFromFile               ? std::min((*info)[3], chain)
                                                                  : std::min(w.levels, chain);
    Scratch out(s.process, 4);
    if (!out)
        return kOutOfMemory;
    c.write32(out + 0, 0);
    uint32_t r =
        w.type == kCubeTexture
            ? s.call(c, device, kDeviceCreateCubeTexture, {width, levels, w.usage, format, w.pool, out + 0, 0})
        : w.type == kVolumeTexture
            ? s.call(c, device, kDeviceCreateVolumeTexture,
                     {width, height, depth, levels, w.usage, format, w.pool, out + 0, 0})
            : s.call(c, device, kDeviceCreateTexture, {width, height, levels, w.usage, format, w.pool, out + 0, 0});
    const uint32_t texture = c.read32(out + 0);
    if (r || !texture)
        return r ? r : kInvalidCall;
    const std::optional<TextureOf> t = textureOf(s, c, texture);
    if (!t) {
        s.call(c, texture, kRelease, {});
        return kInvalidCall;
    }
    const uint32_t fileLevels = (*info)[3];
    for (uint32_t face = 0; face < t->faces && !r; ++face) {
        // The file's face: a cube's by the faces it has, +X first.
        uint32_t fileFace = face;
        if ((*info)[6] == kFileDds && w.type == kCubeTexture) {
            if (!(dds.faceMask & (1u << face)))
                fileFace = kDefault;
            else
                fileFace = uint32_t(std::popcount(dds.faceMask & ((1u << face) - 1)));
        }
        std::vector<Texel> above;
        uint32_t aw = 0;
        uint32_t ah = 0;
        uint32_t ad = 0;
        for (uint32_t level = 0; level < t->levels && !r; ++level) {
            Locked l;
            if ((r = lockLevel(s, c, texture, *t, face, level, l, 0)))
                break;
            const bool fromFileLevel = fileFace != kDefault && level < fileLevels;
            const image::dds::Level *fl = fromFileLevel && (*info)[6] == kFileDds ? &dds.at(fileFace, level) : nullptr;
            const bool same = fl && l.format == fileFormat && fl->width == l.width && fl->height == l.height &&
                              fl->depth == l.depth && w.colorKey == 0;
            if (same) {
                // As it is in the file, row by row into the level's pitch.
                const std::optional<Shape> sh = shapeOf(l.format);
                const uint32_t row = rowBytes(*sh, l.width);
                const uint32_t rows = rowCount(*sh, l.height);
                for (uint32_t z = 0; z < l.depth; ++z)
                    for (uint32_t y = 0; y < rows; ++y) {
                        const uint32_t to = l.bits + z * l.slicePitch + y * l.pitch;
                        const size_t from = fl->offset + (size_t(z) * rows + y) * row;
                        if (c.valid(to, row) && from + row <= file.size())
                            std::memcpy(c.pixels() + to, file.data() + from, row);
                    }
                above.clear();
            } else {
                std::vector<Texel> texels;
                if (fromFileLevel || level == 0 || above.empty()) {
                    // The file's level, or its first: decoded, then sized to the level.
                    const uint32_t picked = fromFileLevel ? level : 0;
                    uint32_t fw = (*info)[0];
                    uint32_t fh = (*info)[1];
                    uint32_t fd = (*info)[2];
                    if (fl || (*info)[6] == kFileDds) {
                        std::vector<uint8_t> rgba;
                        const image::dds::Level &src = dds.at(fileFace == kDefault ? 0 : fileFace, picked);
                        if (image::dds::decode(file, dds, fileFace == kDefault ? 0 : fileFace, picked, rgba)) {
                            r = kInvalidData;
                        } else {
                            fw = src.width, fh = src.height, fd = src.depth;
                            texels.resize(rgba.size() / 4);
                            for (size_t i = 0; i < texels.size(); ++i)
                                texels[i] = {fromUnorm(rgba[i * 4], 255), fromUnorm(rgba[i * 4 + 1], 255),
                                             fromUnorm(rgba[i * 4 + 2], 255), fromUnorm(rgba[i * 4 + 3], 255)};
                        }
                    } else if (std::optional<std::vector<Texel>> tga = tgaTexels(file, *info)) {
                        texels = std::move(*tga);
                    } else {
                        r = kInvalidData;
                    }
                    if (fileFace == kDefault)
                        texels.assign(texels.size(), Texel{});
                    if (!r && w.colorKey)
                        for (Texel &k : texels) {
                            const uint32_t argb = toUnorm(k[3], 255) << 24 | toUnorm(k[0], 255) << 16 |
                                                  toUnorm(k[1], 255) << 8 | toUnorm(k[2], 255);
                            if (argb == w.colorKey)
                                k = {};
                        }
                    if (!r && (fw != l.width || fh != l.height || fd != l.depth))
                        texels = resize(texels, fw, fh, fd, l.width, l.height, l.depth);
                } else {
                    texels = halve(above, aw, ah, ad);
                }
                if (!r && !writeTexels(c, l, texels))
                    r = kInvalidData;
                above = std::move(texels);
                aw = l.width, ah = l.height, ad = l.depth;
            }
            if (same && level + 1 < t->levels && level + 1 >= fileLevels) {
                // The next is made from this one, so it's read back.
                if (std::optional<std::vector<Texel>> back = readTexels(c, l)) {
                    above = std::move(*back);
                    aw = l.width, ah = l.height, ad = l.depth;
                }
            }
            unlockLevel(s, c, texture, *t, face, level);
        }
    }
    if (r) {
        s.call(c, texture, kRelease, {});
        return r;
    }
    c.write32(w.out, texture);
    ++s.totals.textures;
    ++s.totals.texturesFromFiles;
    return kOk;
}

// D3DXFill*Texture: the program's function called for each texel of every
// level, with the texel's centre and size in texture coordinates. A cube's
// texel is a direction, its face's (s, t) from -1 to 1 as Direct3D's cube
// maps lay them out; that its size is (2 / edge, 2 / edge, 0) is a guess.
uint32_t fill(Shared &s, Cpu &c, uint32_t texture, uint32_t function, uint32_t data, uint32_t wantType) {
    const std::optional<TextureOf> t = textureOf(s, c, texture);
    if (!t || t->type != wantType || !function)
        return kInvalidCall;
    Scratch m(s.process, 48); // the colour out, the coordinate and the texel's size
    if (!m)
        return kOutOfMemory;
    for (uint32_t face = 0; face < t->faces; ++face)
        for (uint32_t level = 0; level < t->levels; ++level) {
            Locked l;
            if (const uint32_t r = lockLevel(s, c, texture, *t, face, level, l, 0))
                return r;
            std::vector<Texel> texels(size_t(l.width) * l.height * l.depth);
            for (uint32_t z = 0; z < l.depth; ++z)
                for (uint32_t y = 0; y < l.height; ++y)
                    for (uint32_t x = 0; x < l.width; ++x) {
                        float coord[3] = {(float(x) + 0.5f) / float(l.width), (float(y) + 0.5f) / float(l.height),
                                          (float(z) + 0.5f) / float(l.depth)};
                        float size[3] = {1 / float(l.width), 1 / float(l.height), 1 / float(l.depth)};
                        if (t->type == kCubeTexture) {
                            const float u = 2 * coord[0] - 1;
                            const float v = 2 * coord[1] - 1;
                            const float faces[6][3] = {{1, -v, -u}, {-1, -v, u}, {u, 1, v},
                                                       {u, -1, -v}, {u, -v, 1},  {-u, -v, -1}};
                            std::copy(faces[face], faces[face] + 3, coord);
                            size[0] = size[1] = 2 / float(l.width);
                            size[2] = 0;
                        }
                        for (uint32_t i = 0; i < 4; ++i)
                            c.write32(m + 4 * i, 0);
                        for (uint32_t i = 0; i < 3; ++i) {
                            c.write32(m + 16 + 4 * i, std::bit_cast<uint32_t>(coord[i]));
                            c.write32(m + 32 + 4 * i, std::bit_cast<uint32_t>(size[i]));
                        }
                        uint32_t ignored = 0;
                        if (c.call(function, {m + 0, m + 16, m + 32, data}, ignored)) {
                            unlockLevel(s, c, texture, *t, face, level);
                            return kFail;
                        }
                        Texel &out = texels[(size_t(z) * l.height + y) * l.width + x];
                        for (uint32_t i = 0; i < 4; ++i)
                            out[i] = std::bit_cast<float>(c.read32(m + 4 * i));
                    }
            const bool written = writeTexels(c, l, texels);
            unlockLevel(s, c, texture, *t, face, level);
            if (!written)
                return kInvalidCall;
        }
    ++s.totals.fills;
    return kOk;
}

// D3DXFilterTexture: each level below `from` made from the one above by
// the box filter, whatever filter is asked.
uint32_t filter(Shared &s, Cpu &c, uint32_t texture, uint32_t from) {
    const std::optional<TextureOf> t = textureOf(s, c, texture);
    if (!t)
        return kInvalidCall;
    if (from == kDefault)
        from = 0;
    if (from >= t->levels)
        return kInvalidCall;
    for (uint32_t face = 0; face < t->faces; ++face) {
        Locked l;
        if (const uint32_t r = lockLevel(s, c, texture, *t, face, from, l, 0))
            return r;
        std::optional<std::vector<Texel>> above = readTexels(c, l);
        unlockLevel(s, c, texture, *t, face, from);
        if (!above)
            return kInvalidCall;
        for (uint32_t level = from + 1; level < t->levels; ++level) {
            std::vector<Texel> texels = halve(*above, l.width, l.height, l.depth);
            if (const uint32_t r = lockLevel(s, c, texture, *t, face, level, l, 0))
                return r;
            const bool written = writeTexels(c, l, texels);
            unlockLevel(s, c, texture, *t, face, level);
            if (!written)
                return kInvalidCall;
            above = std::move(texels);
        }
    }
    return kOk;
}

// D3DXSaveTextureToFileA as a DDS file, each face's levels as they are.
uint32_t save(Shared &s, Cpu &c, const std::string &path, uint32_t fileFormat, uint32_t texture) {
    const std::optional<TextureOf> t = textureOf(s, c, texture);
    if (!t || path.empty())
        return kInvalidCall;
    if (fileFormat != kFileDds) {
        log::warning("D3DX9: D3DXSaveTextureToFileA in format %u isn't stood in for, only DDS", fileFormat);
        return kInvalidCall;
    }
    image::dds::Texture header;
    std::vector<uint8_t> pixels;
    header.kind = t->type == kCubeTexture     ? image::dds::Kind::kCube
                  : t->type == kVolumeTexture ? image::dds::Kind::kVolume
                                              : image::dds::Kind::k2d;
    header.levels = t->levels;
    header.faceMask = t->type == kCubeTexture ? 0x3f : 0;
    for (uint32_t face = 0; face < t->faces; ++face)
        for (uint32_t level = 0; level < t->levels; ++level) {
            Locked l;
            if (const uint32_t r = lockLevel(s, c, texture, *t, face, level, l, 0x10)) // D3DLOCK_READONLY
                return r;
            const std::optional<Shape> sh = shapeOf(l.format);
            const std::optional<image::dds::PixelFormat> pf = pixelFormatOf(l.format);
            if (!sh || !pf) {
                unlockLevel(s, c, texture, *t, face, level);
                return kInvalidCall;
            }
            if (face == 0 && level == 0) {
                header.width = l.width, header.height = l.height, header.depth = l.depth;
                header.format = *pf;
            }
            const uint32_t row = rowBytes(*sh, l.width);
            for (uint32_t z = 0; z < l.depth; ++z)
                for (uint32_t y = 0; y < rowCount(*sh, l.height); ++y) {
                    const uint32_t from = l.bits + z * l.slicePitch + y * l.pitch;
                    if (c.valid(from, row))
                        pixels.insert(pixels.end(), c.bytes() + from, c.bytes() + from + row);
                    else
                        pixels.resize(pixels.size() + row, 0);
                }
            unlockLevel(s, c, texture, *t, face, level);
        }
    const std::vector<uint8_t> file = image::dds::write(header, pixels);
    const uint32_t handle = s.process.openFile(s.process.fullPath(path), "wb");
    Win32Process::OpenFile *open = handle ? s.process.file(handle) : nullptr;
    const bool written = open && std::fwrite(file.data(), 1, file.size(), open->file) == file.size();
    if (handle)
        s.process.closeFile(handle);
    if (!written)
        return kFail;
    ++s.totals.texturesSaved;
    return kOk;
}

// D3DXCreateCubeTexture and D3DXCreateVolumeTexture: the device's, with a
// count of levels of 0 or D3DX_DEFAULT the full chain.
uint32_t create(Shared &s, Cpu &c, uint32_t device, int entry, std::vector<uint32_t> args, size_t levelsAt) {
    const uint32_t out = args[args.size() - 1];
    if (!c.valid(out, 4))
        return kInvalidCall;
    if (args[levelsAt] == kDefault)
        args[levelsAt] = 0;
    args.push_back(0); // the shared handle, which Direct3D 9 on Windows XP takes as null
    const uint32_t r = s.call(c, device, entry, args);
    if (r == kOk)
        ++s.totals.textures;
    return r;
}

} // namespace

void provideTextures(Shared &s, const std::string &dll) {
    Win32Process &process = s.process;
    Shared *shared = &s;
    // (pSrcData, SrcDataSize, pSrcInfo): DDS and TGA files.
    process.provideStdcall(dll, "D3DXGetImageInfoFromFileInMemory", 3, [](Cpu &c) -> uint32_t {
        const uint32_t data = c.arg(0);
        const uint32_t size = c.arg(1);
        const uint32_t info = c.arg(2);
        if (!data || !size || !c.valid(data, size) || (info && !c.valid(info, 28)))
            return kInvalidCall;
        const std::vector<uint8_t> file(c.bytes() + data, c.bytes() + data + size);
        const std::optional<ImageInfo> found = imageInfo(file);
        if (!found)
            return kInvalidData;
        if (info)
            for (uint32_t i = 0; i < found->size(); ++i)
                c.write32(info + 4 * i, (*found)[i]);
        return kOk;
    });
    // (pDevice, pSrcData, SrcDataSize, ppTexture), D3DX's defaults for the rest.
    process.provideStdcall(dll, "D3DXCreateTextureFromFileInMemory", 4, [shared](Cpu &c) {
        Wanted w{kTexture};
        w.out = c.arg(3);
        return fromFile(*shared, c, c.arg(0), c.arg(1), c.arg(2), w);
    });
    process.provideStdcall(dll, "D3DXCreateCubeTextureFromFileInMemory", 4, [shared](Cpu &c) {
        Wanted w{kCubeTexture};
        w.out = c.arg(3);
        return fromFile(*shared, c, c.arg(0), c.arg(1), c.arg(2), w);
    });
    process.provideStdcall(dll, "D3DXCreateVolumeTextureFromFileInMemory", 4, [shared](Cpu &c) {
        Wanted w{kVolumeTexture};
        w.out = c.arg(3);
        return fromFile(*shared, c, c.arg(0), c.arg(1), c.arg(2), w);
    });
    // (pDevice, pSrcData, SrcDataSize, Width, Height, MipLevels, Usage,
    // Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette,
    // ppTexture). The filters aren't D3DX's own (fromFile).
    process.provideStdcall(dll, "D3DXCreateTextureFromFileInMemoryEx", 15, [shared](Cpu &c) {
        Wanted w{kTexture};
        w.width = c.arg(3), w.height = c.arg(4), w.levels = c.arg(5), w.usage = c.arg(6);
        w.format = c.arg(7), w.pool = c.arg(8), w.colorKey = c.arg(11), w.info = c.arg(12);
        w.out = c.arg(14);
        return fromFile(*shared, c, c.arg(0), c.arg(1), c.arg(2), w);
    });
    // (pDevice, Size, MipLevels, Usage, Format, Pool, ppCubeTexture)
    process.provideStdcall(dll, "D3DXCreateCubeTexture", 7, [shared](Cpu &c) {
        return create(*shared, c, c.arg(0), kDeviceCreateCubeTexture,
                      {c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), c.arg(6)}, 1);
    });
    // (pDevice, Width, Height, Depth, MipLevels, Usage, Format, Pool, ppVolumeTexture)
    process.provideStdcall(dll, "D3DXCreateVolumeTexture", 9, [shared](Cpu &c) {
        return create(*shared, c, c.arg(0), kDeviceCreateVolumeTexture,
                      {c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), c.arg(6), c.arg(7), c.arg(8)}, 3);
    });
    // (pTexture, pFunction, pData)
    process.provideStdcall(dll, "D3DXFillTexture", 3,
                           [shared](Cpu &c) { return fill(*shared, c, c.arg(0), c.arg(1), c.arg(2), kTexture); });
    process.provideStdcall(dll, "D3DXFillCubeTexture", 3,
                           [shared](Cpu &c) { return fill(*shared, c, c.arg(0), c.arg(1), c.arg(2), kCubeTexture); });
    process.provideStdcall(dll, "D3DXFillVolumeTexture", 3,
                           [shared](Cpu &c) { return fill(*shared, c, c.arg(0), c.arg(1), c.arg(2), kVolumeTexture); });
    // (pBaseTexture, pPalette, SrcLevel, Filter)
    process.provideStdcall(dll, "D3DXFilterTexture", 4,
                           [shared](Cpu &c) { return filter(*shared, c, c.arg(0), c.arg(2)); });
    // (pDestFile, DestFormat, pSrcTexture, pSrcPalette)
    process.provideStdcall(dll, "D3DXSaveTextureToFileA", 4,
                           [shared](Cpu &c) { return save(*shared, c, c.string(c.arg(0)), c.arg(1), c.arg(2)); });
}

} // namespace reluva::x86::d3dx9
