// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/surfacethunder/formats/picture.h"

#include "common/bytes.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>

namespace reluva::surfacethunder {

namespace {

constexpr size_t kHeader = 0x40;
constexpr uint32_t kRawRows = 0x1;        // rows stored as they are (0x44f5da)
constexpr uint32_t kPalette = 0x8;        // a palette after the header (0x44f4b4)
constexpr uint32_t kNoPalette = 0x800000; // the palette skipped though 0x8 is set (0x44f7ff)
constexpr size_t kPaletteBlock = 0x408;   // what's kept for it, whatever its kind (0x44f80d)
constexpr uint32_t kAlpha = 0x20000;      // a plane of alpha after the pixels (0x44f6c7)

/**
 * The game's decompressor (0x4513a0, read through 0x451570): blocks
 * written into a 16 KB ring, from which the bytes are read in order. Laid
 * out as the program's is, with the 256 bytes after the ring mirroring its
 * start (0x451320), so a copy reaching past the ring's end reads what the
 * program would.
 */
class Lz77 {
public:
    Lz77(const std::vector<uint8_t> &bytes, size_t at) : _in(bytes), _at(at) {}

    /** Fills `out` with `n` bytes; false if the data ends first. */
    bool read(uint8_t *out, size_t n) {
        while (n > 0) {
            if (_avail == 0 && !block())
                return false;
            const size_t take = std::min(n, _avail);
            std::memcpy(out, _ring.data() + _pos, take);
            _pos = (_pos + take) & (kRing - 1);
            _avail -= take;
            out += take;
            n -= take;
        }
        return true;
    }

    size_t at() const { return _at; }

private:
    static constexpr size_t kRing = 0x4000;
    static constexpr size_t kMirror = 0x100;

    bool byte(uint8_t &b) {
        if (_at >= _in.size())
            return false;
        b = _in[_at++];
        return true;
    }

    bool block() {
        uint8_t b = 0;
        uint8_t c = 0;
        uint8_t x = 0;
        if (!byte(b))
            return false;
        uint8_t *dst = _ring.data() + _pos;
        size_t n = 0;
        switch (b & 0xc0) {
        case 0x00: { // a copy from earlier in the ring: 14 bits of where, a byte of how many
            if (!byte(c) || !byte(x))
                return false;
            const size_t from = (size_t(b) << 8 | c) & (kRing - 1);
            n = x;
            for (size_t i = 0; i < n; ++i)
                dst[i] = _ring[from + i];
            break;
        }
        case 0x40: // a run of up to 63 of one byte
            n = b & 0x3f;
            if (!byte(x))
                return false;
            std::memset(dst, x, n);
            break;
        case 0x80: // a run of up to 16383
            if (!byte(c) || !byte(x))
                return false;
            n = (size_t(b) << 8 | c) & (kRing - 1);
            std::memset(dst, x, n);
            break;
        default: // up to 63 bytes as they are
            n = b & 0x3f;
            if (_in.size() - _at < n)
                return false;
            std::memcpy(dst, _in.data() + _at, n);
            _at += n;
            break;
        }
        if (_pos < kMirror) {
            const size_t end = std::min(_pos + n, kMirror);
            std::memcpy(_ring.data() + kRing + _pos, _ring.data() + _pos, end - _pos);
        }
        if (_pos + n >= kRing)
            std::memcpy(_ring.data(), _ring.data() + kRing, _pos + n - kRing);
        _avail = n;
        return true;
    }

