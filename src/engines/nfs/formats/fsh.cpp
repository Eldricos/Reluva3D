// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/formats/fsh.h"

#include "common/maths.h"
#include "engines/nfs/formats/refpack.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace reluva::nfs {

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
    case kPalette24Bit: // R, G, B, unlike the others (nfs2sen.exe 0x49e794)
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
                const int bpp = bytesPerPixel(type);
                if (bpp == 0 && type != kShape4Bit)
                    return bad("shape " + shape.name + " has unknown type " + std::to_string(type));
                // 4-bit rows start on a byte (NFS II SE's are 6 wide, 3 bytes a row).
                const size_t bytes =
                    type == kShape4Bit ? static_cast<size_t>((w + 1) / 2) * h : static_cast<size_t>(w) * h * bpp;
                if (pos + 16 + bytes > end)
                    return bad("shape " + shape.name + "'s pixels run past its block");
                shape.type = type;
                shape.width = w;
                shape.height = h;
                shape.centerX = static_cast<int16_t>(le16(&data[pos + 8]));
                shape.centerY = static_cast<int16_t>(le16(&data[pos + 10]));
                shape.x = static_cast<int16_t>(le16(&data[pos + 12]));
                shape.y = static_cast<int16_t>(le16(&data[pos + 14]));
                shape.pixels.assign(data.begin() + pos + 16, data.begin() + pos + 16 + bytes);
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

Error replaceShapes(const std::vector<uint8_t> &bank, const std::vector<Shape> &shapes, std::vector<uint8_t> &out) {
    if (bank.size() < 16 || std::memcmp(bank.data(), "SHPI", 4) != 0)
        return Error::fail("Not an uncompressed .fsh file");
    ShapeBank read;
    if (Error e = parseShapeBank(bank, read))
        return e;
    const uint32_t count = le32(&bank[8]);
    const size_t directoryEnd = 16 + static_cast<size_t>(count) * 8;
    // Each entry's bytes run from its offset to the next entry's, or the
    // end; entries of one offset share them.
    std::vector<uint32_t> sorted;
    for (uint32_t i = 0; i < count; ++i)
        sorted.push_back(le32(&bank[20 + i * 8]));
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    if (!sorted.empty() && sorted.front() < directoryEnd)
        return Error::fail("Not a valid .fsh file: a shape starts in its directory");
    std::vector<std::vector<uint8_t>> blocks;
    for (size_t i = 0; i < sorted.size(); ++i) {
        const size_t end = i + 1 < sorted.size() ? sorted[i + 1] : bank.size();
        blocks.emplace_back(bank.begin() + sorted[i], bank.begin() + end);
    }
    struct Entry {
        std::string name; // the directory's 4 bytes
        size_t block = 0;
    };
    std::vector<Entry> entries;
    for (uint32_t i = 0; i < count; ++i) {
        const auto at = std::lower_bound(sorted.begin(), sorted.end(), le32(&bank[20 + i * 8]));
        entries.push_back({std::string(reinterpret_cast<const char *>(&bank[16 + i * 8]), 4),
                           static_cast<size_t>(at - sorted.begin())});
    }
    for (const Shape &shape : shapes) {
        std::string name = shape.name;
        name.resize(4, '\0');
        if (shape.width == 0 && shape.pixels.empty()) {
            std::erase_if(entries, [&name](const Entry &entry) { return entry.name == name; });
            continue;
        }
        if (shape.type != kShape8Bit || shape.width <= 0 || shape.height <= 0 || shape.width > 0xffff ||
            shape.height > 0xffff || shape.pixels.size() != static_cast<size_t>(shape.width) * shape.height)
            return Error::fail("Can't write shape " + shape.name + ": not an 8-bit picture of its size");
        if (shape.name.empty() || shape.name.size() > 4)
            return Error::fail("Can't write shape " + shape.name + ": its name isn't 1 to 4 characters");
        std::vector<uint8_t> block(16 + shape.pixels.size());
        const auto put16 = [&block](size_t at, int v) {
            block[at] = static_cast<uint8_t>(v);
            block[at + 1] = static_cast<uint8_t>(static_cast<unsigned>(v) >> 8);
        };
        block[0] = kShape8Bit;
        put16(4, shape.width);
        put16(6, shape.height);
        put16(8, shape.centerX);
        put16(10, shape.centerY);
        put16(12, shape.x);
        put16(14, shape.y);
        std::copy(shape.pixels.begin(), shape.pixels.end(), block.begin() + 16);
        block.resize((block.size() + 3) / 4 * 4);
        blocks.push_back(std::move(block));
        bool placed = false;
        for (Entry &entry : entries)
            if (entry.name == name) {
                entry.block = blocks.size() - 1;
                placed = true;
            }
        if (!placed)
            entries.push_back({name, blocks.size() - 1});
    }
    // The blocks in the order they were, those no entry names left out.
    std::vector<bool> used(blocks.size());
    for (const Entry &entry : entries)
        used[entry.block] = true;
    const size_t gap = sorted.empty() ? 0 : sorted.front() - directoryEnd;
    std::vector<uint32_t> offsets(blocks.size());
    size_t at = 16 + entries.size() * 8 + gap;
    for (size_t i = 0; i < blocks.size(); ++i)
        if (used[i]) {
            offsets[i] = static_cast<uint32_t>(at);
            at += blocks[i].size();
        }
    out.assign(bank.begin(), bank.begin() + 16);
    out.resize(at);
    const auto put32 = [&out](size_t pos, size_t v) {
        for (int b = 0; b < 4; ++b)
            out[pos + b] = static_cast<uint8_t>(v >> (8 * b));
    };
    put32(4, at);
    put32(8, entries.size());
    for (size_t i = 0; i < entries.size(); ++i) {
        std::copy(entries[i].name.begin(), entries[i].name.end(), out.begin() + 16 + i * 8);
        put32(20 + i * 8, offsets[entries[i].block]);
    }
    std::copy(bank.begin() + directoryEnd, bank.begin() + directoryEnd + gap, out.begin() + 16 + entries.size() * 8);
    for (size_t i = 0; i < blocks.size(); ++i)
        if (used[i])
            std::copy(blocks[i].begin(), blocks[i].end(), out.begin() + offsets[i]);
    return Error::success();
}

