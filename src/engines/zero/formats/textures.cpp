// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/textures.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

namespace reluva::zero {

namespace {

constexpr uint32_t kDxt1 = tag("DXT1");
constexpr uint32_t kDxt3 = tag("DXT3");
constexpr int kLargest = 4096;

struct Format {
    uint32_t number;
    const char *name;
    int bytes; // a pixel, or a block of 4 x 4
    int rank;  // the higher, the more of the picture's colour it keeps
};
constexpr Format kFormats[] = {
    {21, "A8R8G8B8", 4, 9}, {23, "R5G6B5", 2, 6}, {25, "A1R5G5B5", 2, 5}, {26, "A4R4G4B4", 2, 7}, {50, "L8", 1, 3},
    {51, "A8L8", 2, 4},     {60, "V8U8", 2, 8},   {kDxt1, "DXT1", 8, 1},  {kDxt3, "DXT3", 16, 2},
};

const Format *findFormat(uint32_t number) {
    const auto *it =
        std::find_if(std::begin(kFormats), std::end(kFormats), [&](const Format &f) { return f.number == number; });
    return it == std::end(kFormats) ? nullptr : it;
}

using Rgba = std::array<uint8_t, 4>;

// `bits` of a value, from bit `shift`, stretched to 0..255.
uint8_t part(uint32_t value, int shift, int bits) {
    const uint32_t most = (1U << bits) - 1;
    return uint8_t(((value >> shift & most) * 255 + most / 2) / most);
}

Rgba pixel(uint32_t format, const uint8_t *p) {
    switch (format) {
    case 21:
        return {p[2], p[1], p[0], p[3]};
    case 23: {
        const uint32_t v = readLE16(p);
        return {part(v, 11, 5), part(v, 5, 6), part(v, 0, 5), 255};
    }
    case 25: {
        const uint32_t v = readLE16(p);
        return {part(v, 10, 5), part(v, 5, 5), part(v, 0, 5), part(v, 15, 1)};
    }
    case 26: {
        const uint32_t v = readLE16(p);
        return {part(v, 8, 4), part(v, 4, 4), part(v, 0, 4), part(v, 12, 4)};
    }
    case 50:
        return {p[0], p[0], p[0], 255};
    case 51:
        return {p[0], p[0], p[0], p[1]};
    default: { // V8U8: x and y, signed; z is what makes the normal unit length
        const float x = float(int8_t(p[0])) / 127;
        const float y = float(int8_t(p[1])) / 127;
        const float z = std::sqrt(std::max(0.0f, 1 - x * x - y * y));
        const auto colour = [](float v) { return uint8_t(std::clamp(v * 127.5f + 127.5f, 0.0f, 255.0f)); };
        return {colour(x), colour(y), colour(z), 255};
    }
    }
}

// The 4 x 4 pixels of a DXT1 block, or of a DXT3 one's colours, which has
// its 16 alphas, 4 bits each, before them.
std::array<Rgba, 16> block(uint32_t format, const uint8_t *p) {
    const bool alphas = format == kDxt3;
    const uint8_t *colours = alphas ? p + 8 : p;
    const uint16_t first = readLE16(colours);
    const uint16_t second = readLE16(colours + 2);
    std::array<Rgba, 4> palette{pixel(23, colours), pixel(23, colours + 2)};
    // DXT1 with the first colour no greater: halfway, and transparent.
    const bool cutOut = !alphas && first <= second;
    for (size_t c = 0; c < 3; ++c) {
        const int a = palette[0][c];
        const int b = palette[1][c];
        palette[2][c] = uint8_t(cutOut ? (a + b) / 2 : (2 * a + b) / 3);
        palette[3][c] = uint8_t(cutOut ? 0 : (a + 2 * b) / 3);
    }
    palette[2][3] = 255;
    palette[3][3] = cutOut ? 0 : 255;
    const uint32_t picks = readLE32(colours + 4);
    std::array<Rgba, 16> out{};
    for (size_t i = 0; i < 16; ++i) {
        out[i] = palette[picks >> (2 * i) & 3];
        if (alphas)
            out[i][3] = uint8_t((p[i / 2] >> (4 * (i & 1)) & 15) * 17);
    }
    return out;
}

bool isBlocks(uint32_t format) {
    return format == kDxt1 || format == kDxt3;
}

} // namespace

std::string formatName(uint32_t format) {
    const Format *f = findFormat(format);
    return f ? f->name : "format " + std::to_string(format);
}

Error readTexture(const UcfbChunk &chunk, Texture &out) {
    out = {};
    UcfbReader parts(chunk);
    UcfbChunk part;
    while (parts.next(part)) {
        if (part.tag == tag("NAME"))
            out.name = part.text();
        if (part.tag != tag("FMT_"))
            continue;
        UcfbChunk info;
        if (!findChunk(part, tag("INFO"), info) || info.size < 16)
            return Error::fail(out.name + ": a format says nothing of itself");
        TextureImage image;
        image.format = info.u32(0);
        image.width = readLE16(info.data + 4);
        image.height = readLE16(info.data + 6);
        image.depth = readLE16(info.data + 8);
        const size_t levels = readLE16(info.data + 10);
        image.kind = TextureKind(info.data[12]);
        if (!image.width || !image.height || !image.depth || image.width > kLargest || image.height > kLargest ||
            image.depth > kLargest)
            return Error::fail(out.name + ": a size it can't have");
        UcfbReader faces(part);
        UcfbChunk face;
        while (faces.find(tag("FACE"), face)) {
            std::vector<UcfbChunk> mips;
            UcfbReader reader(face);
            UcfbChunk level;
            UcfbChunk body;
            while (reader.find(tag("LVL_"), level))
                if (findChunk(level, tag("BODY"), body))
                    mips.push_back(body);
            if (reader.err() || mips.size() != levels)
                return Error::fail(out.name + ": it hasn't the mip levels it says");
            image.faces.push_back(std::move(mips));
        }
        if (faces.err() || image.faces.size() != (image.kind == TextureKind::kCube ? 6U : 1U))
            return Error::fail(out.name + ": it hasn't the faces it says");
        out.images.push_back(std::move(image));
    }
    if (parts.err() || out.images.empty())
        return Error::fail(out.name + ": no picture in it");
    return Error::success();
}

const TextureImage *bestImage(const Texture &texture) {
    const TextureImage *best = nullptr;
    int rank = 0;
    for (const TextureImage &image : texture.images)
        if (const Format *f = findFormat(image.format); f && f->rank > rank) {
            best = &image;
            rank = f->rank;
        }
    return best;
}

Error decodeTexture(const TextureImage &image, size_t face, size_t level, int slice, Surface &out) {
    const Format *format = findFormat(image.format);
    if (!format)
        return Error::fail(formatName(image.format) + " isn't a format Reluva reads");
    if (face >= image.faces.size() || level >= image.faces[face].size())
        return Error::fail("no such mip level");
    const int w = std::max(1, image.width >> level);
    const int h = std::max(1, image.height >> level);
    if (slice < 0 || slice >= std::max(1, image.depth >> level))
        return Error::fail("no such slice");
    const UcfbChunk &body = image.faces[face][level];
    const bool blocks = isBlocks(image.format);
    const int across = blocks ? (w + 3) / 4 : w;
    const int down = blocks ? (h + 3) / 4 : h;
    const size_t sliceSize = size_t(across) * size_t(down) * size_t(format->bytes);
    const size_t start = sliceSize * size_t(slice);
    // Two DXT3 textures' last mip level but two has half its blocks: what's
    // missing stays clear.
    if (body.size < start + sliceSize && level == 0)
        return Error::fail("its pixels are cut short");
    out.create(w, h, PixelFormat::kRGBA32);
    for (int y = 0; y < down; ++y)
        for (int x = 0; x < across; ++x) {
            const size_t at = start + (size_t(y) * size_t(across) + size_t(x)) * size_t(format->bytes);
            if (at + size_t(format->bytes) > body.size)
                return Error::success();
            if (!blocks) {
                const Rgba p = pixel(image.format, body.data + at);
                std::copy(p.begin(), p.end(), out.row(y) + size_t(x) * 4);
                continue;
            }
            const std::array<Rgba, 16> pixels = block(image.format, body.data + at);
            for (int i = 0; i < 16; ++i)
                if (x * 4 + i % 4 < w && y * 4 + i / 4 < h)
                    std::copy(pixels[size_t(i)].begin(), pixels[size_t(i)].end(),
                              out.row(y * 4 + i / 4) + size_t(x * 4 + i % 4) * 4);
        }
    return Error::success();
}

} // namespace reluva::zero
