// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MSVFW32's video codecs (the ICM), as Microsoft documents ICLocate and
// ICSendMessage: Indeo Video 5 only, on Reluva's own decoder
// (docs/common/video/indeo5.md), decompressing to 16-, 24- or 32-bit RGB.
// Of a codec's own messages (0x5001 and on), only Indeo's request to paint
// transparent pixels one colour does anything; the rest are taken and
// change nothing.

#include "emulation/x86/win32.h"

#include "video/indeo5.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kVidc = 0x63646976; // "vidc": a video codec
constexpr uint32_t kIv50 = 0x30355649; // "IV50"
constexpr uint32_t kIv50Lower = 0x30357669;
constexpr uint32_t kBiRgb = 0;
constexpr uint32_t kBiBitFields = 3;
constexpr uint32_t kIcErrOk = 0;
constexpr uint32_t kIcErrUnsupported = 0xffffffffu; // -1
constexpr uint32_t kIcErrBadFormat = 0xfffffffeu;   // -2
constexpr uint32_t kIcErrError = 0xffffff9cu;       // -100
constexpr uint32_t kHurryUp = 0x80000000u;          // decode, but don't draw
constexpr uint32_t kIcmUser = 0x4000;
constexpr uint32_t kDecompressQuery = kIcmUser + 11;
constexpr uint32_t kDecompressBegin = kIcmUser + 12;
constexpr uint32_t kDecompress = kIcmUser + 13;
constexpr uint32_t kDecompressEnd = kIcmUser + 14;
constexpr uint32_t kDecompressExQuery = kIcmUser + 60;
constexpr uint32_t kDecompressExBegin = kIcmUser + 61;
constexpr uint32_t kDecompressEx = kIcmUser + 62;
constexpr uint32_t kDecompressExEnd = kIcmUser + 63;
constexpr uint32_t kCodecOwn = 0x5000; // ICM_RESERVED_HIGH: past it, a codec's own
// Indeo's options: a structure of its size, "IV50", a version, which
// options (2: decoding's), a field not traced, then flags (at 20). Of
// decoding's, 0x200 with the top bit set paints transparent pixels the
// colour at 0x54, as 0xRRGGBB (tried on Intel's codec with the structure
// the game sends, 0x451a70).
constexpr uint32_t kIndeoOptions = 0x5001;
constexpr uint32_t kDecodeOptions = 2;
constexpr uint32_t kOptionsSet = 0x80000000u;
constexpr uint32_t kFillTransparent = 0x200;

// A BITMAPINFOHEADER's fields that say what's drawn: as the program gave it.
struct Format {
    int width = 0;
    int height = 0; // negative: top down
    int bits = 0;
    uint32_t compression = 0;
    uint32_t sizeImage = 0;
    std::array<uint32_t, 3> masks{}; // BI_BITFIELDS's red, green, blue
};

Format readFormat(Cpu &c, uint32_t at) {
    Format f;
    if (!at || !c.valid(at, 40))
        return f;
    f.width = int32_t(c.read32(at + 4));
    f.height = int32_t(c.read32(at + 8));
    f.bits = c.read16(at + 14);
    f.compression = c.read32(at + 16);
    f.sizeImage = c.read32(at + 20);
    if (f.compression == kBiBitFields && c.valid(at + 40, 12))
        f.masks = {c.read32(at + 40), c.read32(at + 44), c.read32(at + 48)};
    else if (f.bits == 16)
        f.masks = {0x7c00, 0x03e0, 0x001f};
    else
        f.masks = {0xff0000, 0x00ff00, 0x0000ff};
    return f;
}

bool indeo5(const Format &f) {
    return f.compression == kIv50 || f.compression == kIv50Lower;
}

bool drawable(const Format &f) {
    return f.width > 0 && f.height != 0 &&
           ((f.bits == 16 && (f.compression == kBiRgb || f.compression == kBiBitFields)) ||
            ((f.bits == 24 || f.bits == 32) && f.compression == kBiRgb));
}

// An 8-bit channel into a mask's bits.
uint32_t place(uint32_t value, uint32_t mask) {
    if (!mask)
        return 0;
    const int shift = std::countr_zero(mask);
    const int width = std::popcount(mask);
    return ((value >> (8 - std::min(width, 8))) << shift) & mask;
}

struct Codec {
    video::Indeo5Decoder decoder;
    std::vector<uint8_t> rgba; // the decoder's picture, width x height x 4
    bool fill = false;         // transparent pixels painted `fillColour`
    uint32_t fillColour = 0;   // 0xRRGGBB
};

