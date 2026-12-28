// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the New Worlds unit tests build their data from, in code: .cat
// archives following docs/engines/newworlds/formats/cat.md, string tables,
// textures, models and maps, so no game data is needed.

#pragma once

#include "engines/newworlds/formats/cat_archive.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace reluva::newworlds::testing {

struct Item {
    std::string path; // empty for containers
    uint16_t tag;
    std::string payload;
    std::vector<Item> children;
};

inline Item file(std::string path, uint16_t tag, std::string payload) {
    return {std::move(path), tag, std::move(payload), {}};
}

inline Item container(uint16_t tag, std::vector<Item> children) {
    return {"", tag, "", std::move(children)};
}

inline void put16(std::vector<uint8_t> &b, uint16_t v) {
    b.push_back(uint8_t(v));
    b.push_back(uint8_t(v >> 8));
}

inline void put32(std::vector<uint8_t> &b, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        b.push_back(uint8_t(v >> (8 * i)));
}

inline void set32(std::vector<uint8_t> &b, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        b[at + size_t(i)] = uint8_t(v >> (8 * i));
}

inline uint32_t chunkLength(const Item &it) {
    if (it.children.empty() && !isContainerTag(it.tag))
        return 6 + uint32_t(it.payload.size());
    uint32_t n = 6;
    for (const Item &c : it.children)
        n += chunkLength(c);
    return n;
}

struct Builder {
    std::vector<uint8_t> table;
    std::vector<uint8_t> data;
    uint32_t count = 0;
    uint32_t index = 0;

    void add(const std::vector<Item> &items) {
        for (const Item &it : items) {
            const bool isContainer = isContainerTag(it.tag);
            // The real offset is data position + 12 (two chunk headers).
            put32(table, uint32_t(data.size()) + 12);
            put16(table, uint16_t(index++));
            table.push_back(0);
            table.push_back(0x15);
            put16(data, it.tag);
            if (isContainer) {
                put32(data, chunkLength(it) - 6);
                table.resize(table.size() + 256, 0xcd); // junk, as in real files
                ++count;
                add(it.children);
                ++index; // a folder uses an extra index after its children
            } else {
                put32(data, uint32_t(it.payload.size()));
                data.insert(data.end(), it.payload.begin(), it.payload.end());
                const size_t base = table.size();
                table.resize(base + 326, 0);
                std::memcpy(&table[base], it.path.data(), it.path.size());
                set32(table, base + 0x116, uint32_t(it.payload.size()));
                set32(table, base + 0x11e, 966294866); // 2000-08-14 23:14:26 UTC
                ++count;
            }
        }
    }

    std::vector<uint8_t> build() const {
        std::vector<uint8_t> body;
        put16(body, 5);
        put32(body, uint32_t(table.size() + 4));
        put32(body, count);
        body.insert(body.end(), table.begin(), table.end());
        body.insert(body.end(), data.begin(), data.end());
        std::vector<uint8_t> out;
        put16(out, 1);
        put32(out, uint32_t(body.size()));
        out.insert(out.end(), body.begin(), body.end());
        return out;
    }
};

