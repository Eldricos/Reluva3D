// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A small file of each kind the archives hold, made up for tests, laid out
// as docs/engines/gamepp/formats/ says.

#include "common/stream.h"

#include <bit>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace reluva::test {

using Bytes = std::vector<uint8_t>;

/** Writes a file field by field. */
class Maker {
public:
    Maker &u8(std::initializer_list<int> values) {
        for (const int v : values)
            _out.writeByte(uint8_t(v));
        return *this;
    }
    Maker &u16(std::initializer_list<int> values) {
        for (const int v : values)
            _out.writeUint16LE(uint16_t(v));
        return *this;
    }
    Maker &u32(std::initializer_list<int64_t> values) {
        for (const int64_t v : values)
            _out.writeUint32LE(uint32_t(v));
        return *this;
    }
    Maker &f32(std::initializer_list<float> values) {
        for (const float v : values)
            _out.writeUint32LE(std::bit_cast<uint32_t>(v));
        return *this;
    }
    /** Its length, then its characters. */
    Maker &string(const std::string &s) {
        _out.writeUint32LE(uint32_t(s.size()));
        _out.writeString(s);
        return *this;
    }
    Maker &fixed(const std::string &s, uint32_t size) {
        _out.writeFixedString(s, size);
        return *this;
    }
    Maker &bytes(const Bytes &b) {
        _out.write(b.data(), uint32_t(b.size()));
        return *this;
    }
    const Bytes &data() const { return _out.data(); }

private:
    MemoryWriteStream _out;
};

/** What a made-up model has; its parts are a triangle each. */
struct MadeUpModel {
    uint32_t version = 7;
    bool weights = false; ///< And a second root, joint 2, as the models with weights have.
    int64_t parentOfThird = 1;
    uint32_t see = 0;
};

/**
 * Three joints up a line, at y 0, 1 and 2, and a triangle on the second
 * and on the third; with weights, all three corners on the third.
 */
inline Bytes makeModel(const MadeUpModel &m = {}) {
    Maker f;
    f.u32({77, m.version, 2, 1, 1, 1, 2, 3, 1}).f32({0, 1, 0, 2}).u8({0, 1, m.weights, 1});
    f.u8({1}).u32({0, 0, 0, 0, 1}).u8({1}).u32({0, 0, 0, 1, 2});
    f.string("Muzzle").u32({2, 5}).f32({1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 3});
    f.u32({0, 0}).f32({0, 1, 0, 2});
    for (uint32_t v = 5; v <= std::min(m.version, 6u); ++v)
        f.u32({0});
    // Vertices: a place, a normal and a texture's.
    f.u32({3}).u8({1, 1, 0, 0}).u32({1}).u8({m.weights});
    const float corners[3][5] = {{0, 0, 0, 0, 0}, {1, 0, 0, 1, 0}, {0, 1, 0, 0, 1}};
    for (const auto &c : corners) {
        f.f32({c[0], c[1], c[2], 0, 0, -1, c[3], c[4]});
        if (m.weights && m.version >= 4)
            f.u32({1, 2}).f32({1});
        else if (m.weights)
            f.u32({2});
    }
    f.u32({0, 0, 1, 0}).u16({0, 1, 2});
    f.string("bare").u8({0});
    f.string("skin").u8({1});
    if (m.version >= 2)
        f.string("skin");
    f.u32({0, m.see, 0}).u8({1, 0, 1, 0});
    for (int i = 0; i < 4; ++i)
        f.u8({200, 100, 50, 255});
    f.f32({0, 0, 0, 0, 0, 1});
    f.string("skin.bmp").u32({0, 4}).u8({0, 0}).u32({0});
    f.string("").u32({0, 4}).u8({0, 0}).u32({0});
    f.string("root").u32({0}).f32({0, 0, 0});
    f.string("arm").u32({0}).f32({0, 1, 0});
    f.string("hand").u32({m.weights ? 2 : m.parentOfThird}).f32({0, 2, 0});
    if (m.version >= 3) {
        // The first part near, the second when the ground's 10 away.
        f.u32({1, 0}).f32({0, 0, 0}).u32({2}).f32({0, 100});
        f.u32({2, 0, 1, 0, 0, 0, 0, 1, 2, 0, 1, 0, 1});
    }
    return f.data();
}

