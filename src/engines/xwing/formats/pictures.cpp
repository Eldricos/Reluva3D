// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/formats/pictures.h"

#include "common/bytes.h"
#include "engines/xwing/formats/rows.h"

#include <algorithm>
#include <string>

namespace reluva::xwing {

namespace {

constexpr uint32_t kMaxSize = 4096;

struct Rgb {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
};

void put(image::Image &img, size_t at, Rgb c, uint8_t alpha) {
    uint8_t *p = &img.rgba[at * 4];
    p[0] = c.r;
    p[1] = c.g;
    p[2] = c.b;
    p[3] = alpha;
}

image::Image blank(int w, int h) {
    image::Image img;
    img.w = w;
    img.h = h;
    img.rgba.assign(size_t(w) * size_t(h) * 4, 0);
    return img;
}

// The pixels of a DAT picture, after its colours.
bool datPixels(const uint8_t *p, const uint8_t *end, int type, const std::vector<Rgb> &colours, image::Image &img) {
    const size_t w = size_t(img.w);
    auto pixel = [&](size_t at, uint8_t index, uint8_t alpha) {
        if (index >= colours.size())
            return false;
        put(img, at, colours[index], alpha);
        return true;
    };
    if (type == 24) {
        const size_t n = w * size_t(img.h);
        if (size_t(end - p) != n * 2)
            return false;
        for (size_t i = 0; i < n; ++i)
            // A clear pixel's index can be past the colours.
            if (p[i * 2 + 1] && !pixel(i, p[i * 2], p[i * 2 + 1]))
                return false;
        return true;
    }
    for (size_t y = 0; y < size_t(img.h); ++y) {
        if (p == end)
            return false;
        size_t x = 0;
        for (int codes = *p++; codes > 0; --codes) {
            if (p == end)
                return false;
            const uint8_t code = *p++;
            const bool pairs = type == 23 && (code & 0xc0) == 0x80;
            const bool clear = type == 23 ? code >= 0xc0 : code >= 0x80;
            const size_t n = code < 0x80 ? code : type == 23 ? code & 0x3f : code & 0x7f;
            if (x + n > w || (!clear && size_t(end - p) < n * (pairs ? 2 : 1)))
                return false;
            for (size_t i = 0; i < n && !clear; ++i) {
                const uint8_t alpha = pairs ? *p++ : 255;
                const uint8_t index = *p++;
                if (alpha && !pixel(y * w + x + i, index, alpha))
                    return false;
            }
            x += n;
        }
        if (x != w)
            return false;
    }
    // A zero byte ends them.
    return end - p == 1 && *p == 0;
}

} // namespace

Error parseCbm(const std::vector<uint8_t> &data, std::vector<CbmFrame> &out) {
    constexpr size_t kHeader = 36;
    constexpr size_t kPalette = 0x800;
    out.clear();
    std::vector<CbmFrame> frames;
    if (data.size() < kHeader)
        return Error::fail("too short for a CBM");
    const uint32_t count = readLE32(data.data());
    size_t at = kHeader;
    for (uint32_t f = 0; f < count; ++f) {
        if (data.size() - at < kHeader + kPalette)
            return Error::fail("frame " + std::to_string(f) + " is cut short");
        const uint8_t *h = &data[at];
        const uint32_t w = readLE32(h);
        const uint32_t rows = readLE32(h + 4);
        const uint32_t compressed = readLE32(h + 8);
        const uint32_t size = readLE32(h + 12);
        at += kHeader + kPalette;
        if (w == 0 || rows == 0 || w > kMaxSize || rows > kMaxSize || compressed > 1 || size > data.size() - at)
            return Error::fail("frame " + std::to_string(f) + "'s header isn't a CBM's");
        CodedRows pixels;
        if (compressed) {
            size_t used = 0;
            if (!readCodedRows(&data[at], size, int(w), int(rows), pixels, used) || used != size)
                return Error::fail("frame " + std::to_string(f) + "'s rows don't decode");
        } else {
            if (size != w * rows)
                return Error::fail("frame " + std::to_string(f) + " isn't its size");
            pixels.values.assign(data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(at + size));
            pixels.drawn.assign(size, true);
        }
        // The palette is there twice: for a 16-bit screen, then as bytes.
        const uint8_t *colours = h + kHeader + 0x400;
        CbmFrame frame;
        frame.left = int(readLE32(h + 16));
        frame.top = int(readLE32(h + 20));
        frame.picture = blank(int(w), int(rows));
        for (size_t i = 0; i < pixels.values.size(); ++i)
            if (pixels.drawn[i]) {
                const uint8_t *c = colours + size_t(pixels.values[i]) * 4;
                put(frame.picture, i, {c[0], c[1], c[2]}, 255);
            }
        frames.push_back(std::move(frame));
        at += size;
    }
    if (at != data.size())
        return Error::fail("more follows its last frame");
    out = std::move(frames);
    return Error::success();
}

Error parseDat(const std::vector<uint8_t> &data, std::vector<ResourcePicture> &out) {
    constexpr size_t kHeader = 34;
    constexpr size_t kGroup = 24;
    constexpr size_t kPicture = 18;
    constexpr size_t kBody = 44;
    out.clear();
    if (data.size() < kHeader || readLE32(data.data()) != 0x57062357 || readLE32(&data[4]) != 0x56022356)
        return Error::fail("not a DAT of pictures");
    const size_t groups = readLE16(&data[10]);
    const size_t base = kHeader + groups * kGroup;
    if (base > data.size())
        return Error::fail("its groups are cut short");
    std::vector<ResourcePicture> pictures;
    for (size_t g = 0; g < groups; ++g) {
        const uint8_t *group = &data[kHeader + g * kGroup];
        const int id = readLE16(group);
        const size_t count = readLE16(group + 2);
        const uint64_t start = base + uint64_t(readLE32(group + 20));
        const uint64_t end = start + readLE32(group + 4);
        if (end > data.size())
            return Error::fail("group " + std::to_string(id) + " is cut short");
        auto at = size_t(start);
        for (size_t i = 0; i < count; ++i) {
            const std::string where = "picture " + std::to_string(i) + " of group " + std::to_string(id);
            if (end - at < kPicture + kBody)
                return Error::fail(where + " is cut short");
            const uint8_t *h = &data[at];
            const uint32_t size = readLE32(h + 14);
            const uint8_t *body = h + kPicture;
            const uint32_t colours = readLE32(body + 40);
            const uint32_t pixels = readLE32(body + 8);
            ResourcePicture picture;
            picture.group = readLE16(h + 10);
            picture.number = readLE16(h + 12);
            picture.type = readLE16(h);
            picture.x = int(readLE32(body + 24));
            picture.y = int(readLE32(body + 28));
            const int w = readLE16(h + 2);
            const int rows = readLE16(h + 4);
            if (size > end - at - kPicture || colours > 256 || pixels != kBody + colours * 3 || pixels > size ||
                (picture.type != 7 && picture.type != 23 && picture.type != 24) || w > int(kMaxSize) ||
                rows > int(kMaxSize))
                return Error::fail(where + "'s header isn't a DAT's");
            std::vector<Rgb> palette(colours);
            for (size_t c = 0; c < palette.size(); ++c)
                palette[c] = {body[kBody + c * 3], body[kBody + c * 3 + 1], body[kBody + c * 3 + 2]};
            picture.picture = blank(w, rows);
            if (!datPixels(body + pixels, body + size, picture.type, palette, picture.picture))
                return Error::fail(where + "'s pixels don't decode");
            pictures.push_back(std::move(picture));
            at += kPicture + size;
        }
        if (at != end)
            return Error::fail("group " + std::to_string(id) + " has more than its pictures");
    }
    out = std::move(pictures);
    return Error::success();
}

} // namespace reluva::xwing
