// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Made-up files of LithTech's formats for its tests, each as small as it
// can be with something of everything in it.

#pragma once

#include "tests/support/zip_writer.h"

#include <bit>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace reluva::test {

/** Writes one value after another, little-endian. */
class Bytes {
public:
    Bytes &u8(uint32_t v) { return put(v, 1); }
    Bytes &u16(uint32_t v) { return put(v, 2); }
    Bytes &u32(uint32_t v) { return put(v, 4); }
    Bytes &f32(float v) { return put(std::bit_cast<uint32_t>(v), 4); }
    Bytes &vec(float x, float y, float z) { return f32(x).f32(y).f32(z); }
    /** `n` bytes of 0. */
    Bytes &zeros(size_t n) {
        data.resize(data.size() + n);
        return *this;
    }
    /** Letters alone, and after their count in 16 bits. */
    ///@{
    Bytes &letters(const std::string &s) {
        data.insert(data.end(), s.begin(), s.end());
        return *this;
    }
    Bytes &text(const std::string &s) { return u16(uint32_t(s.size())).letters(s); }
    ///@}
    /** Puts the position the next value will have over the 4 bytes at `at`. */
    void setHere(size_t at) {
        for (size_t i = 0; i < 4; ++i)
            data[at + i] = uint8_t(data.size() >> (8 * i));
    }

    std::vector<uint8_t> data;

private:
    Bytes &put(uint32_t v, int size) {
        for (int i = 0; i < size; ++i)
            data.push_back(uint8_t(v >> (8 * i)));
        return *this;
    }
};

/**
 * A texture 16 by 8: colour 1 (10, 20, 30), but its first pixel colour 2
 * (40, 50, 60). See-through, its first two pixels are 5 and 10 of 15 opaque
 * and the rest wholly.
 */
inline std::vector<uint8_t> makeTexture(bool seeThrough) {
    Bytes out;
    out.u32(0).u32(0xfffffffd).u16(16).u16(8).u32(4).u16(seeThrough ? 10 : 8).u16(0).u32(0x208).zeros(148);
    out.u32(0).u8(255).u8(10).u8(20).u8(30).u8(255).u8(40).u8(50).u8(60).zeros(253 * 4);
    const size_t pixels = 16 * 8 + 8 * 4 + 4 * 2 + 2 * 1;
    out.u8(2);
    out.data.resize(out.data.size() + pixels - 1, 1);
    if (seeThrough) {
        out.u8(0xa5);
        out.data.resize(out.data.size() + pixels / 2 - 1, 0xff);
    }
    return out.data;
}

/** A sprite of two textures, 5 a second. */
inline std::vector<uint8_t> makeSprite() {
    Bytes out;
    out.u32(2).u32(5).zeros(12).text("Art\\one.dtx").text("Art\\two.dtx");
    return out.data;
}

/** A PCX 4 by 2 of colours 0 to 3, 3 of them (255, 0, 255), each row a run and then single bytes. */
inline std::vector<uint8_t> makePcx() {
    Bytes out;
    out.u8(10).u8(5).u8(1).u8(8).u16(0).u16(0).u16(3).u16(1).zeros(53).u8(1).u16(4).zeros(60);
    out.u8(0xc2).u8(1).u8(2).u8(3); // 1 1 2 3
    out.u8(3).u8(0xc3).u8(0);       // 3 0 0 0
    out.u8(12).zeros(3).u8(200).u8(0).u8(0).u8(0).u8(200).u8(0).u8(255).u8(0).u8(255).zeros(252 * 3);
    return out.data;
}

/** A font with A, 2 wide at the start of letters.pcx, and B, 1 wide after it. */
inline std::vector<uint8_t> makeFont() {
    Bytes out;
    out.letters("letters.pcx").zeros(245);
    for (int c = 0; c < 256; ++c)
        out.u16(c == 'A' ? 2 : c == 'B' ? 1 : 0);
    for (int c = 0; c < 256; ++c)
        out.u16(c == 'B' ? 2 : 0);
    out.u32(3).f32(1).u32(0x7f800000).f32(1).u32(5).u32(2).u32(2);
    return out.data;
}

