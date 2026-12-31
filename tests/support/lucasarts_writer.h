// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "tests/support/big_endian_writer.h"

#include <cstdint>
#include <string>
#include <vector>

// LucasArts' later movies and music made up for tests, laid out as
// docs/common/video/sanm.md, docs/common/audio/vima.md and
// docs/common/audio/imuse.md say.

namespace reluva::test {

using Bytes = std::vector<uint8_t>;

/** Numbers of so many bits, one after another from the top of each byte. */
class BitWriter {
public:
    explicit BitWriter(Bytes &out) : _out(out) {}
    void put(uint32_t value, int bits) {
        for (int i = bits - 1; i >= 0; --i) {
            if (_used == 0)
                _out.push_back(0);
            _out.back() = uint8_t(_out.back() | (value >> i & 1) << (7 - _used));
            _used = (_used + 1) % 8;
        }
    }

private:
    Bytes &_out;
    int _used = 0;
};

/**
 * VIMA whose samples are all whole ones: a code's largest value, then the
 * sample. The step index only grows, by 6 a sample from 0.
 */
inline Bytes makeVima(const std::vector<int16_t> &samples, int channels) {
    BigEndianWriter head;
    if (channels == 2)
        head.u8(~0).u16(0);
    head.u8(0).u16(0);
    BitWriter bits(head.data);
    for (size_t c = 0; c < size_t(channels); ++c) {
        int index = 0;
        for (size_t i = c; i < samples.size(); i += size_t(channels)) {
            const int size = index < 45 ? 4 : index < 59 ? 5 : index < 74 ? 6 : 7;
            bits.put((1u << (size - 1)) - 1, size);
            bits.put(uint16_t(samples[i]), 16);
            index = index + 6 > 88 ? 88 : index + 6;
        }
    }
    return head.data;
}

inline Bytes chunk(const char *tag, const Bytes &data) {
    BigEndianWriter out;
    out.tag(tag).u32(uint32_t(data.size())).add(data);
    if (data.size() & 1)
        out.u8(0);
    return out.data;
}

/** A Bl16 picture of `width` x `height`: a header, then `data` as its codec has it. */
struct MadeUpPicture {
    int width = 16;
    int height = 16;
    int sequence = 0;
    uint8_t codec = 0;
    uint8_t swap = 0;
    std::vector<uint16_t> colours = std::vector<uint16_t>(4); ///< Of codes 0xf9 to 0xfc.
    uint16_t ground = 0;                                      ///< What a first picture's buffers are filled with.
    uint32_t unpacked = 0;
    std::vector<uint16_t> book = std::vector<uint16_t>(256);
    Bytes data;

