// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/formats/vr.h"

#include "common/bytes.h"
#include "common/fs.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace reluva::phoenixvr {

namespace {

// JPEG's example quantisation tables (ITU T.81, Annex K), in natural order.
constexpr std::array<int, 64> kLumaTable = {16, 11, 10, 16, 24,  40,  51,  61,  12, 12, 14, 19, 26,  58,  60,  55,
                                            14, 13, 16, 24, 40,  57,  69,  56,  14, 17, 22, 29, 51,  87,  80,  62,
                                            18, 22, 37, 56, 68,  109, 103, 77,  24, 35, 55, 64, 81,  104, 113, 92,
                                            49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99};
constexpr std::array<int, 64> kChromaTable = {17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99,
                                              24, 26, 56, 99, 99, 99, 99, 99, 47, 66, 99, 99, 99, 99, 99, 99,
                                              99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
                                              99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99};
// The AAN IDCT's scale for each coefficient, cos(kπ/16)·√2 products as 1.14 fixed point.
constexpr std::array<int, 64> kAanScales = {
    16384, 22725, 21407, 19266, 16384, 12873, 8867,  4520, 22725, 31521, 29692, 26722, 22725, 17855, 12299, 6270,
    21407, 29692, 27969, 25172, 21407, 16819, 11585, 5906, 19266, 26722, 25172, 22654, 19266, 15137, 10426, 5315,
    16384, 22725, 21407, 19266, 16384, 12873, 8867,  4520, 12873, 17855, 16819, 15137, 12873, 10114, 6967,  3552,
    8867,  12299, 11585, 10426, 8867,  6967,  4799,  2446, 4520,  6270,  5906,  5315,  4520,  3552,  2446,  1247};
// A block's coefficients in the order they're coded.
constexpr std::array<int, 64> kZigzag = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
                                         12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
                                         35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
                                         58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
// The most symbols a picture may hold, as the original's buffer (0x452079).
constexpr uint32_t kMaxSymbols = 5000000;
constexpr int kEndOfStream = 256;

/** Bits taken from each byte's highest first; past the end, zeros (as the bytes that follow are, to the original). */
class BitReader {
public:
    BitReader() = default;
    BitReader(const uint8_t *data, size_t size, size_t at = 0) : _data(data), _size(size), _at(at) {}

    int bit() {
        const int b = _at < _size && (_data[_at] & _mask) ? 1 : 0;
        _mask >>= 1;
        if (!_mask) {
            _mask = 0x80;
            _at++;
        }
        return b;
    }

    /** `n` bits, the first read the lowest. */
    uint32_t bits(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; i++)
            v |= static_cast<uint32_t>(bit()) << i;
        return v;
    }

    bool pastEnd() const { return _at >= _size; }

private:
    const uint8_t *_data = nullptr;
    size_t _size = 0;
    size_t _at = 0;
    int _mask = 0x80;
};

/**
 * Undoes the symbols' Huffman coding: a table of counts (first symbol,
 * last symbol, a count for each; again until a first symbol of 0), then
 * the codes, a 0 bit for a node's rarer child, up to the end-of-stream
 * symbol 256.
 */
Error decodeSymbols(const uint8_t *data, size_t size, uint32_t count, std::vector<uint8_t> &out) {
    constexpr int kNodes = 514;
    constexpr int kNone = kNodes - 1;
    std::array<uint32_t, kNodes> weight{};
    std::array<std::array<int, 2>, kNodes> child{};
    size_t at = 0;
    auto next = [&](int &b) {
        if (at >= size)
            return false;
        b = data[at++];
        return true;
    };
    int first = 0;
    if (!next(first))
        return Error::fail("a picture's symbol counts are cut short");
    for (;;) {
        int last = 0;
        if (!next(last))
            return Error::fail("a picture's symbol counts are cut short");
        for (int s = first; s <= last; s++) {
            int w = 0;
            if (!next(w))
                return Error::fail("a picture's symbol counts are cut short");
            weight[s] = static_cast<uint32_t>(w);
        }
        if (!next(first))
            return Error::fail("a picture's symbol counts are cut short");
        if (first == 0)
            break;
    }
    weight[kEndOfStream] = 1;
    weight[kNone] = 0x7fffffff;

    // Pairs the two lightest nodes until one is left; on equal weights the
    // first in the table is the lighter, as in the original (0x45b160).
    int free = kEndOfStream + 1;
    for (;;) {
        int lightest = kNone;
        int second = kNone;
        for (int i = 0; i < free; i++) {
            if (!weight[i])
                continue;
            if (weight[i] < weight[lightest]) {
                second = lightest;
                lightest = i;
            } else if (weight[i] < weight[second]) {
                second = i;
            }
        }
        if (second == kNone)
            break;
        weight[free] = weight[lightest] + weight[second];
        child[free] = {lightest, second};
        weight[lightest] = 0;
        weight[second] = 0;
        free++;
    }
    const int root = free - 1;
    if (root <= kEndOfStream)
        return Error::fail("a picture's symbol counts make no code");

    out.clear();
    out.reserve(count);
    BitReader bits(data, size, at);
    for (;;) {
        int node = root;
        while (node > kEndOfStream) {
            if (bits.pastEnd())
                return Error::fail("a picture's symbols are cut short");
            node = child[node][bits.bit()];
        }
        if (node == kEndOfStream)
            break;
        if (out.size() == count)
            return Error::fail("a picture has more symbols than its header says");
        out.push_back(static_cast<uint8_t>(node));
    }
    if (out.size() != count)
        return Error::fail("a picture has fewer symbols than its header says");
    return Error::success();
}