/** A course as the game's are written. */
inline std::vector<uint8_t> makeCourse() {
    return toBytes("\r\n[Course Info]\r\n\r\nname\t= \"Made Up A\"\r\nunlock_val\t= 0.5\r\n");
}

/**
 * A model of one triangle, its corners at (0, 0, 0), (1, 0, 0) and (0, 1, 0)
 * of a node 10 along x from the first. Its second animation, of 2 keys and
 * 1,000 ms, turns that node half round about y and moves its third corner
 * from (0, 2, 0) to (0, 4, 0).
 */
inline std::vector<uint8_t> makeModel() {
    Bytes out;
    size_t next = 0;
    const auto section = [&](const std::string &name) {
        if (next)
            out.setHere(next);
        out.text(name);
        next = out.data.size();
        out.u32(0xffffffff);
    };
    section("Header");
    out.text("MonolithExport Model File v6").text("a command");
    section("Geometry");
    out.zeros(24).u32(1).u16(0).u16(1);
    out.u32(1).f32(0).f32(0).f32(1).f32(0).f32(0).f32(1).u16(0).u16(1).u16(2).u8(0).u8(0).u8(127);
    out.u32(4).u32(3);
    for (int i = 0; i < 4; ++i) // the last a simpler shape's, in place of the first two
        out.vec(i == 1 ? 1.0f : 0.0f, i == 2 ? 1.0f : 0.0f, 0).u8(0).u8(0).u8(127).u8(1).u16(0).u16(i == 3 ? 1 : 0);
    section("Nodes");
    out.zeros(24).text("root").u16(0).u8(1).u32(0).u32(1);
    out.zeros(24).text("arm").u16(1).u8(6).u32(1).u16(2).u32(0);
    section("Animation");
    out.u32(2);
    for (uint32_t keys = 1; keys <= 2; ++keys) {
        out.text(keys == 1 ? "still" : "turn").u32((keys - 1) * 1000).zeros(24).u32(keys);
        for (uint32_t k = 0; k < keys; ++k)
            out.u32(k * 1000).zeros(24).text("");
        for (uint32_t k = 0; k < keys; ++k)
            out.vec(0, 0, 0).vec(0, 0, 0).f32(1);
        out.zeros(24);
        for (uint32_t k = 0; k < keys; ++k)
            out.vec(10, 0, 0).vec(0, k ? 1.0f : 0.0f, 0).f32(k ? 0.0f : 1.0f);
        for (uint32_t k = 0; k < keys; ++k)
            out.u8(0).u8(keys == 1 ? 0 : k * 200).u8(0);
        out.vec(1, 0.01f, 1).vec(0, keys == 1 ? 1.0f : 2.0f, 0);
    }
    section("AnimDims");
    out.vec(1, 2, 3).vec(4, 5, 6);
    section("TransformInfo");
    out.zeros(8);
    return out.data;
}

/** A property of an object's: `value` writes its value. */
inline void addProperty(Bytes &to, const std::string &name, uint32_t type, const std::function<void(Bytes &)> &value) {
    Bytes made;
    value(made);
    to.text(name).u8(type).u32(0).u16(uint32_t(made.data.size()));
    to.data.insert(to.data.end(), made.data.begin(), made.data.end());
}

/** An object of a class, with a name, a place, and `more`, of `count` properties. */
inline void addObject(Bytes &to, const std::string &type, const std::string &name, float x, float y, float z,
                      uint32_t count = 0, const std::function<void(Bytes &)> &more = nullptr) {
    Bytes made;
    made.text(type).u32(2 + count);
    addProperty(made, "Name", 0, [&](Bytes &b) { b.text(name); });
    addProperty(made, "Pos", 1, [&](Bytes &b) { b.vec(x, y, z); });
    if (more)
        more(made);
    to.u16(uint32_t(made.data.size()));
    to.data.insert(to.data.end(), made.data.begin(), made.data.end());
}

/**
 * A world's part: one flat square of `size` units from (x, y, z), facing up,
 * its texture a pixel a unit. With a lightmap flag (0x80) it has one of 2 by
 * 2 pixels: red, green, blue and white.
 */
