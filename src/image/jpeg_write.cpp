// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A baseline JPEG encoder, for recordings' frames (docs/common/recording.md):
// the sequential Huffman process of ITU-T T.81, with its Annex K example
// tables, in a JFIF file with 4:2:0 chroma.

#include "common/maths.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace reluva::image {

namespace {

// T.81 Annex K.1, in rows: luminance, then chrominance.
constexpr std::array<uint8_t, 64> kLumaQuant{16, 11, 10, 16, 24,  40,  51,  61,  12, 12, 14, 19, 26,  58,  60,  55,
                                             14, 13, 16, 24, 40,  57,  69,  56,  14, 17, 22, 29, 51,  87,  80,  62,
                                             18, 22, 37, 56, 68,  109, 103, 77,  24, 35, 55, 64, 81,  104, 113, 92,
                                             49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99};
constexpr std::array<uint8_t, 64> kChromaQuant{17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99,
                                               24, 26, 56, 99, 99, 99, 99, 99, 47, 66, 99, 99, 99, 99, 99, 99,
                                               99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
                                               99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99};

// T.81 Annex K.3: how many codes of each length 1-16, then their symbols.
struct HuffmanSpec {
    std::array<uint8_t, 16> counts;
    std::vector<uint8_t> symbols;
};

std::vector<uint8_t> runOf(uint8_t from, uint8_t to) {
    std::vector<uint8_t> out;
    for (int v = from; v <= to; ++v)
        out.push_back(uint8_t(v));
    return out;
}

std::vector<uint8_t> acSymbols(std::vector<uint8_t> head, const std::vector<std::pair<uint8_t, uint8_t>> &runs) {
    for (const auto &[from, to] : runs) {
        const auto run = runOf(from, to);
        head.insert(head.end(), run.begin(), run.end());
    }
    return head;
}

const HuffmanSpec &dcLuma() {
    static const HuffmanSpec kSpec{{0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0}, runOf(0, 11)};
    return kSpec;
}

const HuffmanSpec &dcChroma() {
    static const HuffmanSpec kSpec{{0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0}, runOf(0, 11)};
    return kSpec;
}

const HuffmanSpec &acLuma() {
    static const HuffmanSpec kSpec{
        {0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d},
        acSymbols({0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61,
                   0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08, 0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52,
                   0xd1, 0xf0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a},
                  {{0x25, 0x2a},
                   {0x34, 0x3a},
                   {0x43, 0x4a},
                   {0x53, 0x5a},
                   {0x63, 0x6a},
                   {0x73, 0x7a},
                   {0x83, 0x8a},
                   {0x92, 0x9a},
                   {0xa2, 0xaa},
                   {0xb2, 0xba},
                   {0xc2, 0xca},
                   {0xd2, 0xda},
                   {0xe1, 0xea},
                   {0xf1, 0xfa}})};
    return kSpec;
}

const HuffmanSpec &acChroma() {
    static const HuffmanSpec kSpec{
        {0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77},
        acSymbols({0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
                   0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0,
                   0x15, 0x62, 0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a},
                  {{0x26, 0x2a},
                   {0x35, 0x3a},
                   {0x43, 0x4a},
                   {0x53, 0x5a},
                   {0x63, 0x6a},
                   {0x73, 0x7a},
                   {0x82, 0x8a},
                   {0x92, 0x9a},
                   {0xa2, 0xaa},
                   {0xb2, 0xba},
                   {0xc2, 0xca},
                   {0xd2, 0xda},
                   {0xe2, 0xea},
                   {0xf2, 0xfa}})};
    return kSpec;
}

// Codes by symbol, assigned in order of length as T.81 Annex C does.
struct Code {
    uint16_t bits = 0;
    uint8_t length = 0;
};

std::array<Code, 256> codesOf(const HuffmanSpec &spec) {
    std::array<Code, 256> out{};
    uint16_t code = 0;
    size_t k = 0;
    for (int length = 1; length <= 16; ++length) {
        for (int i = 0; i < spec.counts[size_t(length - 1)]; ++i)
            out[spec.symbols[k++]] = Code{code++, uint8_t(length)};
        code = uint16_t(code << 1);
    }
    return out;
}

// The zigzag order, as T.81's Figure 5 walks a block: zigzag[i] is the
// place in rows of the i'th coefficient coded.
std::array<uint8_t, 64> zigzag() {
    std::array<uint8_t, 64> out{};
    int i = 0;
    for (int sum = 0; sum < 15; ++sum) {
        const int low = std::max(0, sum - 7);
        const int high = std::min(sum, 7);
        for (int k = low; k <= high; ++k) {
            const int row = sum % 2 ? k : sum - k;
            out[size_t(i++)] = uint8_t(row * 8 + (sum - row));
        }
    }
    return out;
}

class BitWriter {
public:
    explicit BitWriter(std::vector<uint8_t> &out) : _out(out) {}

