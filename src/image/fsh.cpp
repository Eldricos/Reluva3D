// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The layout is in docs/common/image/fsh.md.

#include "image/fsh.h"

#include "common/refpack.h"

#include <algorithm>
#include <cstring>

namespace reluva::image {

namespace {

uint16_t le16(const uint8_t *p) {
    return static_cast<uint16_t>(p[0] | p[1] << 8);
}
uint32_t le32(const uint8_t *p) {
    return p[0] | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
           static_cast<uint32_t>(p[3]) << 24;
}

// Bytes per pixel of picture and palette types; 0 for others.
int bytesPerPixel(uint8_t type) {
    switch (type) {
    case kShape8Bit:
        return 1;
    case kShape16Bit565:
    case kShape16Bit1555:
    case kPalette16Bit1555:
    case kPalette16Bit565:
        return 2;
    case kShape24Bit:
    case kPalette24Bit:
        return 3;
    case kShape32Bit:
    case kPalette32Bit:
        return 4;
    default:
        return 0;
    }
}

// The length of text in a fixed-size field, up to its first 0.
size_t fieldLength(const uint8_t *p, size_t size) {
    return static_cast<size_t>(std::find(p, p + size, 0) - p);
}

uint8_t expand5(unsigned v) {
    return static_cast<uint8_t>(v << 3 | v >> 2);
}
uint8_t expand6(unsigned v) {
    return static_cast<uint8_t>(v << 2 | v >> 4);
}

// One pixel of a picture or palette type as RGBA.
void toRgba(uint8_t type, const uint8_t *p, uint8_t *out) {
    switch (type) {
    case kShape16Bit565:
    case kPalette16Bit565: {
        const unsigned v = le16(p);
        out[0] = expand5(v >> 11);
        out[1] = expand6((v >> 5) & 0x3f);
        out[2] = expand5(v & 0x1f);
        out[3] = 255;
        break;
    }
    case kShape16Bit1555:
    case kPalette16Bit1555: {
        const unsigned v = le16(p);
        out[0] = expand5((v >> 10) & 0x1f);
        out[1] = expand5((v >> 5) & 0x1f);
        out[2] = expand5(v & 0x1f);
        out[3] = v & 0x8000 ? 255 : 0;
        break;
    }
    case kShape24Bit:
        out[0] = p[2];
        out[1] = p[1];
        out[2] = p[0];
        out[3] = 255;
        break;
    case kPalette24Bit: // R, G, B, unlike the others (nfs2sen.exe 0x49e794), as SimCoaster's too
        out[0] = p[0];
        out[1] = p[1];
        out[2] = p[2];
        out[3] = 255;
        break;
    case kShape32Bit:
    case kPalette32Bit:
        out[0] = p[2];
        out[1] = p[1];
        out[2] = p[0];
        out[3] = p[3];
        break;
    default:
        std::memset(out, 0, 4);
    }
}

} // namespace

bool isPaletteType(uint8_t type) {
    return type == kPalette16Bit1555 || type == kPalette16Bit565 || type == kPalette24Bit || type == kPalette32Bit;
}

const char *shapeTypeName(uint8_t type) {
    switch (type) {
    case kShape4Bit:
        return "4-bit";
    case kShape8Bit:
        return "8-bit";
    case kShape16Bit565:
        return "16-bit 5:6:5";
    case kShape16Bit1555:
        return "16-bit 1:5:5:5";
    case kShape24Bit:
        return "24-bit";
    case kShape32Bit:
        return "32-bit";
    case kPalette16Bit1555:
        return "palette, 16-bit 1:5:5:5";
    case kPalette16Bit565:
        return "palette, 16-bit 5:6:5";
    case kPalette24Bit:
        return "palette, 24-bit";
    case kPalette32Bit:
        return "palette, 32-bit";
    default:
        return "unknown";
    }
}

Error parseShapeBank(std::vector<uint8_t> data, ShapeBank &out) {
    out = {};
    if (Error err = unpackIfRefPack(data))
        return err;
    auto bad = [](const std::string &why) { return Error::fail("Not a valid .fsh file: " + why); };
    if (data.size() < 16 || std::memcmp(data.data(), "SHPI", 4) != 0)
        return bad("no SHPI header");
    const uint32_t count = le32(&data[8]);
    out.id.assign(reinterpret_cast<const char *>(&data[12]), 4);
    if (16 + static_cast<uint64_t>(count) * 8 > data.size())
        return bad("its directory runs past the end");

    std::vector<uint32_t> offsets(count);
    for (uint32_t i = 0; i < count; ++i)
        offsets[i] = le32(&data[20 + i * 8]);
    // A shape's last block runs to the next shape (or the end of the file).
    std::vector<uint32_t> sorted = offsets;
    sorted.push_back(static_cast<uint32_t>(data.size()));
    std::sort(sorted.begin(), sorted.end());

    for (uint32_t i = 0; i < count; ++i) {
        Shape shape;
        shape.name.assign(reinterpret_cast<const char *>(&data[16 + i * 8]), fieldLength(&data[16 + i * 8], 4));
        const uint32_t limit = *std::upper_bound(sorted.begin(), sorted.end(), offsets[i]);

        size_t pos = offsets[i];
        bool first = true;
        while (true) {
            // Pictures and palettes have a 16-byte header, other blocks 8.
            if (pos + 8 > limit || (first && pos + 16 > limit))
                return bad("shape " + shape.name + " runs past its space");
            const uint8_t type = data[pos];
            const uint32_t next = data[pos + 1] | data[pos + 2] << 8 | data[pos + 3] << 16;
            const size_t end = next ? pos + next : limit;
            if (end > limit || end < pos + 8)
                return bad("shape " + shape.name + " has a bad block size");
            const int w = le16(&data[pos + 4]);
            const int h = le16(&data[pos + 6]);

            if (first && isPaletteType(type)) {
                // A palette alone: the bank's, for its pictures without one.
                const int bpp = bytesPerPixel(type);
                if (pos + 16 + static_cast<size_t>(w) * bpp > end)
                    return bad("palette " + shape.name + " runs past its block");
                shape.type = type;
                shape.width = w;
                shape.height = 1;
                shape.palette.resize(static_cast<size_t>(w) * 4);
                for (int c = 0; c < w; ++c)
                    toRgba(type, &data[pos + 16 + c * bpp], &shape.palette[c * 4]);
                first = false;
            } else if (first) {
                const uint8_t picture = type & uint8_t(~kShapeCompressed);
                const int bpp = bytesPerPixel(picture);
                if ((bpp == 0 && picture != kShape4Bit) || isPaletteType(picture))
                    return bad("shape " + shape.name + " has unknown type " + std::to_string(type));
                // 4-bit rows start on a byte (NFS II SE's are 6 wide, 3 bytes a row).
                const size_t bytes =
                    picture == kShape4Bit ? static_cast<size_t>((w + 1) / 2) * h : static_cast<size_t>(w) * h * bpp;
                shape.compressed = type & kShapeCompressed;
                if (shape.compressed) {
                    // The pixels as a RefPack stream to the block's end;
                    // some unpack to more, zeros, which are left.
                    const std::vector<uint8_t> packed(data.begin() + long(pos) + 16, data.begin() + long(end));
                    if (Error err = decompressRefPack(packed, shape.pixels))
                        return bad("shape " + shape.name + "'s pixels: " + err.message);
                    if (shape.pixels.size() < bytes)
                        return bad("shape " + shape.name + "'s pixels unpack to too few");
                    shape.pixels.resize(bytes);
                } else {
                    if (pos + 16 + bytes > end)
                        return bad("shape " + shape.name + "'s pixels run past its block");
                    shape.pixels.assign(data.begin() + pos + 16, data.begin() + pos + 16 + bytes);
                }
                shape.type = picture;
                shape.width = w;
                shape.height = h;
                shape.centerX = static_cast<int16_t>(le16(&data[pos + 8]));
                shape.centerY = static_cast<int16_t>(le16(&data[pos + 10]));
                shape.x = static_cast<int16_t>(le16(&data[pos + 12]));
                shape.y = static_cast<int16_t>(le16(&data[pos + 14]));
                first = false;
            } else if (isPaletteType(type)) {
                // Width is the number of colours.
                const int bpp = bytesPerPixel(type);
                if (pos + 16 > end || pos + 16 + static_cast<size_t>(w) * bpp > end)
                    return bad("shape " + shape.name + "'s palette runs past its block");
                shape.palette.resize(static_cast<size_t>(w) * 4);
                for (int c = 0; c < w; ++c)
                    toRgba(type, &data[pos + 16 + c * bpp], &shape.palette[c * 4]);
            } else if (type == kShapeText) {
                // The text's length, then the text.
                const uint32_t length = le32(&data[pos + 4]);
                if (pos + 8 + length > end)
                    return bad("shape " + shape.name + "'s text runs past its block");
                std::string s(reinterpret_cast<const char *>(&data[pos + 8]), fieldLength(&data[pos + 8], length));
                while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' '))
                    s.pop_back();
                shape.texts.push_back(std::move(s));
            } else if (type == kShapeName) {
                shape.longName.assign(reinterpret_cast<const char *>(&data[pos + 4]),
                                      fieldLength(&data[pos + 4], end - pos - 4));
            } else {
                shape.unknown.push_back({type, std::vector<uint8_t>(data.begin() + pos + 4, data.begin() + end)});
            }
            if (!next)
                break;
            pos += next;
        }
        out.shapes.push_back(std::move(shape));
    }

    const auto entry =
        std::find_if(out.shapes.begin(), out.shapes.end(), [](const Shape &s) { return isPaletteType(s.type); });
    if (entry != out.shapes.end()) {
        const std::vector<uint8_t> palette = entry->palette;
        for (Shape &s : out.shapes)
            if ((s.type == kShape8Bit || s.type == kShape4Bit) && s.palette.empty()) {
                s.palette = palette;
                s.bankPalette = true;
            }
    }
    return Error::success();
}

