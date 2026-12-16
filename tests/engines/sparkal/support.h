// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the Sparkal engine's tests share: SimCity 2000 cities, Maxis
// model and texture files, bitmap fonts, SCURK's tile set and the
// program its palette is in, and MIFF scenarios and cars, built in the
// tests, laid out as the game's files are.

#pragma once

#include "common/bytes.h"
#include "engines/sparkal/formats/max.h"
#include "engines/sparkal/formats/sc2.h"
#include "engines/sparkal/formats/textures.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace reluva::sparkal::testdata {

inline constexpr size_t kTiles = size_t(kCityTiles) * kCityTiles;

/**
 * Packed as the game's files are: a run of repeats where a byte repeats,
 * literal bytes between, neither longer than its count can say.
 */
inline std::vector<uint8_t> pack(const std::vector<uint8_t> &in) {
    std::vector<uint8_t> out;
    size_t i = 0;
    while (i < in.size()) {
        size_t run = 1;
        while (i + run < in.size() && in[i + run] == in[i] && run < 128)
            run++;
        if (run >= 2) {
            out.push_back(uint8_t(run + 127));
            out.push_back(in[i]);
            i += run;
            continue;
        }
        size_t lit = 1;
        while (i + lit < in.size() && lit < 127 && !(i + lit + 1 < in.size() && in[i + lit] == in[i + lit + 1]))
            lit++;
        out.push_back(uint8_t(lit));
        out.insert(out.end(), in.begin() + std::ptrdiff_t(i), in.begin() + std::ptrdiff_t(i + lit));
        i += lit;
    }
    return out;
}

/** A chunk of a city built in a test: its id, and its bytes as stored. */
struct Chunk {
    std::string id;
    std::vector<uint8_t> data;
};

/** A `.sc2` file of `chunks`. */
inline std::vector<uint8_t> file(const std::vector<Chunk> &chunks) {
    std::vector<uint8_t> out = {'F', 'O', 'R', 'M', 0, 0, 0, 0, 'S', 'C', 'D', 'H'};
    for (const Chunk &c : chunks) {
        out.insert(out.end(), c.id.begin(), c.id.end());
        const size_t at = out.size();
        out.resize(at + 4);
        writeBE32(out.data() + at, uint32_t(c.data.size()));
        out.insert(out.end(), c.data.begin(), c.data.end());
    }
    writeBE32(out.data() + 4, uint32_t(out.size() - 8));
    return out;
}

/**
 * A city of the chunks the reader needs, called `name`: ground at 4 but a
 * hill at row 3, column 5 (12), a lake at 7, 9, a building at 1, 2
 * (0x1d), and two labels, "Mayor" and "streets start".
 */
inline std::vector<Chunk> city(const std::string &name) {
    std::vector<uint8_t> cnam(32, 0);
    cnam[0] = 31;
    std::memcpy(cnam.data() + 1, name.data(), std::min<size_t>(name.size(), 30));
    std::vector<uint8_t> altm(kTiles * 2, 0);
    for (size_t i = 0; i < kTiles; i++)
        altm[i * 2 + 1] = 4 | 0x40; // bit 6 isn't the altitude's
    altm[(size_t(3) * kCityTiles + 5) * 2 + 1] = 12;
    std::vector<uint8_t> ter(kTiles, 0);
    ter[size_t(7) * kCityTiles + 9] = 0x10;
    std::vector<uint8_t> bld(kTiles, 0);
    bld[size_t(1) * kCityTiles + 2] = 0x1d;
    std::vector<uint8_t> labels(256 * 25, 0);
    labels[0] = 5;
    std::memcpy(labels.data() + 1, "Mayor", 5);
    labels[25] = 13;
    std::memcpy(labels.data() + 26, "streets start", 13);
    return {{"CNAM", cnam},
            {"ALTM", altm},
            {"XTER", pack(ter)},
            {"XBLD", pack(bld)},
            {"XZON", pack(std::vector<uint8_t>(kTiles, 0))},
            {"XLAB", pack(labels)}};
}

/** A face of a model built in a test. */
struct Face {
    uint8_t type;
    uint8_t colour;
    std::vector<uint16_t> points;
};