    void put(uint32_t bits, int length) {
        _buffer = (_buffer << length) | (bits & ((1u << length) - 1));
        _count += length;
        while (_count >= 8) {
            const auto byte = uint8_t(_buffer >> (_count - 8));
            _out.push_back(byte);
            if (byte == 0xff)
                _out.push_back(0); // stuffed, so no marker is read in the data
            _count -= 8;
        }
    }

    // The last byte's unused bits are 1s (T.81 F.1.2.3).
    void flush() {
        if (_count > 0)
            put(0x7f, 8 - _count);
    }

private:
    std::vector<uint8_t> &_out;
    uint32_t _buffer = 0;
    int _count = 0;
};

// How many bits a coefficient's magnitude takes: its category (T.81 F.1.2.1).
int category(int value) {
    int magnitude = value < 0 ? -value : value;
    int bits = 0;
    while (magnitude) {
        ++bits;
        magnitude >>= 1;
    }
    return bits;
}

class Encoder {
public:
    Encoder(int quality, std::vector<uint8_t> &out)
        : _bits(out), _dcLuma(codesOf(dcLuma())), _dcChroma(codesOf(dcChroma())), _acLuma(codesOf(acLuma())),
          _acChroma(codesOf(acChroma())), _zigzag(zigzag()) {
        // 50 gives Annex K's tables, 100 all ones; below 50, coarser.
        const int q = std::clamp(quality, 1, 100);
        const double scale = q >= 50 ? (100 - q) / 50.0 : 50.0 / q;
        for (size_t i = 0; i < 64; ++i) {
            _lumaQuant[i] = uint8_t(std::clamp(std::lround(kLumaQuant[i] * scale), 1l, 255l));
            _chromaQuant[i] = uint8_t(std::clamp(std::lround(kChromaQuant[i] * scale), 1l, 255l));
        }
        for (int u = 0; u < 8; ++u)
            for (int x = 0; x < 8; ++x)
                _cos[size_t(u * 8 + x)] = float(maths::cos((2 * x + 1) * u * 3.14159265358979323846 / 16));
    }

    const std::array<uint8_t, 64> &lumaQuant() const { return _lumaQuant; }
    const std::array<uint8_t, 64> &chromaQuant() const { return _chromaQuant; }
    const std::array<uint8_t, 64> &order() const { return _zigzag; }

    // One 8x8 block of samples, level-shifted, through the DCT, quantized
    // and coded (T.81 A.3.3, F.1.2).
    void block(const std::array<float, 64> &samples, bool chroma, int &previousDc) {
        std::array<float, 64> rows{};
        for (int y = 0; y < 8; ++y)
            for (int u = 0; u < 8; ++u) {
                float sum = 0;
                for (int x = 0; x < 8; ++x)
                    sum += samples[size_t(y * 8 + x)] * _cos[size_t(u * 8 + x)];
                rows[size_t(y * 8 + u)] = sum;
            }
        const std::array<uint8_t, 64> &quant = chroma ? _chromaQuant : _lumaQuant;
        std::array<int, 64> coefficients{};
        for (int v = 0; v < 8; ++v)
            for (int u = 0; u < 8; ++u) {
                float sum = 0;
                for (int y = 0; y < 8; ++y)
                    sum += rows[size_t(y * 8 + u)] * _cos[size_t(v * 8 + y)];
                const float cu = u ? 1.0f : 0.70710678f;
                const float cv = v ? 1.0f : 0.70710678f;
                const size_t at = size_t(v * 8 + u);
                coefficients[at] = int(std::lround(sum * cu * cv / 4 / quant[at]));
            }
        const std::array<Code, 256> &dc = chroma ? _dcChroma : _dcLuma;
        const std::array<Code, 256> &ac = chroma ? _acChroma : _acLuma;
        const int diff = coefficients[0] - previousDc;
        previousDc = coefficients[0];
        emit(dc, category(diff), diff);
        int run = 0;
        for (size_t i = 1; i < 64; ++i) {
            const int value = coefficients[_zigzag[i]];
            if (!value) {
                ++run;
                continue;
            }
            for (; run > 15; run -= 16)
                put(ac[0xf0]);
            emit(ac, (run << 4) | category(value), value);
            run = 0;
        }
        if (run)
            put(ac[0x00]);
    }

    void finish() { _bits.flush(); }

private:
    void put(const Code &code) { _bits.put(code.bits, code.length); }

    // A symbol, then its value's low `size` bits, less one if negative
    // (T.81 F.1.2.1).
    void emit(const std::array<Code, 256> &table, int symbol, int value) {
        put(table[size_t(symbol)]);
        const int size = symbol & 15;
        if (size)
            _bits.put(uint32_t(value < 0 ? value - 1 : value), size);
    }