int multiply(int x, int c) {
    return static_cast<int>((static_cast<int64_t>(x) * c) >> 16);
}

// The AAN IDCT's butterflies on the eight values at v[0], v[step]... in place.
void idct8(int *v, int step) {
    const int r0 = v[0];
    const int r1 = v[step];
    const int r2 = v[2 * step];
    const int r3 = v[3 * step];
    const int r4 = v[4 * step];
    const int r5 = v[5 * step];
    const int r6 = v[6 * step];
    const int r7 = v[7 * step];
    // 1.414213562, 1.847759065, 1.082392200 and -2.613125930 as 16.16 fixed point.
    constexpr int kSqrt2 = 92682;
    constexpr int kC2 = 121095;
    constexpr int kC6a = 70936;
    constexpr int kC6b = -171254;

    const int even0 = r0 + r4;
    const int even1 = r0 - r4;
    const int sum26 = r2 + r6;
    const int diff26 = multiply(r2 - r6, kSqrt2) - sum26;
    const int t0 = even0 + sum26;
    const int t3 = even0 - sum26;
    const int t1 = even1 + diff26;
    const int t2 = even1 - diff26;

    const int z13 = r5 + r3;
    const int z10 = r5 - r3;
    const int z11 = r1 + r7;
    const int z12 = r1 - r7;
    const int t7 = z11 + z13;
    const int z5 = multiply(z10 + z12, kC2);
    const int t6 = multiply(z10, kC6b) - t7 + z5;
    const int t5 = multiply(z11 - z13, kSqrt2) - t6;
    const int t4 = multiply(z12, kC6a) - z5 + t5;

    v[0] = t0 + t7;
    v[step] = t1 + t6;
    v[2 * step] = t2 + t5;
    v[3 * step] = t3 - t4;
    v[4 * step] = t3 + t4;
    v[5 * step] = t2 - t5;
    v[6 * step] = t1 - t6;
    v[7 * step] = t0 - t7;
}

/** Columns, then rows; each result divided by 16, toward zero, and kept to -128..127. */
void idct(std::array<int, 64> &block) {
    for (int c = 0; c < 8; c++)
        idct8(block.data() + c, 8);
    for (int r = 0; r < 8; r++)
        idct8(block.data() + r * 8, 1);
    for (int &v : block)
        v = std::clamp(v / 16 + 128, 0, 255) - 128;
}

/** The three bit streams of a coded picture or frame, and their blocks one after another. */
class BlockDecoder {
public:
    Error open(const std::vector<uint8_t> &coded) {
        if (coded.size() < 8)
            return Error::fail("a picture's header is cut short");
        const uint32_t quality = readLE32(coded.data());
        const uint32_t size = readLE32(coded.data() + 4);
        if (size > coded.size() - 8 || size < 8)
            return Error::fail("a picture's data is cut short");
        const uint8_t *d = coded.data() + 8;
        const uint32_t huffmanSize = readLE32(d);
        const uint32_t count = readLE32(d + 4);
        if (count > kMaxSymbols)
            return Error::fail("a picture holds too many symbols");
        size_t at = 8;
        if (huffmanSize > size - at)
            return Error::fail("a picture's symbols are cut short");
        if (Error err = decodeSymbols(d + at, huffmanSize, count, _symbols))
            return err;
        at += huffmanSize;
        size_t streamSize = 0;
        const uint8_t *ac = stream(d, size, at, streamSize);
        if (!ac)
            return Error::fail("a picture's coefficients are cut short");
        _ac = BitReader(ac, streamSize);
        const uint8_t *dc = stream(d, size, at, streamSize);
        if (!dc)
            return Error::fail("a picture's DC values are cut short");
        _dc = BitReader(dc, streamSize);
        makeTables(static_cast<int>(quality));
        return Error::success();
    }