/** A model built in a test: its points (the first one no face uses) and faces. */
struct Model {
    std::string name;
    uint32_t id;
    std::vector<MaxPoint> points;
    std::vector<Face> faces;
};

/**
 * A `.MAX` file of `models`, called `name`, its palette colour i
 * (i, 255 - i, 128) but 1 red and 2 blue.
 */
inline std::vector<uint8_t> modelFile(const std::string &name, const std::vector<Model> &models) {
    auto u32 = [](std::vector<uint8_t> &out, uint32_t v) {
        const size_t at = out.size();
        out.resize(at + 4);
        writeLE32(out.data() + at, v);
    };
    auto u16 = [](std::vector<uint8_t> &out, uint16_t v) {
        out.push_back(uint8_t(v));
        out.push_back(uint8_t(v >> 8));
    };
    auto name17 = [](std::vector<uint8_t> &out, const std::string &n) {
        std::string padded = n.substr(0, 16);
        padded.resize(17, '\0');
        out.insert(out.end(), padded.begin(), padded.end());
    };
    std::vector<std::vector<uint8_t>> objects;
    for (const Model &m : models) {
        std::vector<uint8_t> o = {'O', 'B', 'J', 'X', 0, 0, 0, 0};
        u16(o, uint16_t(m.points.size()));
        u16(o, uint16_t(m.faces.size()));
        u32(o, 0);
        u32(o, 64 << 16); // the radius
        u32(o, 0);
        std::string label = "obj " + m.name;
        label.resize(88, '\0');
        o.insert(o.end(), label.begin(), label.end());
        o.resize(o.size() + 8, 0);
        u32(o, m.id);
        for (const MaxPoint &p : m.points) {
            u32(o, uint32_t(p.x));
            u32(o, uint32_t(p.y));
            u32(o, uint32_t(p.z));
        }
        for (const Face &f : m.faces) {
            std::vector<uint8_t> face = {'F', 'A', 'C', 'E'};
            u32(face, uint32_t(21 + 10 * f.points.size()));
            u16(face, uint16_t(f.points.size()));
            u16(face, 0x2002);
            u16(face, 0);
            u32(face, 48);
            face.push_back(f.type);
            face.push_back(f.colour);
            face.push_back(0);
            for (uint16_t p : f.points)
                u16(face, p);
            for (size_t i = 0; i < f.points.size(); i++) {
                u32(face, uint32_t(i) << 16);
                u32(face, uint32_t(i) << 15);
            }
            o.insert(o.end(), face.begin(), face.end());
        }
        writeLE32(o.data() + 4, uint32_t(o.size() - 12));
        objects.push_back(std::move(o));
    }

    constexpr uint32_t kCmap = 28;
    constexpr uint32_t kGeom = kCmap + 33 + 768;
    std::vector<uint8_t> out = {'D', 'I', 'R', 'C', 0, 0, 0, 0};
    u32(out, 2);
    out.insert(out.end(), {'C', 'M', 'A', 'P'});
    u32(out, kCmap);
    out.insert(out.end(), {'G', 'E', 'O', 'M'});
    u32(out, kGeom);
    out.insert(out.end(), {'C', 'M', 'A', 'P'});
    u32(out, kGeom - kCmap);
    u32(out, 1);
    name17(out, "CMAP");
    u32(out, kCmap + 33);
    for (int i = 0; i < 256; i++) {
        const Color c = i == 1   ? Color{255, 0, 0}
                        : i == 2 ? Color{0, 0, 255}
                                 : Color{uint8_t(i), uint8_t(255 - i), 128};
        out.insert(out.end(), {c.r, c.g, c.b});
    }
    const uint32_t entries = uint32_t(models.size() + 1);
    const uint32_t table = kGeom + 24;
    const uint32_t ids = table + 53 * entries;
    uint32_t at = ids + 36 * uint32_t(models.size());
    out.insert(out.end(), {'G', 'E', 'O', 'M'});
    u32(out, 0);
    u32(out, entries);
    u32(out, uint32_t(models.size()));
    u32(out, table);
    u32(out, ids);
    auto counts = [&](std::vector<uint8_t> &e, uint32_t address, uint32_t count, const Model *m) {
        size_t used = 0;
        size_t faces = 0;
        size_t points = 0;
        for (const Model &each : models)
            if (!m || &each == m) {
                for (const Face &f : each.faces)
                    used += f.points.size();
                faces += each.faces.size();
                points += each.points.size();
            }
        for (uint32_t v : {address, count, 0u, uint32_t(used), 0u, 0u, uint32_t(faces), uint32_t(points), 0u})
            u32(e, v);
    };
    name17(out, name);
    counts(out, at, uint32_t(models.size()), nullptr);
    std::vector<uint8_t> byId;
    for (size_t i = 0; i < models.size(); i++) {
        name17(out, models[i].name);
        counts(out, at, 1, &models[i]);
        u32(byId, models[i].id);
        std::vector<uint8_t> rest;
        counts(rest, at, 1, &models[i]);
        byId.insert(byId.end(), rest.begin(), rest.begin() + 4);
        byId.insert(byId.end(), rest.begin() + 8, rest.end());
        at += uint32_t(objects[i].size());
    }
    out.insert(out.end(), byId.begin(), byId.end());
    for (const std::vector<uint8_t> &o : objects)
        out.insert(out.end(), o.begin(), o.end());
    writeLE32(out.data() + 4, uint32_t(out.size()));
    writeLE32(out.data() + kGeom + 4, uint32_t(out.size() - kGeom));
    return out;
}