    BitWriter _bits;
    std::array<Code, 256> _dcLuma;
    std::array<Code, 256> _dcChroma;
    std::array<Code, 256> _acLuma;
    std::array<Code, 256> _acChroma;
    std::array<uint8_t, 64> _zigzag;
    std::array<uint8_t, 64> _lumaQuant{};
    std::array<uint8_t, 64> _chromaQuant{};
    std::array<float, 64> _cos{};
};

void put16(std::vector<uint8_t> &out, int value) {
    out.push_back(uint8_t(value >> 8));
    out.push_back(uint8_t(value));
}

void huffmanTable(std::vector<uint8_t> &out, int classAndId, const HuffmanSpec &spec) {
    out.push_back(uint8_t(classAndId));
    out.insert(out.end(), spec.counts.begin(), spec.counts.end());
    out.insert(out.end(), spec.symbols.begin(), spec.symbols.end());
}

} // namespace

std::vector<uint8_t> encodeJpeg(const Image &img, int quality) {
    std::vector<uint8_t> out;
    if (img.w <= 0 || img.h <= 0 || img.w > 65535 || img.h > 65535 ||
        img.rgba.size() < size_t(img.w) * size_t(img.h) * 4)
        return out;
    std::vector<uint8_t> data;
    Encoder encoder(quality, data);

    out = {0xff, 0xd8};                         // SOI
    out.insert(out.end(), {0xff, 0xe0, 0, 16}); // APP0: JFIF 1.02, no density, no thumbnail
    out.insert(out.end(), {'J', 'F', 'I', 'F', 0, 1, 2, 0, 0, 1, 0, 1, 0, 0});
    out.insert(out.end(), {0xff, 0xdb});
    put16(out, 2 + 2 * 65);
    for (int table = 0; table < 2; ++table) {
        out.push_back(uint8_t(table));
        const auto &quant = table ? encoder.chromaQuant() : encoder.lumaQuant();
        for (const uint8_t at : encoder.order())
            out.push_back(quant[at]);
    }
    // SOF0: 8-bit samples, Y at 2x2, Cb and Cr at 1x1.
    out.insert(out.end(), {0xff, 0xc0});
    put16(out, 17);
    out.push_back(8);
    put16(out, img.h);
    put16(out, img.w);
    out.insert(out.end(), {3, 1, 0x22, 0, 2, 0x11, 1, 3, 0x11, 1});
    out.insert(out.end(), {0xff, 0xc4});
    const size_t lengthAt = out.size();
    put16(out, 0);
    huffmanTable(out, 0x00, dcLuma());
    huffmanTable(out, 0x10, acLuma());
    huffmanTable(out, 0x01, dcChroma());
    huffmanTable(out, 0x11, acChroma());
    const size_t dhtLength = out.size() - lengthAt;
    out[lengthAt] = uint8_t(dhtLength >> 8);
    out[lengthAt + 1] = uint8_t(dhtLength);
    out.insert(out.end(), {0xff, 0xda, 0, 12, 3, 1, 0x00, 2, 0x11, 3, 0x11, 0, 63, 0});

    // Samples past the picture's edge repeat its last row and column.
    auto sample = [&](int x, int y, int channel) {
        const uint8_t *p = img.pixel(std::min(x, img.w - 1), std::min(y, img.h - 1));
        const float r = p[0];
        const float g = p[1];
        const float b = p[2];
        // JFIF's YCbCr, level-shifted by 128 for the DCT.
        if (channel == 0)
            return 0.299f * r + 0.587f * g + 0.114f * b - 128;
        if (channel == 1)
            return -0.168736f * r - 0.331264f * g + 0.5f * b;
        return 0.5f * r - 0.418688f * g - 0.081312f * b;
    };
    int dc[3] = {0, 0, 0};
    std::array<float, 64> samples{};
    for (int my = 0; my < img.h; my += 16)
        for (int mx = 0; mx < img.w; mx += 16) {
            for (int by = 0; by < 2; ++by)
                for (int bx = 0; bx < 2; ++bx) {
                    for (int y = 0; y < 8; ++y)
                        for (int x = 0; x < 8; ++x)
                            samples[size_t(y * 8 + x)] = sample(mx + bx * 8 + x, my + by * 8 + y, 0);
                    encoder.block(samples, false, dc[0]);
                }
            for (int channel = 1; channel <= 2; ++channel) {
                for (int y = 0; y < 8; ++y)
                    for (int x = 0; x < 8; ++x) {
                        const int sx = mx + x * 2;
                        const int sy = my + y * 2;
                        samples[size_t(y * 8 + x)] = (sample(sx, sy, channel) + sample(sx + 1, sy, channel) +
                                                      sample(sx, sy + 1, channel) + sample(sx + 1, sy + 1, channel)) /
                                                     4;
                    }
                encoder.block(samples, true, dc[channel]);
            }
        }
    encoder.finish();
    out.insert(out.end(), data.begin(), data.end());
    out.insert(out.end(), {0xff, 0xd9}); // EOI
    return out;
}

} // namespace reluva::image