    Bytes bytes() const {
        Bytes out(8);
        const auto u16 = [&](uint32_t v) { out.insert(out.end(), {uint8_t(v), uint8_t(v >> 8)}); };
        for (const int v : {width, 0, height, 0, sequence})
            u16(uint32_t(v));
        out.insert(out.end(), {codec, swap, 0, 0, 0, 0});
        for (const uint16_t c : colours)
            u16(c);
        u16(ground);
        u16(0);
        u16(unpacked);
        u16(unpacked >> 16);
        for (const uint16_t c : book)
            u16(c);
        out.resize(0x230);
        out.insert(out.end(), data.begin(), data.end());
        return out;
    }
};

/** A SANM file of these frames, 15 a second, its sound of 22050 Hz. */
inline Bytes makeSanm(int width, int height, const std::vector<Bytes> &frames, int channels = 2) {
    const auto le32 = [](Bytes &out, uint32_t v) {
        for (int shift = 0; shift < 32; shift += 8)
            out.push_back(uint8_t(v >> shift));
    };
    Bytes header{1, 0};
    le32(header, uint32_t(frames.size()));
    header.insert(header.end(),
                  {0, 0, uint8_t(width), uint8_t(width >> 8), uint8_t(height), uint8_t(height >> 8), 3, 0});
    le32(header, 66667);
    header.resize(1062);
    Bytes wave;
    for (const uint32_t v : {22050u, uint32_t(channels), 0u})
        le32(wave, v);
    BigEndianWriter body;
    body.add(chunk("SHDR", header)).add(chunk("FLHD", channels ? chunk("Wave", wave) : Bytes()));
    body.add(chunk("ANNO", {'m', 'a', 'd', 'e', 0}));
    for (const Bytes &f : frames)
        body.add(chunk("FRME", f));
    return chunk("SANM", body.data);
}

/** A gzip file of `data`, stored in blocks of at most `block` bytes. */
inline Bytes makeGzip(const Bytes &data, size_t block = 60000) {
    // With a name, as gzip itself writes.
    Bytes out{0x1f, 0x8b, 8, 8, 0, 0, 0, 0, 0, 0, 'm', 0};
    size_t at = 0;
    do {
        const size_t n = data.size() - at < block ? data.size() - at : block;
        out.push_back(at + n == data.size());
        out.insert(out.end(), {uint8_t(n), uint8_t(n >> 8), uint8_t(~n), uint8_t(~n >> 8)});
        out.insert(out.end(), data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(at + n));
        at += n;
    } while (at < data.size());
    out.resize(out.size() + 8); // the checksum and size, which aren't read
    return out;
}

/** A jump of made-up music, its places in frames. */
struct MadeUpJump {
    uint32_t at;
    uint32_t to;
    uint32_t hook;
    uint32_t fadeMillis;
};

/** iMUSE music of 22050 Hz, packed as VIMA `perBlock` frames at a time, and its last block not packed. */
inline Bytes makeImuse(const std::vector<int16_t> &samples, int channels, const std::vector<MadeUpJump> &jumps,
                       size_t perBlock = 100) {
    const uint32_t frameSize = uint32_t(channels) * 2;
    const uint32_t mapSize = 28 + uint32_t(jumps.size()) * 24 + 16 + 12;
    const uint32_t start = 16 + mapSize + 8;
    const uint32_t length = uint32_t(samples.size()) * 2;
    BigEndianWriter head;
    head.tag("iMUS").u32(start - 8 + length).tag("MAP ").u32(mapSize);
    head.tag("FRMT").u32(20).u32(start).u32(1).u32(16).u32(22050).u32(uint32_t(channels));
    head.tag("REGN").u32(8).u32(start).u32(length);
    for (const MadeUpJump &j : jumps)
        head.tag("JUMP")
            .u32(16)
            .u32(start + j.at * frameSize)
            .u32(start + j.to * frameSize)
            .u32(j.hook)
            .u32(j.fadeMillis);
    head.tag("STOP").u32(4).u32(start + length).tag("DATA").u32(length);

    BigEndianWriter list;
    BigEndianWriter blocks;
    int count = 1;
    list.u8(0).u32(start).u32(start);
    blocks.add(head.data);
    const size_t step = perBlock * size_t(channels);
    for (size_t at = 0; at < samples.size(); at += step, ++count) {
        const bool last = at + step >= samples.size();
        const std::vector<int16_t> part(samples.begin() + std::ptrdiff_t(at),
                                        last ? samples.end() : samples.begin() + std::ptrdiff_t(at + step));
        BigEndianWriter packed;
        if (last)
            for (const int16_t s : part)
                packed.u8(s).u8(s >> 8);
        else
            packed.add(makeVima(part, channels));
        list.u8(last ? 0 : 1).u32(uint32_t(part.size() * 2)).u32(uint32_t(packed.data.size()));
        blocks.add(packed.data);
    }
    BigEndianWriter out;
    out.tag("MCMP").u16(count).add(list.data).u16(10).add({'N', 'U', 'L', 'L', 0, 'V', 'I', 'M', 'A', 0});
    return out.add(blocks.data).data;
}

} // namespace reluva::test
