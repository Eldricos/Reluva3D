// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace reluva::test {

/** Writes an MPEG-1 video stream, its codes given as the standard prints them. */
struct Mpeg1Writer {
    std::vector<uint8_t> bytes;
    int used = 0; // bits of the last byte

    void bit(bool on) {
        if (used == 0)
            bytes.push_back(0);
        bytes.back() |= uint8_t(on ? 0x80 >> used : 0);
        used = (used + 1) % 8;
    }
    void put(uint32_t value, int bits) {
        for (int i = bits - 1; i >= 0; --i)
            bit(value >> i & 1);
    }
    /** Bits as "0110"; spaces are for reading. */
    void code(std::string_view bits) {
        for (const char c : bits)
            if (c != ' ')
                bit(c == '1');
    }
    void start(uint8_t code) {
        used = 0;
        bytes.insert(bytes.end(), {0, 0, 1, code});
    }
    /** A sequence header with the usual matrices. @param rate picture_rate's code: 3 is 25 a second. */
    void sequence(int width, int height, int rate = 3) {
        start(0xb3);
        put(uint32_t(width), 12);
        put(uint32_t(height), 12);
        put(1, 4);
        put(uint32_t(rate), 4);
        put(0x3ffff, 18);
        put(1, 1);
        put(20, 10);
        put(0, 3);
    }
    void group(bool closed = true) {
        start(0xb8);
        put(1u << 12, 25);
        put(closed ? 2 : 0, 2);
    }
    /** @param type 1 I, 2 P, 3 B. @param reach The vectors' f_code. */
    void picture(int type, int order, int reach = 1) {
        start(0);
        put(uint32_t(order), 10);
        put(uint32_t(type), 3);
        put(0xffff, 16);
        for (int i = 1; i < type; ++i)
            put(uint32_t(reach), 4); // in half samples
        put(0, 1);
    }
    void slice(int row, int quantiser) {
        start(uint8_t(row + 1));
        put(uint32_t(quantiser), 5);
        put(0, 1);
    }
    /** An intra block's first coefficient, by how it differs from the last of its plane's. */
    void dc(bool isLuma, int difference) {
        static constexpr std::string_view kLuma[] = {"100",  "00",    "01",     "101",    "110",
                                                     "1110", "11110", "111110", "1111110"};
        static constexpr std::string_view kChroma[] = {"00",    "01",     "10",      "110",     "1110",
                                                       "11110", "111110", "1111110", "11111110"};
        int size = 0;
        while (std::abs(difference) >> size)
            ++size;
        code((isLuma ? kLuma : kChroma)[size]);
        put(uint32_t(difference > 0 ? difference : difference + (1 << size) - 1), size);
    }
    /** Any other coefficient, by the escape. */
    void coefficient(int run, int level) {
        code("000001");
        put(uint32_t(run), 6);
        if (std::abs(level) > 127)
            put(level < 0 ? 0x80 : 0, 8);
        put(uint32_t(level) & 0xff, 8);
    }
    void endBlock() { code("10"); }
    /** An I picture, a slice to a row: each macroblock of one colour (Y, Cb, Cr). */
    template<class Colour>
    void flat(int columns, int rows, int order, Colour colour) {
        picture(1, order);
        for (int row = 0; row < rows; ++row) {
            slice(row, 8);
            int last[3] = {128, 128, 128};
            for (int column = 0; column < columns; ++column) {
                code("1 1"); // the next macroblock, intra
                const auto wanted = colour(column, row);
                for (int i = 0; i < 6; ++i) {
                    const size_t plane = i < 4 ? 0 : size_t(i) - 3;
                    dc(plane == 0, wanted[plane] - last[plane]);
                    last[plane] = wanted[plane];
                    endBlock();
                }
            }
        }
    }
};

/** A program stream of a video stream and a sound stream (none, if it's empty), in packets of `size` bytes. */
inline std::vector<uint8_t> mpeg1Program(const std::vector<uint8_t> &video, const std::vector<uint8_t> &sound,
                                         size_t size) {
    std::vector<uint8_t> out;
    const auto add = [&out](std::initializer_list<int> bytes) {
        for (const int b : bytes)
            out.push_back(uint8_t(b));
    };
    const auto pack = [&add] { add({0, 0, 1, 0xba, 0x21, 0, 1, 0, 1, 0x80, 0, 1}); };
    const auto packet = [&](int stream, const std::vector<uint8_t> &from, size_t at,
                            std::initializer_list<int> header) {
        const size_t count = std::min(size, from.size() - at);
        const size_t length = header.size() + count;
        add({0, 0, 1, stream, int(length >> 8), int(length & 0xff)});
        add(header);
        out.insert(out.end(), from.begin() + std::ptrdiff_t(at), from.begin() + std::ptrdiff_t(at + count));
    };
    pack();
    add({0, 0, 1, 0xbb, 0, 6, 0x80, 0, 1, 0, 0x21, 0xff}); // the system header
    add({0, 0, 1, 0xbe, 0, 4, 0x0f, 0, 0, 1});             // padding, with what looks like a start code's beginning
    for (size_t at = 0; at < video.size() || at < sound.size(); at += size) {
        pack();
        if (at < video.size()) {
            // A time it's shown, and one it's decoded, after stuffing and
            // the buffer's size; then packets with no time.
            if (at == 0)
                packet(0xe0, video, at, {0xff, 0xff, 0x60, 0x2e, 0x31, 0, 1, 0, 1, 0x11, 0, 1, 0, 1});
            else
                packet(0xe0, video, at, {0x0f});
        }
        if (at < sound.size())
            packet(0xc0, sound, at, {0x40, 0x20, 0x21, 0, 1, 0, 1});
    }
    add({0, 0, 1, 0xb9});
    return out;
}

/** An MPEG-1 film of 16 by 16 pixels, 25 a second, of 15 pictures: 5 red, 5 green, 5 blue. */
inline std::vector<uint8_t> threeColourFilm() {
    Mpeg1Writer w;
    w.sequence(16, 16);
    constexpr int kColours[3][3] = {{81, 90, 240}, {145, 54, 34}, {41, 240, 110}}; // BT.601's
    for (int i = 0; i < 15; ++i) {
        if (i % 5 == 0)
            w.group();
        w.flat(1, 1, i % 5, [&](int, int) { return std::vector<int>(kColours[i / 5], kColours[i / 5] + 3); });
    }
    w.start(0xb7);
    return mpeg1Program(w.bytes, {}, 100);
}

} // namespace reluva::test
