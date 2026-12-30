// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/surfacethunder/formats/sprite.h"

#include "common/bytes.h"

#include <string>

namespace reluva::surfacethunder {

namespace {

constexpr uint32_t kSpriteMark = 0x7851de34; // checked at 0x4497e4
constexpr uint32_t kFontMark = 0x29de4a12;   // checked at 0x440cc9
constexpr size_t kSpriteHeader = 0x2c;
constexpr uint32_t kHasAlpha = 0x8; // each frame's second offset is its alpha (0x449b7f)
constexpr uint32_t kNone = 0xffffffff;

// The words a frame's rows are coded in (0x449be9).
constexpr uint16_t kEndRow = 0xffff;
constexpr uint16_t kSkipRows = 0xfffe;

/**
 * Reads the sprite at `base`, `size` bytes long; its offsets count from
 * `base`, as the program's fix-up takes them (0x44aa30).
 */
Error readSprite(const uint8_t *base, size_t size, Sprite &out) {
    if (size < kSpriteHeader)
        return Error::fail("too short for a sprite");
    out.flags = readLE32(base + 0x0c);
    out.w = int16_t(readLE16(base + 0x1c));
    out.h = int16_t(readLE16(base + 0x1e));
    const int count = int16_t(readLE16(base + 0x22));
    const uint32_t table = readLE32(base + 0x28);
    if (out.w <= 0 || out.h <= 0 || out.w > 4096 || out.h > 4096 || count < 0)
        return Error::fail("not a sprite: " + std::to_string(out.w) + " x " + std::to_string(out.h));
    if (table > size || size_t(count) > (size - table) / 12)
        return Error::fail("its frames' table runs past its end");

    out.frames.clear();
    const size_t area = size_t(out.w) * size_t(out.h);
    for (int i = 0; i < count; ++i) {
        const uint8_t *rec = base + table + 12 * size_t(i);
        size_t at = readLE32(rec + 4);
        const uint32_t alphaAt = readLE32(rec + 8);
        const bool alpha = (out.flags & kHasAlpha) && alphaAt != kNone;
        size_t alphaPos = alphaAt;
        Sprite::Frame frame;
        frame.index.assign(area, 0);
        frame.alpha.assign(area, 0);
        auto word = [&](uint16_t &w) {
            if (at > size || size - at < 2)
                return false;
            w = readLE16(base + at);
            at += 2;
            return true;
        };
        int y = 0;
        while (y < out.h) {
            uint16_t code = 0;
            uint16_t n = 0;
            if (!word(code))
                return Error::fail("frame " + std::to_string(i) + " runs past the end");
            if (code == kEndRow) {
                ++y;
                continue;
            }
            if (code == kSkipRows) {
                if (!word(n))
                    return Error::fail("frame " + std::to_string(i) + " runs past the end");
                y += n;
                continue;
            }
            // One span a row: where it starts, then how many pixels,
            // padded to a whole word (0x449d0d).
            if (!word(n) || size - at < n || code + n > out.w)
                return Error::fail("frame " + std::to_string(i) + " has a span past its edge or end");
            const size_t row = size_t(y) * size_t(out.w) + code;
            const size_t padded = n + (n & 1u);
            if (alpha && (alphaPos > size || size - alphaPos < n))
                return Error::fail("frame " + std::to_string(i) + "'s alpha runs past the end");
            for (size_t k = 0; k < n; ++k) {
                frame.index[row + k] = base[at + k];
                frame.alpha[row + k] = alpha ? base[alphaPos + k] : (base[at + k] ? 255 : 0);
            }
            at += padded;
            alphaPos += padded;
            ++y;
        }
        out.frames.push_back(std::move(frame));
    }
    return Error::success();
}

/**
 * Reads the palette after a sprite's block (`at`, its length first): a
 * header of 8 bytes, its kind (2, three bytes an entry, in every file), the
 * number of entries and the first one's index, then the entries.
 */
Error readPalette(const std::vector<uint8_t> &bytes, size_t at, Sprite &out) {
    out.palette.fill({});
    if (bytes.size() - at < 4)
        return Error::fail("its palette is cut short");
    const uint32_t len = readLE32(bytes.data() + at);
    at += 4;
    if (len < 8 || bytes.size() - at < len)
        return Error::fail("its palette is cut short");
    const uint8_t *p = bytes.data() + at;
    if ((p[0] & 0xf) != 2)
        return Error::fail("a palette of kind " + std::to_string(p[0] & 0xf) + ": not a kind seen");
    const uint16_t count = readLE16(p + 2);
    const uint16_t first = readLE16(p + 4);
    if (size_t(first) + count > 256 || 8 + 3 * size_t(count) > len)
        return Error::fail("its palette runs past its end");
    for (size_t i = 0; i < count; ++i)
        out.palette[first + i] = {p[8 + 3 * i], p[9 + 3 * i], p[10 + 3 * i]};
    return Error::success();
}

} // namespace

Error parseSprite(const std::vector<uint8_t> &bytes, Sprite &out) {
    out = {};
    if (bytes.size() < 8 || readLE32(bytes.data() + 4) != kSpriteMark)
        return Error::fail("not a .mgs sprite");
    const uint32_t size = readLE32(bytes.data());
    if (size > bytes.size())
        return Error::fail("cut short: it says " + std::to_string(size) + " bytes");
    if (Error err = readSprite(bytes.data(), size, out))
        return err;
    // The palette follows when the flags' bit 0 says so (0x44987f).
    if (out.flags & 1)
        return readPalette(bytes, size, out);
    return Error::success();
}

Error parseFont(const std::vector<uint8_t> &bytes, Font &out) {
    out = {};
    if (bytes.size() < 0x24)
        return Error::fail("not a .mgFont font");
    // Three fonts have a header 8 bytes shorter, without the mark: the
    // program would refuse them, and names none of them.
    if (readLE32(bytes.data() + 4) != kFontMark)
        return Error::fail(readLE32(bytes.data() + 8) == 3 ? "a font in an older layout, which the game doesn't read"
                                                           : "not a .mgFont font");
    const uint32_t size = readLE32(bytes.data());
    if (size > bytes.size())
        return Error::fail("cut short: it says " + std::to_string(size) + " bytes");
    out.first = readLE16(bytes.data() + 0x14);
    out.last = readLE16(bytes.data() + 0x16);
    const uint16_t count = readLE16(bytes.data() + 0x18);
    out.height = readLE16(bytes.data() + 0x1a);
    const uint32_t glyphs = readLE32(bytes.data() + 0x1c);
    const uint32_t sprite = readLE32(bytes.data() + 0x20);
    if (out.last < out.first || count != out.last - out.first + 1 || glyphs > size ||
        size_t(count) > (size - glyphs) / 4 || sprite > size)
        return Error::fail("its glyphs' table is damaged");
    for (uint16_t i = 0; i < count; ++i)
        out.glyphs.push_back(
            {int16_t(readLE16(bytes.data() + glyphs + 4 * i)), int16_t(readLE16(bytes.data() + glyphs + 4 * i + 2))});
    if (Error err = readSprite(bytes.data() + sprite, size - sprite, out.sprite))
        return err;
    if (out.sprite.frames.size() != count)
        return Error::fail("its glyphs and frames differ in number");
    // The palette follows when the sprite's flags have 0x200 (0x440d37).
    if (out.sprite.flags & 0x200)
        return readPalette(bytes, size, out.sprite);
    return Error::success();
}

image::Image spriteFrameToImage(const Sprite &sprite, size_t frame) {
    image::Image img;
    img.w = sprite.w;
    img.h = sprite.h;
    img.rgba.resize(size_t(sprite.w) * sprite.h * 4);
    const Sprite::Frame &f = sprite.frames[frame];
    for (size_t i = 0; i < f.index.size(); ++i) {
        const Color c = sprite.palette[f.index[i]];
        uint8_t *p = img.rgba.data() + i * 4;
        p[0] = c.r;
        p[1] = c.g;
        p[2] = c.b;
        p[3] = f.alpha[i];
    }
    return img;
}

} // namespace reluva::surfacethunder