    const std::vector<uint8_t> &_in;
    size_t _at;
    // A long run can reach a whole ring past its end.
    std::array<uint8_t, 2 * kRing + kMirror> _ring{};
    size_t _pos = 0;
    size_t _avail = 0;
};

} // namespace

Error parsePalette(const uint8_t *p, size_t len, std::array<Color, 256> &out) {
    out.fill({});
    if (len < 8)
        return Error::fail("its palette is cut short");
    // Its size by its kind (0x44bd90): 2 is the only kind in the files.
    if ((p[0] & 0xf) != 2)
        return Error::fail("a palette of kind " + std::to_string(p[0] & 0xf) + ": not a kind seen");
    const uint16_t count = readLE16(p + 2);
    const uint16_t first = readLE16(p + 4);
    if (size_t(first) + count > 256 || 8 + 3 * size_t(count) > len)
        return Error::fail("its palette runs past its end");
    for (size_t i = 0; i < count; ++i)
        out[first + i] = {p[8 + 3 * i], p[9 + 3 * i], p[10 + 3 * i]};
    return Error::success();
}

Error parsePicture(const std::vector<uint8_t> &bytes, size_t &at, Picture &out) {
    out = {};
    if (at > bytes.size() || bytes.size() - at < kHeader || std::memcmp(bytes.data() + at, "lz77", 4) != 0)
        return Error::fail("not an lz77 picture");
    const uint8_t *h = bytes.data() + at;
    const uint32_t w = readLE32(h + 0x04);
    const uint32_t ht = readLE32(h + 0x08);
    const uint32_t depth = readLE32(h + 0x0c);
    const uint32_t pitch = readLE32(h + 0x10);
    out.colorKey = uint16_t(readLE32(h + 0x14));
    out.flags = readLE32(h + 0x18);
    const bool palette = (out.flags & kPalette) && !(out.flags & kNoPalette);
    if ((depth != 1 && depth != 2) || (depth == 1) != palette)
        return Error::fail(std::to_string(depth) + " bytes a pixel" + (palette ? " with" : " without") +
                           " a palette: not a kind seen");
    if (w == 0 || ht == 0 || w > 4096 || ht > 4096 || pitch < depth * w || pitch > 8192)
        return Error::fail(std::to_string(w) + " x " + std::to_string(ht) + ", " + std::to_string(pitch) +
                           " bytes a row: not a picture");
    out.w = int(w);
    out.h = int(ht);
    out.depth = int(depth);
    size_t dataAt = at + kHeader;
    if (palette) {
        if (bytes.size() - dataAt < kPaletteBlock)
            return Error::fail("its palette is cut short");
        if (Error err = parsePalette(bytes.data() + dataAt, kPaletteBlock, out.palette))
            return err;
        dataAt += kPaletteBlock;
    }

    std::vector<uint8_t> row(pitch);
    out.pixels.resize(size_t(w) * ht);
    Lz77 lz(bytes, dataAt);
    size_t rawAt = dataAt;
    for (uint32_t y = 0; y < ht; ++y) {
        if (out.flags & kRawRows) {
            if (bytes.size() - rawAt < pitch)
                return Error::fail("cut short");
            std::memcpy(row.data(), bytes.data() + rawAt, pitch);
            rawAt += pitch;
        } else if (!lz.read(row.data(), pitch))
            return Error::fail("cut short");
        for (uint32_t x = 0; x < w; ++x)
            out.pixels[size_t(y) * w + x] = depth == 1 ? row[x] : readLE16(row.data() + 2 * x);
    }
    size_t end = out.flags & kRawRows ? rawAt : lz.at();
    if (out.flags & kAlpha) {
        // Its own stream, the ring cleared again (0x44f709).
        Lz77 plane(bytes, end);
        out.alpha.resize(size_t(w) * ht);
        if (!plane.read(out.alpha.data(), out.alpha.size()))
            return Error::fail("its alpha is cut short");
        end = plane.at();
    }
    at = end;
    return Error::success();
}

Error parsePicture(const std::vector<uint8_t> &bytes, Picture &out) {
    size_t at = 0;
    return parsePicture(bytes, at, out);
}

Error parsePictureList(const std::vector<uint8_t> &bytes, std::vector<Picture> &out) {
    out.clear();
    if (bytes.size() < 4)
        return Error::fail("too short");
    const uint32_t count = readLE32(bytes.data());
    // A picture's header alone is more than 4 bytes, so a count past this is damage.
    if (count > bytes.size() / 4)
        return Error::fail(std::to_string(count) + " pictures: past its end");
    size_t at = 4;
    for (uint32_t i = 0; i < count; ++i) {
        Picture pic;
        if (Error err = parsePicture(bytes, at, pic))
            return Error::fail("picture " + std::to_string(i) + ": " + err.message);
        out.push_back(std::move(pic));
    }
    if (at != bytes.size())
        return Error::fail(std::to_string(bytes.size() - at) + " bytes after its pictures");
    return Error::success();
}

image::Image pictureToImage(const Picture &pic) {
    image::Image img;
    img.w = pic.w;
    img.h = pic.h;
    img.rgba.resize(size_t(pic.w) * pic.h * 4);
    for (size_t i = 0; i < pic.pixels.size(); ++i) {
        const uint16_t v = pic.pixels[i];
        uint8_t *p = img.rgba.data() + i * 4;
        if (pic.depth == 1) {
            const Color c = pic.palette[v & 0xff];
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
        } else {
            p[0] = uint8_t(((v >> 10) & 31) * 255 / 31);
            p[1] = uint8_t(((v >> 5) & 31) * 255 / 31);
            p[2] = uint8_t((v & 31) * 255 / 31);
        }
        p[3] = pic.alpha.empty() ? 255 : pic.alpha[i];
    }
    return img;
}

} // namespace reluva::surfacethunder