    /** The next block's Y, Cb and Cr, each -128..127. */
    Error next(std::array<std::array<int, 64>, 3> &out) {
        for (int plane = 0; plane < 3; plane++) {
            const std::array<int, 64> &q = plane ? _chroma : _luma;
            std::array<int, 64> &b = out[plane];
            b.fill(0);
            b[0] = static_cast<int8_t>(_dc.bits(8)) * q[0];
            for (int k = 1; k < 64;) {
                if (_symbol >= _symbols.size())
                    return Error::fail("a picture runs out of symbols");
                const int symbol = _symbols[_symbol++];
                if (symbol == 0)
                    break;
                if (symbol == 0xf0) {
                    k += 16;
                    continue;
                }
                k += symbol >> 4;
                if (k >= 64)
                    return Error::fail("a picture's block runs past its 64 coefficients");
                const int n = symbol & 15;
                int v = static_cast<int>(_ac.bits(n));
                // As JPEG: a top bit of 0 is a negative value.
                if (n && !(v & (1 << (n - 1))))
                    v += 1 - (1 << n);
                b[kZigzag[k]] = v * q[kZigzag[k]];
                k++;
            }
            idct(b);
        }
        return Error::success();
    }

private:
    static const uint8_t *stream(const uint8_t *d, size_t size, size_t &at, size_t &streamSize) {
        if (size - at < 4)
            return nullptr;
        streamSize = readLE32(d + at);
        at += 4;
        if (streamSize > size - at)
            return nullptr;
        const uint8_t *s = d + at;
        at += streamSize;
        return s;
    }

    // As the IJG library scales its tables by quality, but never below 8.
    void makeTables(int quality) {
        int scale = 5000;
        if (quality > 100)
            scale = 0;
        else if (quality >= 50)
            scale = 200 - 2 * quality;
        else if (quality > 0)
            scale = 5000 / quality;
        for (int i = 0; i < 64; i++) {
            _luma[i] = (std::clamp((kLumaTable[i] * scale + 50) / 100, 8, 255) * kAanScales[i]) >> 13;
            _chroma[i] = (std::clamp((kChromaTable[i] * scale + 50) / 100, 8, 255) * kAanScales[i]) >> 13;
        }
    }

    std::vector<uint8_t> _symbols;
    size_t _symbol = 0;
    BitReader _ac;
    BitReader _dc;
    std::array<int, 64> _luma{};
    std::array<int, 64> _chroma{};
};

/** JFIF's YCbCr to RGB, in 16.16 fixed point as the original's tables are (0x44f110). */
void storeBlock(const std::array<std::array<int, 64>, 3> &block, image::Image &img, int x0, int y0) {
    // Each term is truncated on its own, as the tables hold them.
    auto term = [](int v, double c) { return static_cast<int>(v * c); };
    auto component = [](int y, int c) { return static_cast<uint8_t>(std::clamp(y + c, 0, 0xff0000) >> 16); };
    for (int i = 0; i < 64; i++) {
        const int x = x0 + (i & 7);
        const int y = y0 + (i >> 3);
        if (x >= img.w || y >= img.h)
            continue;
        const int luma = (block[0][i] + 128) << 16;
        const int cb = block[1][i];
        const int cr = block[2][i];
        uint8_t *p = img.pixel(x, y);
        p[0] = component(luma, term(cr, 91881.472));
        p[1] = component(luma, term(cb, -22553.55904) + term(cr, -46801.87904));
        p[2] = component(luma, term(cb, 116129.792));
        p[3] = 255;
    }
}

} // namespace

const VrAnimation *VrFile::animation(const std::string &name) const {
    const std::string wanted = fs::toLower(name);
    for (const VrAnimation &a : animations)
        if (fs::toLower(a.name) == wanted)
            return &a;
    return nullptr;
}