/**
 * Two models: a pyramid (id 7), its four sides flat red (colour 1) on a
 * textured base; and a square (id 9) with texture 3. 16.16, as the points
 * are.
 */
inline std::vector<Model> models() {
    constexpr int32_t kHalf = 32 << 16;
    Model pyramid{
        "PYRAMID",
        7,
        {{0, 0, 0}, {-kHalf, 0, -kHalf}, {kHalf, 0, -kHalf}, {kHalf, 0, kHalf}, {-kHalf, 0, kHalf}, {0, 2 * kHalf, 0}},
        {}};
    for (uint16_t i = 1; i <= 4; i++)
        pyramid.faces.push_back({15, 1, {i, uint16_t(i % 4 + 1), 5}});
    pyramid.faces.push_back({13, 3, {4, 3, 2, 1}});
    Model square{"SQUARE",
                 9,
                 {{0, 0, 0}, {-kHalf, 0, -kHalf}, {kHalf, 0, -kHalf}, {kHalf, 0, kHalf}, {-kHalf, 0, kHalf}},
                 {{13, 3, {1, 2, 3, 4}}}};
    return {pyramid, square};
}

/**
 * A texture file of `pictures`, each row where the row before it ends
 * unless `reversed`, which stores the rows bottom first and points each
 * offset at its own.
 */
inline std::vector<uint8_t> textureFile(const std::vector<Texture> &pictures, bool reversed = false) {
    std::vector<uint8_t> out(16, 0);
    auto u32 = [&](uint32_t v) {
        const size_t at = out.size();
        out.resize(at + 4);
        writeLE32(out.data() + at, v);
    };
    writeLE32(out.data() + 8, uint32_t(pictures.size()));
    writeLE32(out.data() + 12, uint32_t(pictures.size()));
    for (const Texture &t : pictures) {
        u32(uint32_t(t.width));
        u32(uint32_t(t.height));
        u32(0xdeadbeef); // left as it was in memory, as the game's are
    }
    for (const Texture &t : pictures) {
        u32(uint32_t(t.width));
        u32(uint32_t(t.height));
        u32(0);
        for (int y = 0; y < t.height; y++)
            u32(uint32_t((reversed ? t.height - 1 - y : y) * t.width));
        for (int y = 0; y < t.height; y++) {
            const int row = reversed ? t.height - 1 - y : y;
            out.insert(out.end(), t.pixels.begin() + std::ptrdiff_t(row * t.width),
                       t.pixels.begin() + std::ptrdiff_t((row + 1) * t.width));
        }
    }
    writeLE32(out.data(), uint32_t(out.size()));
    return out;
}

/** A picture of w by h, its pixel at x, y `x + y * 16 + first`. */
inline Texture picture(int w, int h, int first = 0) {
    Texture t{w, h, {}};
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            t.pixels.push_back(uint8_t(x + y * 16 + first));
    return t;
}