Error decodeShape(const Shape &shape, image::Image &out) {
    out.w = shape.width;
    out.h = shape.height;
    out.rgba.assign(static_cast<size_t>(out.w) * out.h * 4, 0);
    const size_t count = static_cast<size_t>(out.w) * out.h;
    if (isPaletteType(shape.type)) {
        out.h = 1;
        out.rgba = shape.palette;
        return Error::success();
    }
    if (shape.type == kShape8Bit || shape.type == kShape4Bit) {
        if (shape.palette.empty())
            return Error::fail("shape " + shape.name + " has no palette");
        const size_t colours = shape.palette.size() / 4;
        const size_t rowBytes = static_cast<size_t>(out.w + 1) / 2;
        for (size_t i = 0; i < count; ++i) {
            // 4-bit: the low half of each byte first, as NFS II SE's dots look right only so.
            const size_t x = i % static_cast<size_t>(out.w);
            const size_t y = i / static_cast<size_t>(out.w);
            const uint8_t index = shape.type == kShape8Bit ? shape.pixels[i]
                                  : x % 2 == 0             ? shape.pixels[y * rowBytes + x / 2] & 0x0f
                                                           : shape.pixels[y * rowBytes + x / 2] >> 4;
            if (index < colours)
                std::memcpy(&out.rgba[i * 4], &shape.palette[index * 4], 4);
        }
        return Error::success();
    }
    const int bpp = bytesPerPixel(shape.type);
    if (bpp == 0)
        return Error::fail("shape " + shape.name + " has unknown type " + std::to_string(shape.type));
    for (size_t i = 0; i < count; ++i)
        toRgba(shape.type, &shape.pixels[i * bpp], &out.rgba[i * 4]);
    return Error::success();
}

} // namespace reluva::image