Error parseVr(const std::vector<uint8_t> &data, VrFile &out) {
    out = {};
    if (data.size() < 8 || std::memcmp(data.data(), "HEAD", 4) != 0)
        return Error::fail("not a Phoenix VR picture (no HEAD)");
    bool picture = false;
    for (size_t at = 8; at + 8 <= data.size();) {
        const uint8_t *chunk = data.data() + at;
        const uint32_t size = readLE32(chunk + 4);
        if (size < 8 || size > data.size() - at)
            return Error::fail("a picture's chunk is cut short");
        const std::string tag(reinterpret_cast<const char *>(chunk), 4);
        if (tag == "STPC" || tag == "STWP") {
            out.panorama = tag == "STWP";
            out.coded.assign(chunk + 8, chunk + size);
            picture = true;
        } else if (tag == "ANWP") {
            if (size < 8 + 36)
                return Error::fail("an animation's header is cut short");
            VrAnimation anim;
            const char *name = reinterpret_cast<const char *>(chunk + 8);
            anim.name.assign(name, strnlen(name, 32));
            const uint32_t frames = readLE32(chunk + 40);
            size_t f = 44;
            for (uint32_t i = 0; i < frames; i++) {
                if (size - f < 8 || std::memcmp(chunk + f, "FRAM", 4) != 0)
                    return Error::fail("an animation's frame is cut short");
                const uint32_t frameSize = readLE32(chunk + f + 4);
                // A frame of its header alone changes nothing (the first of some animations).
                if (frameSize == 8) {
                    anim.frames.emplace_back();
                    f += frameSize;
                    continue;
                }
                if (size - f < 12)
                    return Error::fail("an animation's frame is cut short");
                const uint32_t blocks = readLE32(chunk + f + 8);
                if (frameSize < 12 || frameSize > size - f || blocks > (frameSize - 12) / 4)
                    return Error::fail("an animation's frame is cut short");
                VrFrame frame;
                for (uint32_t b = 0; b < blocks; b++)
                    frame.blocks.push_back(readLE32(chunk + f + 12 + 4 * b));
                frame.coded.assign(chunk + f + 12 + 4 * blocks, chunk + f + frameSize);
                anim.frames.push_back(std::move(frame));
                f += frameSize;
            }
            out.animations.push_back(std::move(anim));
        }
        at += size;
    }
    if (!picture)
        return Error::fail("a Phoenix VR file without its picture");
    return Error::success();
}

Error decodeVrPicture(const VrFile &file, image::Image &out) {
    out.w = file.panorama ? kPanoramaWidth : kStillWidth;
    out.h = file.panorama ? kPanoramaHeight : kStillHeight;
    out.rgba.assign(static_cast<size_t>(out.w) * out.h * 4, 0);
    BlockDecoder decoder;
    if (Error err = decoder.open(file.coded))
        return err;
    std::array<std::array<int, 64>, 3> block;
    for (int y = 0; y < out.h; y += 8) {
        for (int x = 0; x < out.w; x += 8) {
            if (Error err = decoder.next(block))
                return err;
            storeBlock(block, out, x, y);
        }
    }
    return Error::success();
}

Error applyVrFrame(const VrFrame &frame, image::Image &picture) {
    if (frame.blocks.empty())
        return Error::success();
    BlockDecoder decoder;
    if (Error err = decoder.open(frame.coded))
        return err;
    std::array<std::array<int, 64>, 3> block;
    for (uint32_t at : frame.blocks) {
        if (Error err = decoder.next(block))
            return err;
        const int x = static_cast<int>(at % static_cast<uint32_t>(picture.w));
        const int y = static_cast<int>(at / static_cast<uint32_t>(picture.w));
        if (y >= picture.h)
            return Error::fail("an animation's block is outside its picture");
        storeBlock(block, picture, x, y);
    }
    return Error::success();
}

image::Image panoramaFace(const image::Image &strip, int face) {
    constexpr int kTile = kFaceSize / 2;
    image::Image out;
    out.w = kFaceSize;
    out.h = kFaceSize;
    out.rgba.assign(static_cast<size_t>(kFaceSize) * kFaceSize * 4, 0);
    // Where each stored tile goes in the face, in tiles.
    constexpr int kTileX[4] = {0, 1, 1, 0};
    constexpr int kTileY[4] = {0, 0, 1, 1};
    for (int t = 0; t < 4; t++) {
        const int fromY = (face * 4 + t) * kTile;
        for (int y = 0; y < kTile && fromY + y < strip.h; y++)
            std::memcpy(out.pixel(kTileX[t] * kTile, kTileY[t] * kTile + y), strip.pixel(0, fromY + y), kTile * 4);
    }
    return out;
}

} // namespace reluva::phoenixvr