Error decodeForGlide(const Shape &shape, image::Image &out, bool fourFour) {
    if (Error err = decodeShape(shape, out))
        return err;
    if (shape.type != kShape32Bit)
        return {};
    bool partial = false; // 0x4d1950: an alpha other than 0 and 255
    for (size_t i = 3; i < out.rgba.size() && !partial; i += 4)
        partial = out.rgba[i] != 0 && out.rgba[i] != 255;
    if (fourFour || partial)
        for (uint8_t &c : out.rgba)
            c = static_cast<uint8_t>((c >> 4) * 17);
    return {};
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

bool readCockpit(const Shape &shape, Cockpit &out) {
    for (const Shape::Block &b : shape.unknown) {
        // A u32 count, then (x, y) pairs; the game takes 12 pairs whatever
        // the count says (0x488c41).
        if (b.type != kGauges || b.data.size() < 4 + 24 * 4)
            continue;
        float v[24];
        for (int i = 0; i < 24; ++i) {
            int32_t n;
            std::memcpy(&n, b.data.data() + 4 + 4 * i, 4);
            v[i] = static_cast<float>(n);
        }
        out.colorX = static_cast<int>(v[0]);
        out.colorY = static_cast<int>(v[1]);
        out.width = v[2];
        auto gauge = [&](const float *g, Gauge &to) {
            to = {g[0], g[1], g[2], g[3] != 0, g[4], g[5], g[6], g[7], g[8], g[9]};
        };
        gauge(v + 4, out.speedometer);
        gauge(v + 14, out.tachometer);
        return true;
    }
    return false;
}

Needle needle(const Gauge &g, float width, float reading) {
    // The two ends' directions in turns, each in [0, 1).
    auto turns = [](float dx, float dy) {
        const float a = maths::atan2(dy, dx) / 6.28318531f;
        return a < 0 ? a + 1 : a;
    };
    float a0 = turns(g.p0x - g.centerX, g.p0y - g.centerY);
    float a1 = turns(g.p1x - g.centerX, g.p1y - g.centerY);
    if (g.low < g.high) {
        if (a1 < a0) // y grows downward, so a growing angle turns clockwise
            a1 += 1;
    } else if (a0 < a1) {
        a0 += 1;
    }
    const float scale = g.high != g.low ? (a1 - a0) / (g.high - g.low) : 0.0f;
    const float a = (reading * scale + (a1 - g.high * scale)) * 6.28318531f;
    const float length =
        (maths::hypot(g.p0x - g.centerX, g.p0y - g.centerY) + maths::hypot(g.p1x - g.centerX, g.p1y - g.centerY)) / 2;
    const float ux = maths::cos(a);
    const float uy = maths::sin(a);
    const float nx = -uy;
    const float ny = ux;
    const float bx = g.centerX + ux * g.hub;
    const float by = g.centerY + uy * g.hub;
    const float tx = g.centerX + ux * length;
    const float ty = g.centerY + uy * length;
    const float base = width / 2;
    const float tip = width / 4;
    Needle n;
    n.x[0] = bx + nx * base, n.y[0] = by + ny * base;
    n.x[1] = bx - nx * base, n.y[1] = by - ny * base;
    n.x[2] = tx - nx * tip, n.y[2] = ty - ny * tip;
    n.x[3] = tx + nx * tip, n.y[3] = ty + ny * tip;
    return n;
}

float wheelTurns(int steering, float speed) {
    // 2.2369 turns metres a second into mph; 0.00125 is 1/800.
    return steering * (0.5f - std::fabs(speed) * 2.2369f * 0.00125f) / 256;
}

float metresPerSecond(const Gauge &speedometer, float reading) {
    return reading * (speedometer.kmh ? 1 / 3.6f : 0.44704726f);
}

} // namespace reluva::nfs