/** A Windows bitmap of w by h, 8 bits a pixel, its colour i grey i, its pixel at x, y `x * 8 + y * 32`. */
inline std::vector<uint8_t> windowsBitmap(int w, int h) {
    const int stride = (w + 3) / 4 * 4;
    std::vector<uint8_t> out(54 + 1024 + size_t(stride) * size_t(h), 0);
    out[0] = 'B';
    out[1] = 'M';
    writeLE32(out.data() + 2, uint32_t(out.size()));
    writeLE32(out.data() + 10, 54 + 1024);
    writeLE32(out.data() + 14, 40);
    writeLE32(out.data() + 18, uint32_t(w));
    writeLE32(out.data() + 22, uint32_t(h)); // bottom row first
    writeLE16(out.data() + 26, 1);
    writeLE16(out.data() + 28, 8);
    writeLE32(out.data() + 46, 256);
    for (int i = 0; i < 256; i++)
        std::memset(out.data() + 54 + i * 4, i, 3);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            out[54 + 1024 + size_t(h - 1 - y) * size_t(stride) + size_t(x)] = uint8_t(x * 8 + y * 32);
    return out;
}

/**
 * A font's `.DEF`: A, B and C, each 4 wide and 7 tall side by side in
 * `bitmap` (windowsBitmap(12, 7) is one), written as the game's are, with
 * Windows's line ends.
 */
inline std::string fontDef(const std::string &bitmap) {
    return "[Header]\r\nName              = TestSans\r\nPitch             = 1\r\nDetailCount       = 1\r\n\r\n"
           "[Detail 1]\r\nHeight=8\r\nLanguage=1\r\nCharacterSet=1\r\nStartCharacter=65\r\n"
           "CharacterCount=3\r\nFontImageFileName=" +
           bitmap + "\r\nRectChars=0,0,4,7,   4,0,8,7,  8,0,12,7,\r\n\r\n";
}

/** A tile for tileSet: its number, the size its entry gives, and its rows of pixels, 0 see-through. */
struct TestTile {
    uint16_t id = 0;
    int width = 0;
    int height = 0;
    std::vector<std::vector<uint8_t>> rows;
    /** Its end mark the last run of its last row, as some of the game's are, not a row of its own. */
    bool endInRow = false;
};

/**
 * A tile set of `tiles`, each row packed as SCURK's are: runs of
 * see-through pixels skipped, runs of others given, an empty row a run
 * of nothing.
 */
inline std::vector<uint8_t> tileSet(const std::vector<TestTile> &tiles) {
    std::vector<uint8_t> out(2 + tiles.size() * 14, 0);
    writeLE16(out.data(), uint16_t(tiles.size()));
    for (size_t i = 0; i < tiles.size(); i++) {
        const TestTile &t = tiles[i];
        uint8_t *entry = out.data() + 2 + i * 10;
        writeLE16(entry, t.id);
        writeLE32(entry + 2, 0xdeadbeef); // as the game's, whatever was in memory
        writeLE16(entry + 6, uint16_t(t.height));
        writeLE16(entry + 8, uint16_t(t.width));
        std::vector<uint8_t> data;
        for (size_t y = 0; y < t.rows.size(); y++) {
            const std::vector<uint8_t> &row = t.rows[y];
            std::vector<uint8_t> runs;
            size_t x = 0;
            while (x < row.size()) {
                size_t end = x;
                const bool clear = row[x] == 0;
                while (end < row.size() && (row[end] == 0) == clear)
                    end++;
                if (clear && end == row.size())
                    break;
                runs.push_back(uint8_t(end - x));
                runs.push_back(clear ? 3 : 4);
                if (!clear) {
                    runs.insert(runs.end(), row.begin() + std::ptrdiff_t(x), row.begin() + std::ptrdiff_t(end));
                    if ((end - x) % 2)
                        runs.push_back(0);
                }
                x = end;
            }
            if (runs.empty())
                runs = {0, 0};
            const bool last = y + 1 == t.rows.size();
            if (last && t.endInRow)
                runs.insert(runs.end(), {0, 2});
            data.push_back(uint8_t(runs.size()));
            data.push_back(1);
            data.insert(data.end(), runs.begin(), runs.end());
        }
        if (!t.endInRow)
            data.insert(data.end(), {0, 2});
        writeLE32(out.data() + 2 + tiles.size() * 10 + i * 4, uint32_t(data.size()));
        out.insert(out.end(), data.begin(), data.end());
    }
    return out;
}

