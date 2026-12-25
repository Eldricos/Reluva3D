// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::test {

/**
 * An AVI of 8 by 4 pixels in Microsoft Video 1, a frame each 100 ms: red,
 * green, blue; with a sound stream of `sound` in `soundFormat` (a
 * WAVEFORMATEX), in one chunk, if they're given.
 */
inline std::vector<uint8_t> threeColourMovie(std::span<const uint8_t> soundFormat = {},
                                             std::span<const uint8_t> sound = {}) {
    std::vector<uint8_t> b;
    auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            b.push_back(uint8_t(v >> (8 * i)));
    };
    auto tag = [&](const char *t) { b.insert(b.end(), t, t + 4); };
    // Each chunk's size is put in once its data is.
    std::vector<size_t> open;
    auto begin = [&](const char *id, const char *type) {
        tag(id);
        open.push_back(b.size());
        u32(0);
        if (type)
            tag(type);
    };
    auto end = [&]() {
        const size_t at = open.back();
        open.pop_back();
        const uint32_t size = uint32_t(b.size() - at - 4);
        for (int i = 0; i < 4; ++i)
            b[at + size_t(i)] = uint8_t(size >> (8 * i));
    };
    begin("RIFF", "AVI ");
    begin("LIST", "hdrl");
    begin("avih", nullptr);
    u32(100000);
    b.resize(b.size() + 52);
    end();
    begin("LIST", "strl");
    begin("strh", nullptr);
    tag("vids");
    tag("MSVC");
    b.resize(b.size() + 48);
    end();
    begin("strf", nullptr);
    u32(40);
    u32(8);
    u32(4);
    u32(16u << 16 | 1); // planes, bits
    tag("CRAM");
    b.resize(b.size() + 20);
    end();
    end();
    if (!soundFormat.empty()) {
        begin("LIST", "strl");
        begin("strh", nullptr);
        tag("auds");
        u32(0);
        b.resize(b.size() + 44);
        end();
        begin("strf", nullptr);
        b.insert(b.end(), soundFormat.begin(), soundFormat.end());
        end();
        end();
    }
    end();
    begin("LIST", "movi");
    // A block of one colour: the colour with its top bit set, as b >= 0x80.
    for (uint32_t colour : {0xfc00u, 0x83e0u, 0x801fu}) {
        begin("00dc", nullptr);
        for (int block = 0; block < 2; ++block) {
            b.push_back(uint8_t(colour));
            b.push_back(uint8_t(colour >> 8));
        }
        end();
    }
    if (!sound.empty()) {
        begin("01wb", nullptr);
        b.insert(b.end(), sound.begin(), sound.end());
        end();
        if (sound.size() & 1)
            b.push_back(0);
    }
    end();
    end();
    return b;
}

} // namespace reluva::test