/** Two frames of three joints: at rest, then the second turned a quarter about z and the first moved up 10. */
inline Bytes makeAnimation() {
    Maker f;
    f.u32({78, 1, 2}).u8({1});
    for (int frame = 0; frame < 2; ++frame) {
        const float half = 0.70710678f;
        f.u32({3}).u8({0, 1, 1}).f32({0, 0, 0, 1});
        if (frame)
            f.f32({0, 0, half, half});
        else
            f.f32({0, 0, 0, 1});
        f.f32({0, 0, 0, 1}).f32({0, frame ? 10.0f : 0.0f, 0, 0, 0, 0, 0, 0, 0});
    }
    return f.data();
}

/** 4 x 3 points over 40 by 30, from 0 to 65.535 high. */
inline Bytes makeHeightMap() {
    Maker f;
    f.u32({4, 3, 2}).f32({0, 0, 0, 40, 65.535f, 30});
    f.u16({0, 1000, 2000, 3000, 0, 10000, 20000, 3000, 0, 0, 0, 65535});
    return f.data();
}
inline Bytes makeGradeMap() {
    Maker f;
    f.u32({4, 3, 4}).f32({0, 0, 0, 40, 65.535f, 30});
    for (int i = 0; i < 12; ++i)
        f.u16({16384 - i * 1000, i * 5000});
    return f.data();
}

/**
 * 2 x 1 cells with views 9 cells across: from the first, all of the middle
 * row; from the second, three cells of the top one.
 */
inline Bytes makeVisibleMap(uint32_t version = 1) {
    const Bytes first = {0x44, 0xa9, 0x44};
    const Bytes second = {0x02, 0x83, 0xa0, 0x48};
    Maker f;
    f.u32({version, 2, 2, 1}).f32({0, 0, 40, 30});
    f.u16({0, 1}).u16({0, 0});
    if (version)
        f.u16({int(first.size())}).bytes(first).u16({int(second.size())}).bytes(second);
    else
        f.bytes(first).bytes(second);
    return f.data();
}

/** One region of 2 x 1 cells, of kind 2, at the land's corner; the rest nowhere. */
inline Bytes makePassabilityMap() {
    Maker f;
    f.u32({0, 2}).f32({0, 0, 40, 30});
    for (int i = 0; i < 192 * 192; ++i)
        f.u16({i < 2 ? 0x12 : 0});
    f.u16({0, 0, 0, 0, 0, 1, 0, 2, 1, 2});
    return f.data();
}

/** Only "A" and "B", side by side in one picture. */
inline Bytes makeFont() {
    Maker f;
    f.u32({3, 32, 224, 8, 32});
    const auto each = [&](int64_t otherwise, int64_t a, int64_t b) {
        for (int c = 32; c < 256; ++c)
            f.u32({c == 'A' ? a : c == 'B' ? b : otherwise});
    };
    each(-1, 0, 0);
    each(0, 6, 5);
    each(0, 0, 8);
    each(0, 0, 0);
    return f.data();
}

inline Bytes makeText() {
    const std::string texts("Hello\0Caf\xe9\ntwo\0", 15);
    Maker f;
    f.u32({2, int64_t(texts.size())});
    f.fixed("GREETING", 16).u32({0, 7, 10});
    f.fixed("PLACE", 16).u32({6, 10, 20});
    f.fixed(texts, uint32_t(texts.size()));
    return f.data();
}

/** A picture of 16 x 8, 24 bits a pixel: magenta on its right half. */
inline Bytes makePicture() {
    Maker f;
    f.fixed("BM", 2).u32({54 + 16 * 8 * 3, 0, 54, 40, 16, 8}).u16({1, 24}).u32({0, 0, 0, 0, 0, 0});
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 16; ++x)
            f.u8({x < 8 ? 40 : 255, x < 8 ? 160 : 0, x < 8 ? 90 : 255});
    return f.data();
}