// Decodes a frame of `size` bytes and, unless hurried, draws the part of
// it at (sx, sy, sw, sh) into the destination's (dx, dy, dw, dh), scaled
// to it nearest-pixel.
uint32_t decompress(Cpu &c, Codec &codec, uint32_t flags, uint32_t data, uint32_t size, const Format &out,
                    uint32_t pixels, std::array<int, 8> area) {
    if (size && !c.valid(data, size))
        return kIcErrError;
    if (size && codec.decoder.decode(c.memory().data() + data, size))
        return kIcErrError;
    const int w = codec.decoder.width();
    const int h = codec.decoder.height();
    if ((flags & kHurryUp) || !w || !h || !drawable(out))
        return kIcErrOk;
    codec.rgba.resize(size_t(w) * size_t(h) * 4);
    codec.decoder.rgba(codec.rgba.data(), w * 4);
    if (codec.fill && codec.decoder.hasTransparency())
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                if (!codec.decoder.opaque(x, y)) {
                    uint8_t *p = codec.rgba.data() + (size_t(y) * size_t(w) + size_t(x)) * 4;
                    p[0] = uint8_t(codec.fillColour >> 16);
                    p[1] = uint8_t(codec.fillColour >> 8);
                    p[2] = uint8_t(codec.fillColour);
                }
    auto [dx, dy, dw, dh, sx, sy, sw, sh] = area;
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0)
        return kIcErrOk;
    const int rows = std::abs(out.height);
    const int bytes = out.bits / 8;
    const uint32_t pitch = (uint32_t(out.width) * uint32_t(out.bits) + 31) / 32 * 4;
    if (!c.valid(pixels, pitch * uint32_t(rows)))
        return kIcErrError;
    uint8_t *base = c.memory().data() + pixels;
    for (int y = std::max(dy, 0); y < std::min(dy + dh, rows); ++y) {
        const int from = std::clamp(sy + (y - dy) * sh / dh, 0, h - 1);
        const int row = out.height > 0 ? rows - 1 - y : y;
        uint8_t *line = base + size_t(row) * pitch;
        for (int x = std::max(dx, 0); x < std::min(dx + dw, out.width); ++x) {
            const uint8_t *p = codec.rgba.data() +
                               (size_t(from) * size_t(w) + size_t(std::clamp(sx + (x - dx) * sw / dw, 0, w - 1))) * 4;
            uint8_t *q = line + size_t(x) * size_t(bytes);
            if (bytes == 2) {
                const uint32_t v = place(p[0], out.masks[0]) | place(p[1], out.masks[1]) | place(p[2], out.masks[2]);
                q[0] = uint8_t(v);
                q[1] = uint8_t(v >> 8);
            } else {
                q[0] = p[2];
                q[1] = p[1];
                q[2] = p[0];
                if (bytes == 4)
                    q[3] = 0;
            }
        }
    }
    return kIcErrOk;
}

} // namespace

void Win32Process::addVideoCodecStandIns() {
    const char *v = "MSVFW32.dll";
    auto codecs = std::make_shared<std::map<uint32_t, Codec>>();
    auto next = std::make_shared<uint32_t>(0x7c0000);
    // ICLocate(type, handler, BITMAPINFOHEADER *in, *out, mode): a codec
    // that takes `in` (to `out`, if given); 0 if there's none.
    stdcall(v, "ICLocate", 5, [codecs, next](Cpu &c) {
        if (c.arg(0) != kVidc)
            return 0u;
        const Format in = readFormat(c, c.arg(2));
        if (!indeo5(in) || (c.arg(3) && !drawable(readFormat(c, c.arg(3)))))
            return 0u;
        const uint32_t handle = (*next)++;
        (*codecs)[handle];
        return handle;
    });
    stdcall(v, "ICClose", 1, [codecs](Cpu &c) {
        codecs->erase(c.arg(0));
        return kIcErrOk;
    });
    // ICSendMessage(codec, message, first, second): ICDECOMPRESS is flags,
    // the source's format and data, the destination's; ICDECOMPRESSEX adds
    // the destination's area, then the source's.
    stdcall(v, "ICSendMessage", 4, [codecs](Cpu &c) {
        const auto it = codecs->find(c.arg(0));
        if (it == codecs->end())
            return kIcErrBadFormat;
        Codec &codec = it->second;
        const uint32_t message = c.arg(1);
        const uint32_t first = c.arg(2);
        if (message == kIndeoOptions && c.valid(first, 0x58) && c.read32(first) >= 0x58 &&
            indeo5(Format{.compression = c.read32(first + 4)}) && c.read32(first + 12) == kDecodeOptions &&
            (c.read32(first + 20) & kOptionsSet)) {
            codec.fill = c.read32(first + 20) & kFillTransparent;
            codec.fillColour = c.read32(first + 0x54) & 0xffffff;
        }
        if (message >= kCodecOwn)
            return kIcErrOk;
        switch (message) {
        case kDecompressQuery:
        case kDecompressBegin:
            return indeo5(readFormat(c, first)) && (!c.arg(3) || drawable(readFormat(c, c.arg(3)))) ? kIcErrOk
                                                                                                    : kIcErrBadFormat;
        case kDecompressExQuery:
        case kDecompressExBegin:
            if (!c.valid(first, 52))
                return kIcErrBadFormat;
            return indeo5(readFormat(c, c.read32(first + 4))) &&
                           (!c.read32(first + 12) || drawable(readFormat(c, c.read32(first + 12))))
                       ? kIcErrOk
                       : kIcErrBadFormat;
        case kDecompress: {
            if (!c.valid(first, 24))
                return kIcErrBadFormat;
            const Format in = readFormat(c, c.read32(first + 4));
            const Format out = readFormat(c, c.read32(first + 12));
            const int rows = std::abs(out.height);
            return decompress(c, codec, c.read32(first), c.read32(first + 8), in.sizeImage, out, c.read32(first + 16),
                              {0, 0, out.width, rows, 0, 0, in.width, std::abs(in.height)});
        }
        case kDecompressEx: {
            if (!c.valid(first, 52))
                return kIcErrBadFormat;
            const Format in = readFormat(c, c.read32(first + 4));
            const Format out = readFormat(c, c.read32(first + 12));
            std::array<int, 8> area{};
            for (uint32_t i = 0; i < 8; ++i)
                area[i] = int32_t(c.read32(first + 20 + i * 4));
            return decompress(c, codec, c.read32(first), c.read32(first + 8), in.sizeImage, out, c.read32(first + 16),
                              area);
        }
        case kDecompressEnd:
        case kDecompressExEnd:
            return kIcErrOk;
        default:
            return kIcErrUnsupported;
        }
    });
}

} // namespace reluva::x86
