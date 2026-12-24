// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/smc.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::smc {

namespace {

/** The last 256 sets of colours a frame gave, for a block to name one by number. */
template<size_t Count>
class ColorSets {
public:
    /** The colours of a run of blocks: new ones, or `reuse` ones given before. */
    bool next(const uint8_t *&p, const uint8_t *end, bool reuse, std::array<uint8_t, Count> &out) {
        if (reuse) {
            if (p >= end)
                return false;
            out = _sets[*p++];
            return true;
        }
        if (size_t(end - p) < Count)
            return false;
        std::copy(p, p + Count, out.begin());
        p += Count;
        _sets[_at++] = out;
        return true;
    }

private:
    std::array<std::array<uint8_t, Count>, 256> _sets{};
    uint8_t _at = 0;
};

} // namespace

Decoder::Decoder(int width, int height) : _blocksWide((width + 3) / 4), _blocksHigh((height + 3) / 4) {
    _picture.create(width, height, PixelFormat::kCLUT8);
}

void Decoder::put(int block, const std::array<uint8_t, 16> &pixels) {
    const int left = block % _blocksWide * 4;
    const int top = block / _blocksWide * 4;
    for (int y = 0; y < 4 && top + y < _picture.h; ++y)
        for (int x = 0; x < 4 && left + x < _picture.w; ++x)
            _picture.row(top + y)[left + x] = pixels[size_t(y * 4 + x)];
}

std::array<uint8_t, 16> Decoder::take(int block) const {
    std::array<uint8_t, 16> out{};
    const int left = block % _blocksWide * 4;
    const int top = block / _blocksWide * 4;
    for (int y = 0; y < 4 && top + y < _picture.h; ++y)
        for (int x = 0; x < 4 && left + x < _picture.w; ++x)
            out[size_t(y * 4 + x)] = _picture.row(top + y)[left + x];
    return out;
}

bool Decoder::decode(const uint8_t *data, uint32_t size) {
    if (size == 0)
        return true;
    if (size < 4)
        return false;
    // A byte of flags, then the frame's length again.
    const uint8_t *p = data + 4;
    const uint8_t *end = data + size;
    ColorSets<2> pairs;
    ColorSets<4> quads;
    ColorSets<8> octets;
    const int blocks = _blocksWide * _blocksHigh;
    int at = 0;
    while (at < blocks) {
        if (p >= end)
            return false;
        const uint8_t op = *p++;
        const int kind = op >> 4;
        int count = (op & 15) + 1;
        if (kind < 8 && (kind & 1)) {
            if (p >= end)
                return false;
            count = *p++ + 1;
        }
        const int repeated = kind == 4 || kind == 5 ? 2 : 1;
        if (count * repeated > blocks - at)
            return false;
        std::array<uint8_t, 16> pixels{};
        switch (kind) {
        case 0:
        case 1:
            at += count;
            break;
        case 2:
        case 3:
        case 4:
        case 5: // the last block, or the last two, again
            if (at < repeated)
                return false;
            for (int i = 0; i < count * repeated; ++i, ++at)
                put(at, take(at - repeated));
            break;
        case 6:
        case 7:
            if (p >= end)
                return false;
            pixels.fill(*p++);
            for (int i = 0; i < count; ++i)
                put(at++, pixels);
            break;
        case 8:
        case 9: {
            std::array<uint8_t, 2> colors{};
            if (!pairs.next(p, end, kind & 1, colors) || end - p < count * 2)
                return false;
            for (int i = 0; i < count; ++i, p += 2) {
                const unsigned flags = readBE16(p);
                for (unsigned n = 0; n < 16; ++n)
                    pixels[n] = colors[(flags >> (15 - n)) & 1];
                put(at++, pixels);
            }
            break;
        }
        case 10:
        case 11: {
            std::array<uint8_t, 4> colors{};
            if (!quads.next(p, end, kind & 1, colors) || end - p < count * 4)
                return false;
            for (int i = 0; i < count; ++i, p += 4) {
                const uint32_t flags = readBE32(p);
                for (unsigned n = 0; n < 16; ++n)
                    pixels[n] = colors[(flags >> (30 - 2 * n)) & 3];
                put(at++, pixels);
            }
            break;
        }
        case 12:
        case 13: {
            std::array<uint8_t, 8> colors{};
            if (!octets.next(p, end, kind & 1, colors) || end - p < count * 6)
                return false;
            for (int i = 0; i < count; ++i, p += 6) {
                // Three words, each 12 bits of a row and 4 of the last row.
                const uint32_t a = readBE16(p);
                const uint32_t b = readBE16(p + 2);
                const uint32_t c = readBE16(p + 4);
                const uint32_t upper = (a & 0xfff0) << 8 | b >> 4;
                const uint32_t lower = (c & 0xfff0) << 8 | (a & 15) << 8 | (b & 15) << 4 | (c & 15);
                for (unsigned n = 0; n < 8; ++n) {
                    pixels[n] = colors[(upper >> (21 - 3 * n)) & 7];
                    pixels[8 + n] = colors[(lower >> (21 - 3 * n)) & 7];
                }
                put(at++, pixels);
            }
            break;
        }
        case 14:
            if (end - p < count * 16)
                return false;
            for (int i = 0; i < count; ++i, p += 16) {
                std::copy(p, p + 16, pixels.begin());
                put(at++, pixels);
            }
            break;
        default:
            return false;
        }
    }
    return true;
}

} // namespace reluva::smc