/**
 * A program with two bitmaps, 124 of 2 colours and 125 of 256, its colour
 * i red i, green 255 - i, blue i / 2, as WinSCURK.EXE holds the tiles'
 * palette.
 */
inline std::vector<uint8_t> scurkProgram() {
    std::vector<uint8_t> f(0x800, 0);
    f[0] = 'M';
    f[1] = 'Z';
    writeLE32(f.data() + 0x3c, 0x80);
    writeLE32(f.data() + 0x80, 0x00004550);
    writeLE16(f.data() + 0x84, 0x14c);
    writeLE16(f.data() + 0x86, 1);   // a section
    writeLE16(f.data() + 0x94, 224); // the optional header's size
    const size_t opt = 0x98;
    writeLE16(f.data() + opt, 0x10b);
    writeLE32(f.data() + opt + 32, 0x1000);
    writeLE32(f.data() + opt + 36, 0x200);
    writeLE32(f.data() + opt + 56, 0x2000);
    writeLE32(f.data() + opt + 60, 0x200);
    writeLE32(f.data() + opt + 92, 16);
    writeLE32(f.data() + opt + 96 + 2 * 8, 0x1000); // the resources
    writeLE32(f.data() + opt + 96 + 2 * 8 + 4, 0x400);
    const size_t sec = opt + 224;
    std::memcpy(f.data() + sec, ".rsrc", 5);
    writeLE32(f.data() + sec + 8, 0x600);
    writeLE32(f.data() + sec + 12, 0x1000);
    writeLE32(f.data() + sec + 16, 0x600);
    writeLE32(f.data() + sec + 20, 0x200);
    // Type 2, then names 124 and 125, each one language.
    uint8_t *r = f.data() + 0x200;
    writeLE16(r + 14, 1);
    writeLE32(r + 16, 2);
    writeLE32(r + 20, 0x80000000 | 0x18);
    writeLE16(r + 0x18 + 14, 2);
    writeLE32(r + 0x18 + 16, 124);
    writeLE32(r + 0x18 + 20, 0x80000000 | 0x38);
    writeLE32(r + 0x18 + 24, 125);
    writeLE32(r + 0x18 + 28, 0x80000000 | 0x50);
    for (const size_t dir : {0x38, 0x50}) {
        writeLE16(r + dir + 14, 1);
        writeLE32(r + dir + 16, 1033);
        writeLE32(r + dir + 20, uint32_t(dir == 0x38 ? 0x68 : 0x78));
    }
    writeLE32(r + 0x68, 0x1080); // bitmap 124: a header and 2 colours
    writeLE32(r + 0x68 + 4, 48);
    writeLE32(r + 0x78, 0x1100); // bitmap 125: a header and 256
    writeLE32(r + 0x78 + 4, 40 + 1024);
    for (const size_t at : {0x80, 0x100}) {
        writeLE32(r + at, 40);
        writeLE32(r + at + 4, 1);
        writeLE32(r + at + 8, 1);
        writeLE16(r + at + 12, 1);
        writeLE16(r + at + 14, at == 0x80 ? 1 : 8);
    }
    for (int i = 0; i < 256; i++) {
        uint8_t *c = r + 0x100 + 40 + i * 4;
        c[0] = uint8_t(i / 2); // blue, green, red
        c[1] = uint8_t(255 - i);
        c[2] = uint8_t(i);
    }
    return f;
}

/** A chunk for miffFile: its tag as the program spells it, and its data. */
using TestChunk = std::pair<std::string, std::vector<uint8_t>>;