inline void addPart(Bytes &to, const std::string &name, const std::string &texture, uint32_t flags, float x, float y,
                    float z, float size) {
    to.zeros(32).u32(6).text(name);
    const size_t lightAt = to.data.size();
    to.u32(0);
    for (const uint32_t count : {4, 1, 1, 1, 1, 2, 4, 3, 1, 1, 1})
        to.u32(count);
    to.vec(x, y, z).vec(x + size, y, z + size).zeros(12);
    to.u32(uint32_t(texture.size()) + 1).u32(1).letters(texture).u8(0);
    to.u8(4).u8(4);
    // What's seen from one leaf, and another that shares it.
    to.u16(1).u16(7).u16(3).letters("abc").u16(1).u32(0).f32(0);
    to.u16(0xffff).u16(0).u16(0).f32(0);
    to.vec(0, 1, 0).f32(y);
    to.vec(x, y, z).vec(1, 0, 0).vec(0, 0, 1).vec(1, 0, 0).vec(0, 0, 1).vec(255, 255, 255);
    to.u16(0).u32(0).u32(flags).zeros(4).u8(1).text("pan").text("8 0").u16(0).u16(1);
    to.u16(20).u16(20).zeros(8).u32(0);
    for (int outline = 0; outline < 2; ++outline)
        for (uint32_t i = 0; i < 4; ++i)
            to.u16(i).u8(1).u8(2).u8(3);
    to.u32(0).u32(0).u16(0).u32(0xffffffff).u32(0xfffffffe).zeros(16);
    to.text("portal").zeros(30);
    to.vec(x, y, z).vec(x, y, z + size).vec(x + size, y, z + size).vec(x + size, y, z);
    to.u32(1).u32(1).u32(1).zeros(24).u16(1).u16(0).zeros(6).u32(0);
    to.setHere(lightAt);
    to.u32(0).vec(x, y, z);
    if (flags & 0x80)
        to.u32(10).u8(2).u8(2).u16(0xf800).u16(0x07e0).u16(0x001f).u16(0xffff);
    else
        to.u32(0);
}

/**
 * A hole: ground 20 units square with a lightmap, a sky, the cup's own
 * part, and a model, 2 times its size and a quarter turned, at (5, 0, 5).
 * The tee is at (0, 0, 0) and the cup at (0, 0, 100).
 */
inline std::vector<uint8_t> makeWorld() {
    Bytes out;
    out.u32(127).u32(0).u32(0).u32(6).letters("a note").f32(20).zeros(32);
    out.setHere(4);
    out.u32(6);
    addObject(out, "ballStart_t", "tee", 0, 0, 0, 1,
              [](Bytes &b) { addProperty(b, "Default Position", 5, [](Bytes &v) { v.u8(1); }); });
    addObject(out, "ballStart_t", "tee2", 50, 0, 0);
    addObject(out, "inHole_t", "cup", 0, 0, 100);
    addObject(out, "SkyPointer", "pointer", 1, 2, 3, 1,
              [](Bytes &b) { addProperty(b, "SkyObjectName", 0, [](Bytes &v) { v.text("sky"); }); });
    addObject(out, "WorldModel", "sky", 0, 0, 0);
    addObject(out, "CModelDeco", "tree", 5, 0, 5, 4, [](Bytes &b) {
        addProperty(b, "Rotation", 7, [](Bytes &v) { v.vec(0, 1.5707964f, 0).f32(1); });
        addProperty(b, "model_name", 0, [](Bytes &v) { v.text("tree.abc"); });
        addProperty(b, "skin_name", 0, [](Bytes &v) { v.text("ground.dtx"); });
        addProperty(b, "scale", 3, [](Bytes &v) { v.f32(2); });
    });
    out.setHere(8);
    const auto part = [&](const std::string &name, const std::string &texture, uint32_t flags, float y) {
        const size_t next = out.data.size();
        out.u32(0);
        addPart(out, name, texture, flags, 0, y, 0, 20);
        out.setHere(next);
    };
    part("", "ground.dtx", 0x81, 0);
    out.u32(2);
    part("sky", "ground.dtx", 0x21, 50);
    part("cup", "none.dtx", 0x1, 1);
    out.vec(0, 0, 0).vec(20, 50, 20);
    return out.data;
}

} // namespace reluva::test