/** A tenth of a second at 11025 Hz. */
inline Bytes makeSound() {
    const int samples = 1102;
    Maker f;
    f.fixed("RIFF", 4).u32({36 + samples}).fixed("WAVEfmt ", 8).u32({16}).u16({1, 1}).u32({11025, 11025}).u16({1, 8});
    f.fixed("data", 4).u32({samples});
    for (int i = 0; i < samples; ++i)
        f.u8({i % 40 < 20 ? 200 : 56});
    return f.data();
}

/** A line of a script: its library and the words after it. */
struct MadeUpLine {
    uint32_t library = 0;
    std::vector<uint32_t> words;
    uint32_t indent = 0;
    bool off = false;
};

/** One message, "Go(Int Speed)", with these lines, in a script with a variable, "Count", and an array, "List". */
inline Bytes makeScript(const std::vector<MadeUpLine> &lines) {
    Maker f;
    f.u32({1, 0, 0});
    f.u32({0, 1}).string("Side").u32({9, 2}).string("Empire").u32({1}).string("Rebels").u32({2});
    f.u32({0, 0});
    // Names: which each is, by the library of its kind.
    f.u32({1, 4});
    const std::pair<const char *, int> names[] = {{"Count", 0x22}, {"List", 0x25}, {"Side", 0x2b}, {"Go", 0x39}};
    for (const auto &[name, library] : names)
        f.fixed(name, 22).u32({0}).u16({1, library, 0x208, 1});
    const auto data = [&](const std::string &name) { f.u32({0, 0x208, 0, 0, 1, 0}).u8({0, 0}).string(name); };
    f.u32({1, 2, -1, 0, 0, 5}).u8({1});
    data("Count");
    f.u32({1, 0, 1, 1, 0, 0, 4, 0}).u8({0});
    data("List");
    f.u32({1, 0, 1, 0});
    f.u32({1, 0}).u8({0});
    f.u32({1, 1}).u8({0}).u32({0, 2, 0}).u8({0}).u32({1, 1, 0x208, 0}).u8({0}).string("Speed");
    f.u32({0, 0, 0, 0}).string("Go").u32({1});
    std::vector<uint32_t> words;
    std::vector<uint32_t> starts;
    for (const MadeUpLine &line : lines) {
        starts.push_back(uint32_t(lines.size() + words.size()));
        words.push_back(line.off << 30 | 1u << 22 | uint32_t(line.words.size() + 2) << 16 | line.indent << 12);
        words.push_back(line.library);
        words.insert(words.end(), line.words.begin(), line.words.end());
    }
    f.u32({0, int64_t(lines.size()), 0, int64_t(lines.size() + words.size()), 0});
    for (const auto *part : {&starts, &words})
        for (const uint32_t w : *part)
            f.u32({w});
    f.u32({1, 0}).u8({0});
    return f.data();
}

/** Lines of most kinds a script has: what they say is in the listing test. */
inline std::vector<MadeUpLine> madeUpLines() {
    const uint32_t none = 0xffffffff;
    return {
        {0x81, {0x6c614804, 0x6f}},                                                                        // a comment
        {0x9c, {3, 3, 0x1022, 0, 1, 0x2080005, 0x2083020, 7, none}},                                       // If
        {0x85, {0x10025, 0x8002, 1, 0x2080005, 0x20d3020, 0x3fc00000, none, 0x208000a}, 1},                // Set
        {0x39, {0xf, 3, 0x39, 0, 0}, 1, true},                                                             // Call Self
        {0x9f, {1, 2}},                                                                                    // EndIf
        {0x200, {0x10002, 0x2002b, 0x20000, none, 0x6002d, 0x10000, none, 0x2003020, 1, none, 0x39, 0, 0}} // a command
    };
}

} // namespace reluva::test