/** A MIFF file of `family` and `kind` (four letters each), its chunks in order. */
inline std::vector<uint8_t> miffFile(const std::string &family, const std::string &kind,
                                     const std::vector<TestChunk> &chunks) {
    // Each tag held the other way round, as the program writes them.
    auto tag = [](std::vector<uint8_t> &out, const std::string &t) { out.insert(out.end(), t.rbegin(), t.rend()); };
    std::vector<uint8_t> out = {'M', 'I', 'F', 'F', 2, 0, 0, 0};
    tag(out, family);
    tag(out, kind);
    out.resize(out.size() + 12, 0);
    writeLE32(out.data() + 16, 100);
    writeLE32(out.data() + 24, 1);
    for (const auto &[t, data] : chunks) {
        tag(out, t);
        const size_t at = out.size();
        out.resize(at + 4);
        writeLE32(out.data() + at, uint32_t(data.size() + 8));
        out.insert(out.end(), data.begin(), data.end());
    }
    writeLE32(out.data() + 20, uint32_t(out.size()));
    return out;
}

/** A chunk's data: a number, or a text with its 0. */
///@{
inline std::vector<uint8_t> miffNumber(int32_t v) {
    std::vector<uint8_t> out(4);
    writeLE32(out.data(), uint32_t(v));
    return out;
}
inline std::vector<uint8_t> miffText(const std::string &s) {
    std::vector<uint8_t> out(s.begin(), s.end());
    out.push_back(0);
    return out;
}
///@}

/** An event's chunk: `fields` must be as many as its kind has, then its texts, and the 4 bytes the game leaves. */
inline std::vector<uint8_t> miffEvent(int32_t number, int32_t kind, const std::vector<int32_t> &fields,
                                      const std::string &message, const std::string &label, const std::string &sound) {
    std::vector<uint8_t> out = miffNumber(number);
    auto add = [&](const std::vector<uint8_t> &b) { out.insert(out.end(), b.begin(), b.end()); };
    add(miffNumber(kind));
    for (int32_t f : fields)
        add(miffNumber(f));
    add(miffNumber(int32_t(message.size() + label.size() + 2)));
    add(miffText(message));
    add(miffText(label));
    add(miffText(sound));
    out.insert(out.end(), 4, 0xcd);
    return out;
}

/**
 * A scenario in Tutorial.sc2: its start at 5,7, two checkpoints, an
 * event of kind 1 covering 2,3 to 6,9 (given corner last first), a bonus
 * of kind 0, and Windows-1252 in its text.
 */
inline std::vector<uint8_t> scenarioFile() {
    return miffFile("SCED", "STSC",
                    {{"CITY", miffText("Tutorial.sc2")},
                     {"NAME", miffText("01 Test Drive")},
                     {"TIME", miffNumber(110)},
                     {"LOCX", miffNumber(5)},
                     {"LOCY", miffNumber(7)},
                     {"LAPS", miffNumber(2)},
                     {"ITXT", miffText("Don\x92t crash.")},
                     {"WTXT", {0}},
                     {"#EVS", miffNumber(2)},
                     {"EVNT", miffEvent(1, 1, {0, 0, 5, 1, 6, 9, 2, 3, 1}, "\\c*** Welcome ***", "", "radar2.wav")},
                     {"EVNT", miffEvent(2, 0, {0, 500, 2, 1, 2, 0}, "", "500 Bonus", "rcr-140.wav")},
                     {"#CHK", miffNumber(2)},
                     {"CHCK", miffNumber(5 | 7 << 16)},
                     {"CHCK", miffNumber(10 | 20 << 16)}});
}

/** A car with plate 1ABC234, worth $5110, two weapons on its frame. */
inline std::vector<uint8_t> carFile() {
    const std::vector<uint8_t> id(24, 7);
    return miffFile("STSC", "SCAR",
                    {{"CAR ", miffNumber(0)},
                     {"LCNP", miffText("1ABC234")},
                     {"VALC", miffNumber(5110)},
                     {"MILE", miffNumber(12)},
                     {"F_ID", id},
                     {"F_#M", miffNumber(2)},
                     {"F_MI", miffNumber(0)},
                     {"W_ID", id},
                     {"F_MI", miffNumber(1)},
                     {"W_ID", id},
                     {"MAXG", miffNumber(500)},
                     {"GAS ", miffNumber(250)},
                     {"DONE", miffNumber(0)}});
}

} // namespace reluva::sparkal::testdata