inline std::filesystem::path writeArchive(const std::filesystem::path &dir, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(dir);
    auto p = dir / "test.cat";
    std::ofstream(p, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    return p;
}

inline const char *const kPrefix = "c:\\prjs\\game\\stc\\bin\\rsc\\dat\\pc_win32\\";

inline std::vector<Item> sampleItems() {
    return {
        file(std::string(kPrefix) + "str\\eng\\miss\\rom01.stb", cattag::kStrings, "strings!"),
        container(cattag::kTextureSet,
                  {file(std::string(kPrefix) + "lbp\\txr\\rom\\rb_muzzl.mmb", cattag::kMmb, "8 bytes."),
                   file(std::string(kPrefix) + "lbp\\txr\\rom\\rb_muzzl.mp0", cattag::kTexture, "pixels")}),
        container(cattag::kFontSet,
                  {container(cattag::kFontPart, {file(std::string(kPrefix) + "gui\\font.fif", cattag::kFif, "font")})}),
        file("c:\\prjs\\STNWSFX\\alert003.wav", cattag::kWave, "RIFF...."),
    };
}

// Laid out like the start of rom01.stb: count, then (id, UTF-16 text, 0).
inline std::vector<uint8_t> stringTableBytes(const std::vector<std::pair<uint32_t, std::u16string>> &strings,
                                             uint32_t count) {
    std::vector<uint8_t> b;
    put32(b, count);
    for (const auto &[id, str] : strings) {
        put32(b, id);
        for (char16_t c : str)
            put16(b, uint16_t(c));
        put16(b, 0);
    }
    return b;
}

// Format 6: u32 6, u32 palette count, palette (blue, green, red, 0),
// u32 0, u32 width, u32 height, indices, alpha.
// keyIndex >= 0: colour-keyed layout (u32 1, u32 key, width, height).
inline std::vector<uint8_t> textureBytes(uint32_t w, uint32_t h, uint32_t format = 6, int keyIndex = -1) {
    std::vector<uint8_t> b;
    put32(b, format);
    put32(b, 2);
    b.insert(b.end(), {0x10, 0x20, 0xf0, 0}); // index 0: red 0xf0, green 0x20, blue 0x10
    b.insert(b.end(), {0xff, 0x00, 0x00, 0}); // index 1: pure blue
    if (keyIndex >= 0) {
        put32(b, 1);
        put32(b, uint32_t(keyIndex));
    } else {
        put32(b, 0);
    }
    put32(b, w);
    put32(b, h);
    for (uint32_t i = 0; i < w * h; ++i)
        b.push_back(uint8_t(i % 2)); // indices alternate 0, 1
    if (format == 6)
        for (uint32_t i = 0; i < w * h; ++i)
            b.push_back(uint8_t(i * 10)); // alpha
    return b;
}

inline void putF(std::vector<uint8_t> &b, float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    put32(b, v);
}

// A two-sided triangle laid out as in docs/engines/newworlds/formats/geo.md: face 0
// in the file header, face 1 its back, one edge group (or none, as in
// terrain tiles).
// Two triangles back to back. With twoParts the back is part 1, with its
// own copy of the vertices.
inline std::vector<uint8_t> triangleGeo(bool withEdges = true, bool oddAttachment = false, bool twoParts = false) {
    const float pos[3][2] = {{0, 0}, {100, 0}, {0, 200}};
    const float uv[3][2] = {{0, 0}, {65536, 0}, {0, 65536}};
    const uint32_t parts = twoParts ? 2 : 1;
    std::vector<uint8_t> b;
    auto corner = [&](uint32_t v) {
        put32(b, v);
        putF(b, uv[v][0]);
        putF(b, uv[v][1]);
        for (int i = 0; i < 5; ++i)
            put32(b, 0);
    };
    put32(b, 0);
    put32(b, 2);
    put32(b, 3);
    put32(b, 0); // header = face 0: 2 faces, 3 corners
    corner(0);
    corner(1);
    corner(2);
    put32(b, 0);
    put32(b, 0);
    put32(b, 3);
    put32(b, parts - 1); // face 1, the back
    corner(2);
    corner(1);
    corner(0);
    put32(b, parts - 1);
    put32(b, 1);
    put32(b, parts);
    put32(b, 0); // bounds, no attachments
    putF(b, 0);
    putF(b, 0);
    putF(b, 224);
    put32(b, 1);
    put32(b, 0);
    put32(b, 0);
    if (oddAttachment) // odd-length data puts the part data off 4-byte alignment
        b.insert(b.end(), {0x1c, 0x00, 0x0c});
    put32(b, 0);
    put32(b, 1);
    put32(b, parts); // part data
    for (uint32_t part = 0; part < parts; ++part) {
        if (part > 0)
            put32(b, 0); // end of the previous part
        put32(b, part);
        put32(b, 3); // part 1 starts with 1, as in ptank_l
        for (auto &p : pos) {
            putF(b, p[0]);
            putF(b, p[1]);
            putF(b, 0);
        }
        put32(b, 1);
        put32(b, 2); // two normals
        putF(b, 0);
        putF(b, 0);
        putF(b, 1);
        putF(b, 0);
        putF(b, 0);
        putF(b, -1);
        if (withEdges && !twoParts) {
            put32(b, 1);
            put32(b, 1);
            put32(b, 3); // one group of three edges
            const uint32_t edges[3][2] = {{0, 1}, {1, 2}, {2, 0}};
            for (auto &e : edges) {
                put32(b, 0);
                put32(b, e[0]);
                put32(b, e[1]);
                put32(b, 0);
                put32(b, 1);
            }
        } else {
            put32(b, 0);
        }
    }
    return b;
}

// A 2 x 1 map: 2 tiles, 1 block, both cells using it.
inline std::vector<uint8_t> tinyGmf() {
    std::vector<uint8_t> b;
    auto put16 = [&](uint16_t v) {
        b.push_back(uint8_t(v));
        b.push_back(uint8_t(v >> 8));
    };
    put16(2);
    put16(2);
    put16(1);
    put16(2);
    put16(1);
    for (int i = 0; i < 2; ++i) { // type 21, links: 18 empty slots, then four edges
        put16(21);
        put16(148);
        put16(0);
        for (int s = 0; s < 18; ++s) {
            b.push_back(2);
            b.insert(b.end(), 5, 0xff);
        }
        for (int e = 0; e < 4; ++e) { // layer 0 at level 0x80 (the second tile's west edge 0x200), no second segment
            const uint8_t seg[5] = {0, uint8_t(i == 1 && e == 3 ? 0 : 0x80), uint8_t(i == 1 && e == 3 ? 2 : 0), 0, 0};
            b.insert(b.end(), seg, seg + 5);
            b.insert(b.end(), 5, 0xff);
        }
        if (i == 0) { // the first tile's layer 0 also joins layer 1
            const size_t slot = b.size() - 40 - 18 * 6;
            const uint8_t link[6] = {1, 1, 0x80, 0, 0, 0};
            std::copy(link, link + 6, b.begin() + long(slot));
        }
    }
    for (uint32_t i = 0; i < 2; ++i) { // type 20: number, 0, model, flags, u16, five 8 x 8 grids, node rows
        put16(20);
        put16(18 + 320 + 8);
        put16(0);
        put32(b, i);
        put32(b, 0);
        put32(b, 6 + i);
        put32(b, 0x18000 + 0x4000 * i);
        put16(0);
        for (int c = 0; c < 320; ++c)
            b.push_back(uint8_t(c >= 64 ? 0 : c == 0 ? 2 : 11));
        for (int row = 0; row < 8; ++row) // one walkable layer, the node at column 2, row 3 closed
            b.push_back(uint8_t(row == 3 ? 0xdf : 0xff));
    }
    put16(19);
    put16(22);
    put16(0); // block: 6 bytes, then four tile numbers
    for (int i = 0; i < 6; ++i)
        b.push_back(0);
    for (uint32_t t : {0u, 1u, 1u, 0u})
        put32(b, t);
    put32(b, 3);
    put32(b, 0x00a1b277);
    put32(b, 0xffffffffu);
    put32(b, 0xffffffffu);                      // lists
    for (uint32_t cell = 0; cell < 2; ++cell) { // grid
        put16(0);
        put16(50);
        put16(0);
        put32(b, cell * 2); // one object, then none
    }
    // The colour table: magenta, then one colour (B, G, R), then the end.
    const uint8_t palette[8] = {0xff, 0x00, 0xff, 0x00, 0xf9, 0xc6, 0x42, 0x00};
    b.insert(b.end(), palette, palette + 8);
    b.insert(b.end(), 1024 - 8, 0);
    return b;
}

// A string table's bytes: u32 count, then u32 id and UTF-16LE text each.
inline std::vector<uint8_t> makeTable(const std::vector<std::pair<uint32_t, std::string>> &strings) {
    std::vector<uint8_t> b;
    auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            b.push_back(uint8_t(v >> (8 * i)));
    };
    u32(uint32_t(strings.size()));
    for (const auto &[id, text] : strings) {
        u32(id);
        for (char c : text)
            b.push_back(uint8_t(c)), b.push_back(0);
        b.push_back(0), b.push_back(0);
    }
    return b;
}

} // namespace reluva::newworlds::testing
