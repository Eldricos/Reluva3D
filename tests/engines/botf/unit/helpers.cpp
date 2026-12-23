// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "tests/engines/botf/unit/helpers.h"

#include "image/image.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <tuple>

namespace reluva::botf::test {

void put16(Bytes &b, uint32_t v) {
    b.push_back(uint8_t(v));
    b.push_back(uint8_t(v >> 8));
}

void put32(Bytes &b, uint32_t v) {
    put16(b, v & 0xffff);
    put16(b, v >> 16);
}

void set32(Bytes &b, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        b[at + size_t(i)] = uint8_t(v >> (8 * i));
}

void writeFile(const std::filesystem::path &p, const Bytes &b) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary);
    out.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
}

void putName(Bytes &b, const std::string &name) {
    std::string n = name;
    n.resize(13, '\0');
    b.insert(b.end(), n.begin(), n.end());
}

void putWidget(Bytes &b, uint32_t type, uint32_t id, uint32_t x, uint32_t y, uint32_t w, uint32_t h,
               const std::string &bg) {
    put32(b, type);
    put32(b, id);
    put32(b, x);
    put32(b, y);
    put32(b, w);
    put32(b, h);
    putName(b, bg);
}

void putWindowCounts(Bytes &b, const std::vector<std::pair<uint32_t, uint32_t>> &byType) {
    uint32_t total = 0;
    for (auto [t, n] : byType)
        total += n;
    put32(b, total);
    for (uint32_t t = 1; t <= 15; ++t) {
        uint32_t n = 0;
        for (auto [tt, nn] : byType)
            if (tt == t)
                n = nn;
        put32(b, n);
    }
}

void putFont(Bytes &b, uint8_t r, uint8_t g, uint8_t bl, const std::string &file) {
    b.push_back(r);
    b.push_back(bl); // stored red, blue, green
    b.push_back(g);
    for (int i = 0; i < 7; ++i)
        put32(b, 0);
    put32(b, 1);
    putName(b, file);
}

Bytes makeLexicon(const std::vector<std::string> &words) {
    // The strings, then the table: a u32, a u16 count, offset and length each.
    Bytes f(4, 0);
    std::vector<uint32_t> offsets;
    for (const std::string &w : words) {
        offsets.push_back(uint32_t(f.size()));
        f.insert(f.end(), w.begin(), w.end());
        f.push_back(0);
    }
    const uint32_t table = uint32_t(f.size());
    f[0] = uint8_t(table);
    f[1] = uint8_t(table >> 8);
    f[2] = uint8_t(table >> 16);
    put32(f, 0);
    f.push_back(uint8_t(words.size()));
    f.push_back(uint8_t(words.size() >> 8));
    for (size_t i = 0; i < words.size(); ++i) {
        put32(f, offsets[i]);
        put32(f, uint32_t(words[i].size() + 1));
    }
    return f;
}

Bytes makeAnimation(int w, int h, const std::vector<uint16_t> &frames, bool alpha) {
    const int across = 2;
    const int sheetW = w * across;
    const int sheetH = h * int((frames.size() + 1) / 2);
    Bytes a;
    // Height first, then width.
    for (const int v : {h, w, int(frames.size()), int(frames.size()), sheetW, sheetH})
        put16(a, uint32_t(v));
    put32(a, uint32_t(18 + sheetW * sheetH * 2));
    for (const uint8_t b : {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0})
        a.push_back(b);
    put16(a, uint32_t(sheetW));
    put16(a, uint32_t(sheetH));
    a.push_back(16);
    a.push_back(alpha ? 1 : 0);
    // Bottom-up, as the game's are.
    for (int y = sheetH - 1; y >= 0; --y)
        for (int x = 0; x < sheetW; ++x) {
            const size_t f = size_t(y / h * across + x / w);
            put16(a, f < frames.size() ? frames[f] : 0);
        }
    return a;
}

Bytes makeFont(int lineHeight, int rowsToDraw) {
    const int rows[5] = {10, 26, 26, 32, 26};
    std::vector<uint16_t> advances;
    int sheetW = 0;
    for (int r = 0, i = 0; r < 5; ++r) {
        int x = 1;
        for (int k = 0; k < rows[r]; ++k, ++i) {
            const int cell = 2 + i % 4 + (r > 0 && k == 0 ? 1 : 0);
            advances.push_back(uint16_t(2 + i % 4 + 1));
            x += cell + 1;
        }
        sheetW = std::max(sheetW, x);
    }
    const int sheetH = 5 * lineHeight + 1;
    std::vector<uint16_t> px(size_t(sheetW) * sheetH, 0); // top row first
    auto at = [&](int x, int y) -> uint16_t & { return px[size_t(y) * sheetW + x]; };
    const uint16_t frame = 0x03f1;
    for (int r = 0, i = 0; r < 5; ++r) {
        for (int x = 0; x < sheetW; ++x)
            at(x, r * lineHeight) = at(x, (r + 1) * lineHeight) = frame;
        int x = 1;
        for (int k = 0; k < rows[r]; ++k, ++i) {
            const int cell = 2 + i % 4 + (r > 0 && k == 0 ? 1 : 0);
            for (int y = r * lineHeight; y <= (r + 1) * lineHeight; ++y)
                at(x - 1, y) = at(x + cell, y) = frame;
            if (r < rowsToDraw)
                for (int y = r * lineHeight + 1; y < (r + 1) * lineHeight; ++y)
                    for (int cx = 0; cx < cell; ++cx)
                        if (!(cx == 0 && y == r * lineHeight + 1))
                            at(x + cx, y) = uint16_t(0x0400 + i);
            x += cell + 1;
        }
    }
    if (rowsToDraw < 5) // a full-height frame-coloured column splits a cell
        for (int y = 4 * lineHeight + 1; y < 5 * lineHeight; ++y)
            at(2, y) = frame;
    Bytes f(260, 0);
    f[0] = uint8_t(lineHeight);
    f[1] = 1;
    f[2] = 4;
    f[3] = 1;
    set32(f, 4, 10 | 120u << 16);
    set32(f, 8, uint32_t(sheetW) | uint32_t(sheetH) << 16);
    set32(f, 12, uint32_t(px.size() * 2));
    f[16] = 1;
    f[17] = 6;
    f[18] = 86;
    for (int i = 0; i < 120; ++i) {
        f[20 + 2 * size_t(i)] = uint8_t(advances[size_t(i)]);
        f[21 + 2 * size_t(i)] = uint8_t(advances[size_t(i)] >> 8);
    }
    Bytes tga = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    put16(tga, uint32_t(sheetW));
    put16(tga, uint32_t(sheetH));
    tga.push_back(16);
    tga.push_back(1); // rows from the bottom up
    for (int y = sheetH - 1; y >= 0; --y)
        for (int x = 0; x < sheetW; ++x)
            put16(tga, at(x, y));
    f.insert(f.end(), tga.begin(), tga.end());
    return f;
}

std::vector<std::string> MemoryArchive::list() const {
    std::vector<std::string> names;
    for (const auto &[n, d] : files)
        names.push_back(n);
    return names;
}

Error MemoryArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    auto it = files.find(std::string(name));
    if (it == files.end())
        return Error::fail("missing");
    out = it->second;
    return Error::success();
}

Bytes lzssLiterals(const Bytes &raw) {
    Bytes f;
    for (size_t i = 0; i < raw.size(); i += 8) {
        const size_t n = std::min<size_t>(8, raw.size() - i);
        f.push_back(uint8_t((1u << n) - 1));
        f.insert(f.end(), raw.begin() + std::ptrdiff_t(i), raw.begin() + std::ptrdiff_t(i + n));
    }
    return f;
}

Bytes makeLzssArchive(const std::string &name, const std::vector<std::pair<std::string, Bytes>> &files,
                      const std::set<std::string> &stored) {
    Bytes f(24, 0);
    std::copy(name.begin(), name.begin() + std::min<size_t>(name.size(), 15), f.begin());
    std::vector<std::pair<uint32_t, uint32_t>> placed; // offset, packed size
    for (const auto &[file, raw] : files) {
        const size_t at = f.size();
        const Bytes packed = stored.count(file) ? raw : lzssLiterals(raw);
        f.insert(f.end(), packed.begin(), packed.end());
        placed.emplace_back(uint32_t(at), uint32_t(f.size() - at));
    }
    set32(f, 16, uint32_t(f.size()));
    set32(f, 20, uint32_t(files.size()));
    for (size_t i = 0; i < files.size(); ++i) {
        Bytes e(16, 0);
        std::copy(files[i].first.begin(), files[i].first.end(), e.begin());
        put32(e, placed[i].first);
        put32(e, uint32_t(i));
        put32(e, uint32_t(files[i].second.size()));
        put32(e, placed[i].second);
        put32(e, 1);
        put32(e, 0);
        f.insert(f.end(), e.begin(), e.end());
    }
    return f;
}

Bytes makeSave(const std::string &name, const std::string &description, uint32_t turn, uint8_t empire) {
    // gameInfo: a file name, the description at 0x0D, the turn at 0x40, the
    // player's empire at 0x252.
    Bytes info(0x2C0, 0);
    std::copy(description.begin(), description.end(), info.begin() + 0x0D);
    set32(info, 0x40, turn);
    info[0x252] = empire;
    return makeLzssArchive(name, {{"gameInfo", info}});
}

// Laid out as docs/engines/botf/formats/sav.md says.
std::vector<std::pair<std::string, Bytes>> galaxyFiles(int16_t systems, bool withQueue, uint8_t holder) {
    auto put16At = [](Bytes &b, size_t at, uint16_t v) {
        b[at] = uint8_t(v);
        b[at + 1] = uint8_t(v >> 8);
    };
    Bytes info(48, 0);
    set32(info, 0x08, 1);
    put16At(info, 0x0C, uint16_t(systems));
    put16At(info, 0x0E, 1);
    put16At(info, 0x14, 6);
    Bytes sectors;
    for (uint32_t i = 0; i < 6; ++i) {
        Bytes e(104, 0);
        set32(e, 0, i / 3);
        set32(e, 4, i % 3);
        put16At(e, 8, 0xFFFF);
        put16At(e, 10, i == 4 ? 0 : 0xFFFF);
        put16At(e, 12, i == 1 ? 0 : 0xFFFF);
        put16At(e, 14, i == 1 ? 0x10 : 0);
        set32(e, 40, i < 3 ? 0x10 : 0);
        sectors.insert(sectors.end(), e.begin(), e.end());
    }
    Bytes system(0x328, 0);
    set32(system, 4, 2);
    const std::string name = "Romulus";
    const std::string star = "s-r-";
    std::copy(name.begin(), name.end(), system.begin() + 0x08);
    system[0x31] = 4;
    std::copy(star.begin(), star.end(), system.begin() + 0x32);
    set32(system, 0x40, 355);
    put16At(system, 0x44, 4);
    set32(system, 0x4C, holder);
    put16At(system, 0x6A, 1);
    put16At(system, 0x6E, 3);
    for (uint32_t i = 0; i < 5; ++i)
        set32(system, 0x54 + 4 * i, 10 * (i + 1));
    set32(system, 0x80, 1);
    put16At(system, 0x88, 154);
    put16At(system, 0x90, 30);
    set32(system, 0xBC, 3350);
    set32(system, 0x78, 7);
    set32(system, 0x7C, 2);
    system[0x308] = 1; // one trade route coming in
    // What the last turn worked out: Sol's.
    set32(system, 0x2AC, 357);
    set32(system, 0x2C4, 234);
    put16At(system, 0x2B6, 265);
    put16At(system, 0x2B8, 55);
    set32(system, 0x2D8, 32);
    set32(system, 0x2C8, 34);
    set32(system, 0x2BC, 76);
    set32(system, 0x2DC, 100);
    // Its main lines' buildings: Type 1 farms (Xerxes'), and none in the rest.
    put16At(system, 0x2F8, 144);
    for (size_t line = 1; line < 5; ++line)
        put16At(system, 0x2F8 + 2 * line, 0x7FFF);
    Bytes planet(76, 0);
    const std::string pname = "Romulus II\n";
    const std::string pani = "atol.ani";
    std::copy(pname.begin(), pname.end(), planet.begin());
    std::copy(pani.begin(), pani.end(), planet.begin() + 0x28);
    put16At(planet, 0x38, 2);
    planet[0x48] = 4;
    planet[0x49] = 10;
    system.insert(system.end(), planet.begin(), planet.end());
    system.insert(system.end(), 4 + 4, 0); // the planet's word, the trade route's
    if (withQueue) {
        // Its queue: the databank 0x80 has, one of it, as the game's
        // tutorials hold theirs; the word after the count is 1 in each.
        const size_t q = system.size();
        system.insert(system.end(), 108, 0);
        set32(system, q, 1);
        put16At(system, q + 8, 154);
        set32(system, q + 20, 1);
        set32(system, q + 96, 1);
        set32(system, q + 100, 1);
        system.back() = 1; // the first item bought
    }
    Bytes stellar(88, 0);
    set32(stellar, 0, 2);
    const std::string sname = "Nebula B2";
    std::copy(sname.begin(), sname.end(), stellar.begin() + 4);
    set32(stellar, 68, 7);
    set32(stellar, 72, 7);
    return {{"galInfo", info}, {"sector.lst", sectors}, {"systInfo", system}, {"stellInfo", stellar}};
}

// The Federation's galaxy screen, its parts and pictures, as the game's
// files lay them out.
std::map<std::string, Bytes> galaxyAssets() {
    // The Federation's layout: the military mode's button, the map's place
    // and the turn's text box, as hmaingal.wdf places them.
    Bytes f;
    put32(f, 2);
    putWidget(f, 1, 1000, 0, 0, 800, 600, "none");
    putWindowCounts(f, {{2, 2}, {13, 4}, {14, 2}});
    auto button = [](Bytes &l, uint32_t id, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
        putWidget(l, 2, id, x, y, w, h, "none");
        put32(l, 0xffffffff);
        l.push_back(0);
        put32(l, 0);
        put32(l, 0);
        putName(l, "none");
        putName(l, "none");
    };
    button(f, 1004, 558, 432, 87, 24);
    button(f, 1002, 650, 432, 88, 24);
    putWidget(f, 13, 1017, 249, 36, 526, 391, "none");
    put32(f, 0xffffffff);
    putWidget(f, 13, 1020, 28, 110, 196, 380, "none");
    put32(f, 0xffffffff);
    putWidget(f, 13, 1014, 7, 459, 786, 134, "none");
    put32(f, 0xffffffff);
    putWidget(f, 13, 1025, 564, 353, 175, 76, "none");
    put32(f, 0xffffffff);
    putWidget(f, 14, 1021, 63, 76, 100, 30, "none");
    for (const uint32_t v : {0U, 0U, 100U, 30U})
        put32(f, v);
    putFont(f, 1, 0, 0, "human28.fnt");
    // The line naming the sector under the pointer.
    putWidget(f, 14, 1081, 262, 8, 500, 22, "none");
    for (const uint32_t v : {0U, 0U, 500U, 22U})
        put32(f, v);
    putFont(f, 1, 0, 0, "human20.fnt");
    // A white star, 10 pixels square.
    image::Image star;
    star.w = star.h = 10;
    star.rgba.assign(400, 255);
    // The map's pictures leave out their top-left pixel's colour: black.
    image::Image keyed = star;
    keyed.rgba[0] = keyed.rgba[1] = keyed.rgba[2] = 0;
    // The empire's panel's parts: its information's text box, the
    // emblems' places (the Klingons' at 109, 2), the task forces' bar and a
    // task force's row.
    auto layout = [](uint32_t w, uint32_t h, const std::vector<std::pair<uint32_t, uint32_t>> &counts) {
        Bytes l;
        put32(l, 2);
        putWidget(l, 1, 0, 0, 0, w, h, "none");
        putWindowCounts(l, counts);
        return l;
    };
    auto textBox = [](Bytes &l, uint32_t id, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
        putWidget(l, 14, id, x, y, w, h, "none");
        for (const uint32_t v : {0U, 0U, w, h})
            put32(l, v);
        putFont(l, 1, 0, 0, "human15.fnt");
    };
    Bytes info = layout(200, 90, {{14, 1}});
    textBox(info, 1018, 17, 30, 159, 51);
    Bytes emblems = layout(200, 40, {{13, 4}});
    for (const auto &[id, x, y] : {std::tuple{1050U, 11U, 3U}, std::tuple{1052U, 60U, 2U}, std::tuple{1053U, 109U, 2U},
                                   std::tuple{1054U, 158U, 3U}}) {
        putWidget(emblems, 13, id, x, y, 27, 25, "none");
        put32(emblems, 0xffffffff);
    }
    Bytes bar = layout(194, 17, {{2, 1}, {13, 1}});
    putWidget(bar, 2, 1028, 16, 0, 157, 17, "none");
    put32(bar, 0xffffffff);
    bar.push_back(0);
    put32(bar, 0);
    put32(bar, 0);
    putName(bar, "none");
    putName(bar, "none");
    putWidget(bar, 13, 1029, 179, 0, 15, 17, "none");
    put32(bar, 0xffffffff);
    Bytes row = layout(195, 40, {{13, 1}, {14, 1}});
    putWidget(row, 13, 1036, 15, 5, 30, 30, "none");
    put32(row, 0xffffffff);
    textBox(row, 1037, 66, 3, 125, 34);
    // The strips under the map: a system's, its planets' place 548 wide
    // and its text boxes, and a stellar object's, 300 wide.
    Bytes systemStrip = layout(786, 134, {{13, 1}, {14, 4}});
    putWidget(systemStrip, 13, 1020, 200, 18, 548, 100, "none");
    put32(systemStrip, 0xffffffff);
    textBox(systemStrip, 1100, 239, 0, 126, 17);
    textBox(systemStrip, 1101, 604, 0, 126, 17);
    textBox(systemStrip, 1102, 56, 52, 100, 68);
    textBox(systemStrip, 1103, 111, 52, 75, 68);
    Bytes stellarStrip = layout(786, 134, {{13, 1}, {14, 3}});
    putWidget(stellarStrip, 13, 1020, 219, 18, 300, 100, "none");
    put32(stellarStrip, 0xffffffff);
    textBox(stellarStrip, 1100, 239, 0, 126, 17);
    textBox(stellarStrip, 1101, 604, 0, 126, 17);
    textBox(stellarStrip, 1103, 525, 18, 220, 100);
    // The zoom's two buttons.
    Bytes zoom = layout(175, 76, {{2, 2}});
    button(zoom, 1022, 20, 0, 88, 18);
    button(zoom, 1023, 20, 22, 88, 18);
    std::map<std::string, Bytes> files;
    files["hmaingal.wdf"] = f;
    files["h_zoom.wdf"] = zoom;
    files["s-y-map.tga"] = image::encodeTga(keyed);
    files["h_sysmap.wdf"] = systemStrip;
    files["h_starmp.wdf"] = stellarStrip;
    // A white star 100 pixels square; a planet 20 square, white then
    // black; a neutron star 300 wide and 100 high, white.
    files["s-y-.ani"] = makeAnimation(100, 100, {0x7FFF});
    files["eart.ani"] = makeAnimation(20, 20, {0x7FFF, 0});
    files["ns.ani"] = makeAnimation(300, 100, {0x7FFF});
    // The map's backdrop, grey, shown only in sectors the empire hasn't
    // seen; a neutron star's picture, another empire's task force's
    // emblem, and the marker for where a task force is ordered to.
    image::Image grey;
    grey.w = 526;
    grey.h = 391;
    grey.rgba.assign(size_t(grey.w) * size_t(grey.h) * 4, 128);
    files["hm_glmap.tga"] = image::encodeTga(grey);
    files["nsmaps.tga"] = image::encodeTga(keyed);
    files["i_k13.tga"] = image::encodeTga(star);
    files["movs.tga"] = image::encodeTga(star);
    files["i_ho11.tga"] = image::encodeTga(star);
    // The strip's icons (a food bonus, dilithium: red) and the
    // Federation's emblem; and the sector line's font.
    image::Image red = keyed;
    for (size_t i = 4; i < red.rgba.size(); i += 4)
        red.rgba[i + 1] = red.rgba[i + 2] = 0;
    files["bif1.tga"] = image::encodeTga(keyed);
    files["bid.tga"] = image::encodeTga(red);
    files["i_h46.tga"] = image::encodeTga(star);
    files["human20.fnt"] = makeFont(21);
    // Large terran planets' maximum populations, 140 with much growth and energy.
    Bytes planspac = {6, 2, 0, 0};
    for (const uint32_t v : {120U, 125U, 130U, 130U, 130U, 130U, 135U, 135U, 140U})
        put32(planspac, v);
    files["planspac.bin"] = planspac;
    files["hinfobox.wdf"] = info;
    files["h_eicon.wdf"] = emblems;
    files["hinf_tf.wdf"] = bar;
    files["h_tfinfo.wdf"] = row;
    files["human15.fnt"] = makeFont(16);
    files["i_k26.tga"] = image::encodeTga(star);
    files["i_h26.tga"] = image::encodeTga(star);
    files["i_hi18.tga"] = image::encodeTga(star);
    files["s-y-maps.tga"] = image::encodeTga(keyed);
    files["human9.fnt"] = makeFont(10);
    files["human28.fnt"] = makeFont(29);
    // The game menu, 100 pixels square: six buttons 30 square round a grey
    // middle, each dark blue, white when lit; two of their tips.
    Bytes marker;
    put32(marker, 2);
    putWidget(marker, 1, 8000, 0, 0, 100, 100, "h_marker.tga");
    putWindowCounts(marker, {{2, 6}});
    const std::pair<uint32_t, std::pair<uint32_t, uint32_t>> places[] = {
        {8001, {35, 0}}, {8002, {70, 30}}, {8003, {0, 65}}, {8004, {70, 65}}, {8005, {0, 30}}, {8006, {35, 70}}};
    for (const auto &[id, at] : places) {
        putWidget(marker, 2, id, at.first, at.second, 30, 30, "h_mb.tga");
        put32(marker, 0xffffffff);
        marker.push_back(0);
        put32(marker, 0);
        put32(marker, 0);
        putName(marker, "h_mb.tga");
        putName(marker, "h_mbon.tga");
    }
    files["hmarker.wdf"] = marker;
    // A task force's strip: its three buttons (Cloak, Redeploy, Orders), its
    // ships' place and its text box; a ship's place in it, its picture and
    // its crew's pips; the frame round a selected task force's emblem,
    // orange on black, its top left pixel black.
    Bytes taskForceStrip = layout(786, 134, {{2, 3}, {13, 1}, {14, 1}});
    button(taskForceStrip, 1209, 56, 53, 76, 18);
    button(taskForceStrip, 1210, 56, 74, 76, 18);
    button(taskForceStrip, 1211, 56, 96, 76, 18);
    putWidget(taskForceStrip, 13, 1212, 233, 17, 516, 100, "none");
    put32(taskForceStrip, 0xffffffff);
    textBox(taskForceStrip, 1216, 493, 15, 240, 102);
    files["h_tfship.wdf"] = taskForceStrip;
    Bytes shipSlot = layout(85, 50, {{13, 2}});
    putWidget(shipSlot, 13, 1213, 25, 12, 30, 30, "none");
    put32(shipSlot, 0xffffffff);
    putWidget(shipSlot, 13, 1070, 7, 12, 5, 30, "none");
    put32(shipSlot, 0xffffffff);
    files["h_ship.wdf"] = shipSlot;
    image::Image frame;
    frame.w = 44;
    frame.h = 32;
    frame.rgba.assign(44 * 32 * 4, 255);
    for (int y = 0; y < 32; ++y)
        for (int x = 0; x < 44; ++x) {
            uint8_t *p = frame.pixel(x, y);
            const bool edge = (x < 4 || x >= 40) && y > 0;
            p[0] = edge ? 255 : 0;
            p[1] = edge ? 150 : 0;
            p[2] = edge ? 16 : 0;
        }
    files["h_sl_30.tga"] = image::encodeTga(frame);
    image::Image middle;
    middle.w = middle.h = 100;
    middle.rgba.assign(100 * 100 * 4, 100);
    files["h_marker.tga"] = image::encodeTga(middle);
    image::Image menuButton;
    menuButton.w = menuButton.h = 30;
    menuButton.rgba.assign(30 * 30 * 4, 255);
    for (size_t i = 0; i < menuButton.rgba.size(); i += 4)
        menuButton.rgba[i] = menuButton.rgba[i + 1] = 0;
    files["h_mb.tga"] = image::encodeTga(menuButton);
    menuButton.rgba.assign(30 * 30 * 4, 255);
    files["h_mbon.tga"] = image::encodeTga(menuButton);
    files["teachtip.tdb"] = makeTable({{8001, " Click here to bring up the main galactic \nscreen.\n"},
                                       {8006, " Click here to pause the game and return to \nthe main menu.\n"},
                                       {1002, " Click here to toggle the zoom level of the \ngalactic map.\n"}});
    for (auto &[name, data] : systemAssets())
        files[name] = std::move(data);
    return files;
}

// The Federation's system screen: hsolars.wdf and its Production, Energy
// and Structures tabs' panels, as the game's files place them; the sliders' pictures, the cells'
// sizes' "on" white and "off" grey; and the buildings and planets' bonuses
// it shows (Sol's).
std::map<std::string, Bytes> systemAssets() {
    auto put16At = [](Bytes &b, size_t at, uint16_t v) {
        b[at] = uint8_t(v);
        b[at + 1] = uint8_t(v >> 8);
    };
    auto layout = [](uint32_t w, uint32_t h, const std::vector<std::pair<uint32_t, uint32_t>> &counts) {
        Bytes l;
        put32(l, 2);
        putWidget(l, 1, 0, 0, 0, w, h, "none");
        putWindowCounts(l, counts);
        return l;
    };
    auto button = [](Bytes &l, uint32_t id, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const std::string &pic) {
        putWidget(l, 2, id, x, y, w, h, pic);
        put32(l, 0xffffffff);
        l.push_back(0);
        put32(l, 0);
        put32(l, 0);
        putName(l, pic);
        putName(l, pic);
    };
    auto place = [](Bytes &l, uint32_t id, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
        putWidget(l, 13, id, x, y, w, h, "none");
        put32(l, 0xffffffff);
    };
    auto textBox = [](Bytes &l, uint32_t id, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const char *font) {
        putWidget(l, 14, id, x, y, w, h, "none");
        for (const uint32_t v : {0U, 0U, w, h})
            put32(l, v);
        putFont(l, 1, 0, 0, font);
    };
    Bytes solars = layout(800, 600, {{2, 7}, {13, 6}, {14, 14}});
    button(solars, 2002, 29, 78, 127, 24, "hs_prod0.tga");
    button(solars, 2005, 29, 107, 127, 24, "hs_enrg0.tga");
    button(solars, 2004, 29, 136, 127, 24, "hs_bld0.tga");
    button(solars, 2003, 29, 194, 127, 24, "hs_strc0.tga");
    button(solars, 2007, 29, 165, 127, 24, "hs_shpb0.tga");
    button(solars, 2009, 619, 187, 53, 17, "hs_buy0.tga");
    button(solars, 2056, 619, 231, 81, 15, "hs_buld0.tga");
    button(solars, 2054, 240, 7, 139, 23, "hs_sys0.tga");
    place(solars, 2010, 639, 74, 120, 100);
    place(solars, 2038, 171, 0, 443, 454);
    for (const auto &[id, y] : {std::pair{2051U, 260U}, {2052U, 304U}, {2053U, 348U}, {2055U, 392U}})
        place(solars, id, 620, y, 152, 38);
    textBox(solars, 2036, 385, 5, 300, 30, "human28.fnt");
    textBox(solars, 2037, 29, 40, 95, 30, "human28.fnt");
    textBox(solars, 2043, 15, 230, 150, 22, "human20.fnt");
    textBox(solars, 2045, 633, 36, 90, 22, "human15.fnt");
    textBox(solars, 2031, 629, 208, 140, 17, "human15.fnt");
    textBox(solars, 2030, 680, 230, 76, 17, "human15.fnt");
    for (const auto &[id, y] : {std::pair{2020U, 275U},
                                {2046U, 295U},
                                {2021U, 325U},
                                {2018U, 345U},
                                {2016U, 365U},
                                {2019U, 385U},
                                {2027U, 405U},
                                {2017U, 425U}})
        textBox(solars, id, 28, y, 137, 17, "human15.fnt");
    // The panel: a row each 69 pixels down, its arrows, slider, picture
    // and text; then the labor pool.
    Bytes labor = layout(443, 454, {{2, 10}, {7, 6}, {13, 5}, {14, 7}});
    for (uint32_t i = 0; i < 5; ++i) {
        button(labor, 2304 + i * 10, 197, 94 + i * 69, 13, 16, "hs_sdrl.tga");
        button(labor, 2305 + i * 10, 402, 94 + i * 69, 13, 16, "hs_sdrr.tga");
    }
    for (uint32_t i = 0; i < 6; ++i) {
        const std::string set = "hs_sld" + std::to_string(i < 5 ? i + 1 : 1);
        putWidget(labor, 7, i < 5 ? 2306 + i * 10 : 2352, 215, 94 + i * 69, 182, 16, set + "0.tga");
        labor.push_back(0);
        labor.push_back(0);
        for (const uint32_t v : {91U, 91U, 182U, 0U})
            put32(labor, v);
        for (const std::string &pic : {set + "0.tga", set + "1.tga", std::string("none"), std::string("none")})
            putName(labor, pic);
        for (const uint32_t v : {16U, 0U, 0U})
            put32(labor, v);
    }
    for (uint32_t i = 0; i < 5; ++i)
        place(labor, 2300 + i * 10, 70, 76 + i * 69, 60, 50);
    for (uint32_t i = 0; i < 5; ++i)
        textBox(labor, 2301 + i * 10, 58, 58 + i * 69, 360, 17, "human15.fnt");
    textBox(labor, 2351, 70, 408, 125, 17, "human15.fnt");
    textBox(labor, 2350, 71, 35, 165, 22, "human15.fnt");
    // The Energy tab's panel: its headings, a row of seven pictures with
    // their figures for Special and for Defense, and the energy's slider.
    Bytes energy = layout(443, 454, {{7, 1}, {13, 14}, {14, 18}});
    putWidget(energy, 7, 2405, 206, 390, 182, 16, "hs_sld30.tga");
    energy.push_back(0);
    energy.push_back(0);
    for (const uint32_t v : {91U, 91U, 182U, 0U})
        put32(energy, v);
    for (const char *pic : {"hs_sld30.tga", "hs_sld31.tga", "none", "none"})
        putName(energy, pic);
    for (const uint32_t v : {16U, 0U, 0U})
        put32(energy, v);
    for (uint32_t i = 0; i < 7; ++i) {
        place(energy, 2410 + i, 80 + i * 50, 90, 30, 30);
        place(energy, 2430 + i, 80 + i * 50, 185, 30, 30);
    }
    for (const auto &[id, y] : {std::pair{2400U, 35U}, {2401U, 65U}, {2402U, 160U}, {2406U, 390U}})
        textBox(energy, id, id == 2400 ? 71 : 80, y, 170, 17, "human15.fnt");
    for (uint32_t i = 0; i < 7; ++i) {
        textBox(energy, 2420 + i, 80 + i * 50, 128, 30, 17, "human15.fnt");
        textBox(energy, 2440 + i, 80 + i * 50, 235, 30, 17, "human15.fnt");
    }
    // The Structures tab's: back and next, then six buildings' pictures
    // and boxes, in two columns of three.
    Bytes current = layout(443, 454, {{2, 2}, {13, 6}, {14, 13}});
    button(current, 2198, 90, 430, 23, 23, "h_tabbk.tga");
    button(current, 2199, 368, 430, 23, 23, "h_tabnx.tga");
    const uint32_t slots[][3] = {{2104, 2103, 2105}, {2113, 2112, 2114}, {2123, 2122, 2124},
                                 {2108, 2107, 2109}, {2118, 2117, 2119}, {2128, 2127, 2129}};
    for (uint32_t i = 0; i < 6; ++i)
        place(current, slots[i][1], i < 3 ? 70 : 263, 92 + i % 3 * 122, 60, 50);
    for (uint32_t i = 0; i < 6; ++i) {
        textBox(current, slots[i][0], i < 3 ? 65 : 258, 58 + i % 3 * 121, 170, 34, "human15.fnt");
        textBox(current, slots[i][2], i < 3 ? 70 : 263, 143 + i % 3 * 122, 166, 17, "human15.fnt");
    }
    textBox(current, 2242, 71, 35, 170, 22, "human15.fnt");
    // The Build List's and Shipbuilding's: the list's arrows and bar, the
    // list, the picture's box and frame, the details and the title.
    Bytes builds = layout(443, 454, {{2, 2}, {8, 1}, {12, 1}, {13, 2}, {14, 2}});
    button(builds, 2039, 405, 67, 7, 7, "hs_up.tga");
    button(builds, 2040, 405, 231, 7, 7, "hs_dn.tga");
    putWidget(builds, 8, 2215, 397, 79, 24, 148, "hs_slid1.tga");
    put32(builds, 0);
    for (const char *pic : {"hs_tmb11.tga", "hs_tmb10.tga"})
        putName(builds, pic);
    put32(builds, 0);
    put32(builds, 0);
    putWidget(builds, 12, 2201, 66, 63, 325, 176, "none");
    put32(builds, 0);
    putFont(builds, 1, 0, 0, "human15.fnt");
    putFont(builds, 1, 0, 0, "human15.fnt");
    for (int i = 0; i < 11; ++i)
        put32(builds, 0);
    place(builds, 2202, 16, 269, 170, 142);
    place(builds, 2212, 4, 267, 194, 146);
    textBox(builds, 2208, 212, 267, 205, 153, "human15.fnt");
    textBox(builds, 2216, 71, 35, 165, 22, "human15.fnt");
    std::map<std::string, Bytes> files;
    files["hsolbld.wdf"] = builds;
    files["hsolars.wdf"] = solars;
    files["hlabor.wdf"] = labor;
    files["hsenergy.wdf"] = energy;
    files["hsolcur.wdf"] = current;
    for (int set = 1; set <= 5; ++set)
        for (const uint8_t shade : {uint8_t(128), uint8_t(255)}) {
            image::Image cells;
            cells.w = 182;
            cells.h = 16;
            cells.rgba.assign(182 * 16 * 4, shade);
            for (size_t i = 3; i < cells.rgba.size(); i += 4)
                cells.rgba[i] = 255;
            files["hs_sld" + std::to_string(set) + (shade == 255 ? "1" : "0") + ".tga"] = image::encodeTga(cells);
        }
    // Sol's buildings, at their numbers: farms (145), replicators (135),
    // reactors (163), databanks (154), universities (172), and the shipyard
    // (54) and refinery (6) that use energy; the Type 1 buildings the Type 2
    // ones upgrade; and Martial Law, the Basic Shipyard, Wind Turbines and
    // trade goods, which the Federation may build too. Each with its group
    // (34 for the others), its level, the building it upgrades, its build
    // limit and costs, the races barred from it (all but the Federation,
    // 29, or none), and the planet it needs (8 none, 11 dilithium).
    struct Kind {
        uint16_t number;
        const char *name;
        const char *plural;
        uint8_t outputType;
        uint8_t category;
        uint16_t energy;
        int16_t output;
        uint8_t group;
        uint8_t level;
        uint16_t upgradeOf;
        uint8_t limit;
        uint16_t cost;
        uint8_t barred;
        uint8_t planet;
    };
    constexpr uint16_t kNone = 0x7FFF;
    const Kind kinds[] = {
        {145, "Type 2 Automated Farm", "Type 2 Automated Farms", 0, 2, 0, 30, 1, 2, 144, 0, 165, 29, 8},
        {135, "Type 2 Mass Replicator", "Type 2 Mass Replicators", 13, 1, 0, 15, 7, 2, 134, 0, 270, 29, 8},
        {163, "Type 2 Plasma Reactor", "Type 2 Plasma Reactors", 2, 3, 0, 26, 13, 2, 162, 0, 165, 29, 8},
        {154, "Type 2 Databank", "Type 2 Databanks", 10, 4, 0, 16, 19, 2, 153, 0, 165, 29, 8},
        {172, "Type 2 University", "Type 2 Universities", 7, 0, 0, 17, 25, 2, 171, 0, 270, 29, 8},
        {144, "Type 1 Automated Farm", "Type 1 Automated Farms", 0, 2, 0, 25, 1, 1, 143, 0, 60, 29, 8},
        {134, "Type 1 Mass Replicator", "Type 1 Mass Replicators", 13, 1, 0, 10, 7, 1, kNone, 0, 110, 29, 8},
        {162, "Type 1 Plasma Reactor", "Type 1 Plasma Reactors", 2, 3, 0, 20, 13, 1, kNone, 0, 60, 29, 8},
        {153, "Type 1 Databank", "Type 1 Databanks", 10, 4, 0, 10, 19, 1, kNone, 0, 60, 29, 8},
        {171, "Type 1 University", "Type 1 Universities", 7, 0, 0, 10, 25, 1, kNone, 0, 110, 29, 8},
        {54, "Starfleet Shipyard", "Starfleet Shipyards", 18, 4, 25, 0, 34, 0, kNone, 1, 500, 29, 8},
        {6, "Dilithium Refinery", "Dilithium Refineries", 31, 4, 30, 1, 34, 1, kNone, 1, 500, 0, 11},
        {39, "Martial Law", "Martial Law", 36, 1, 0, 7, 34, 0, kNone, 1, 0, 29, 8},
        {15, "Basic Shipyard", "Basic Shipyards", 18, 4, 25, 0, 34, 0, kNone, 1, 500, 0, 8},
        {19, "Wind Turbines", "Wind Turbines", 38, 3, 0, 10, 34, 2, kNone, 1, 200, 0, 1},
        {18, "Trade Goods", "Trade Goods", 4, 1, 0, 0, 34, 0, kNone, 1, 0, 0, 8}};
    constexpr uint32_t kCount = 173;
    constexpr uint32_t kRecordsAt = 740;
    Bytes edifice(kRecordsAt + kCount * 176 + kCount * 4, 0);
    set32(edifice, 0, kCount);
    set32(edifice, 4, kRecordsAt + kCount * 176);
    for (uint32_t n = 0; n < kCount; ++n) {
        const size_t at = kRecordsAt + n * 176;
        set32(edifice, kRecordsAt + kCount * 176 + n * 4, uint32_t(at));
        edifice[at + 80] = uint8_t(n);
        put16At(edifice, at + 82, kNone);
        edifice[at + 114] = 34; // no output the screen shows
        for (const Kind &k : kinds) {
            if (k.number != n)
                continue;
            std::copy(k.name, k.name + std::strlen(k.name), edifice.begin() + long(at));
            std::copy(k.plural, k.plural + std::strlen(k.plural), edifice.begin() + long(at) + 40);
            put16At(edifice, at + 82, k.upgradeOf);
            edifice[at + 88] = 'g';
            edifice[at + 102] = k.level;
            edifice[at + 103] = k.barred;
            // Any race may live there: the 35 races' bits.
            for (size_t b = 0; b < 4; ++b)
                edifice[at + 104 + b] = 0xFF;
            edifice[at + 108] = 0x07;
            edifice[at + 112] = 9;
            edifice[at + 113] = k.planet;
            edifice[at + 114] = k.outputType;
            edifice[at + 115] = k.limit;
            edifice[at + 116] = k.group;
            edifice[at + 117] = k.category;
            put16At(edifice, at + 120, k.cost);
            edifice[at + 124] = uint8_t(k.energy);
            edifice[at + 128] = 10;
            for (size_t r = 0; r < 6; ++r)
                edifice[at + 134 + r * 2] = uint8_t(k.output);
        }
    }
    files["edifice.bst"] = edifice;
    // Ship classes: the Federation's colony ship, destroyer and its
    // successor that needs level 3, an outpost, and a Cardassian cruiser.
    struct Ship {
        const char *name;
        const char *className;
        uint16_t role;
        uint16_t race;
        uint16_t cost;
        uint16_t upgradeOf;
        uint8_t level;
    };
    const Ship ships[] = {{"Colony Ship", "Edward", 5, 1, 1210, 0xFFFF, 1},
                          {"Destroyer", "Miranda", 1, 1, 1410, 0xFFFF, 2},
                          {"Destroyer II", "Miranda", 1, 1, 2660, 1, 3},
                          {"Outpost", "Outpost", 6, 1, 1480, 0xFFFF, 1},
                          {"Cruiser", "Galor", 2, 0, 2000, 0xFFFF, 1}};
    Bytes shipList(std::size(ships) * 288, 0);
    Bytes shipTech(std::size(ships) * 16, 0);
    for (size_t i = 0; i < std::size(ships); ++i) {
        const Ship &sh = ships[i];
        uint8_t *r = &shipList[i * 288];
        std::copy(sh.name, sh.name + std::strlen(sh.name), r);
        std::copy(sh.className, sh.className + std::strlen(sh.className), r + 40);
        r[88] = 'h';
        r[104] = uint8_t(sh.role);
        r[148] = 70; // shields
        r[168] = 55; // hit points
        // Range and speed 1.0, doubles: their top two bytes.
        for (const size_t at : {size_t(260), size_t(268)}) {
            r[at + 6] = 0xF0;
            r[at + 7] = 0x3F;
        }
        r[280] = uint8_t(sh.race);
        put16At(shipList, i * 288 + 284, sh.cost);
        r[286] = 23;
        put16At(shipTech, i * 16 + 4, uint16_t(i));
        put16At(shipTech, i * 16 + 6, sh.upgradeOf);
        for (size_t f = 0; f < 6; ++f)
            shipTech[i * 16 + 8 + f] = sh.level;
    }
    files["shiplist.sst"] = shipList;
    files["shiptech.sst"] = shipTech;
    // Every building's pictures, plain white: g_30.tga, g_60.tga and
    // g170.tga, whose top left pixel is dark grey; and the ships' large
    // one, grey with a black corner.
    for (const auto &[file, w, h] :
         {std::tuple{"g_30.tga", 30, 30}, {"g_60.tga", 60, 50}, {"g170.tga", 170, 142}, {"i_h170.tga", 170, 142}}) {
        const bool ship = file[0] == 'i';
        image::Image picture;
        picture.w = w;
        picture.h = h;
        picture.rgba.assign(size_t(w * h * 4), ship ? 200 : 255);
        for (size_t i = 3; i < picture.rgba.size(); i += 4)
            picture.rgba[i] = 255;
        if (h == 142)
            std::fill(picture.rgba.begin(), picture.rgba.begin() + 3, ship ? 0 : 8);
        files[file] = image::encodeTga(picture);
    }
    // Sol's planets' rows, as the game's file has them: large terran worlds
    // add to food, the volcanic and desert ones to energy.
    Bytes planboni;
    const std::pair<std::array<uint8_t, 2>, std::array<uint32_t, 9>> rows[] = {
        {{6, 2}, {0, 0, 0, 0, 0, 0, 3, 3, 3}},
        {{7, 0}, {0, 5, 10, 0, 5, 10, 0, 5, 10}},
        {{7, 1}, {5, 10, 15, 5, 10, 15, 5, 10, 15}},
        {{2, 2}, {5, 10, 15, 5, 10, 15, 5, 10, 15}}};
    for (const auto &[key, values] : rows) {
        planboni.insert(planboni.end(), {key[0], key[1], 0, 0});
        for (const uint32_t v : values)
            put32(planboni, v);
    }
    files["planboni.bin"] = planboni;
    return files;
}

SavedGame solGame() {
    SavedGame g;
    g.galaxy.width = 1;
    g.galaxy.height = 1;
    g.galaxy.sectors.resize(1);
    g.galaxy.sectors[0].system = 0;
    SavedSystem sol;
    sol.name = "Sol";
    sol.control = 2;
    sol.population = 310;
    sol.residentRace = 1;
    sol.controllingRace = 1;
    sol.workers = {150, 40, 100, 20, 0};
    sol.buildOrder = 5;
    sol.morale = 100;
    sol.buildings = {{135, 15, 0}, {6, 1, 1}, {145, 10, 0}, {154, 2, 0}, {163, 4, 0}, {172, 10, 0}, {54, 1, 1}};
    // As the game has them: Mercury, small and volcanic, much food and
    // some energy; Venus, medium and volcanic, much of both; Earth, large
    // and terran, the same; Mars, large and desert, as Mercury; Jupiter, a
    // gas giant, which gives nothing.
    auto planet = [](int type, int size, int food, int energy) {
        SavedPlanet p;
        p.type = type;
        p.size = size;
        p.foodBonus = food;
        p.energyBonus = energy;
        return p;
    };
    sol.planets = {planet(7, 0, 620, 310), planet(7, 1, 620, 620), planet(6, 2, 620, 620), planet(2, 2, 620, 310),
                   planet(3, 2, 0, 0)};
    g.galaxy.systems.push_back(sol);
    g.empires[1].creditsPerTurn = 86;
    g.summary.empire = 1;
    // The Federation's: level 2 in every field, and the Type 2 buildings,
    // its shipyards, the refinery, Martial Law, Wind Turbines and trade
    // goods to build.
    SavedTechnology &t = g.technology[1];
    t.levels.fill(2);
    t.buildable.resize(384);
    for (const int b : {145, 135, 163, 154, 172, 54, 15, 6, 39, 19, 18})
        t.buildable[size_t(b)] = true;
    return g;
}

// One chunk: the count, 0.
Bytes resultList() {
    const Bytes count = lzssLiterals(Bytes(4, 0));
    Bytes lst;
    put32(lst, 12);
    put32(lst, 4);
    put32(lst, uint32_t(count.size()));
    lst.insert(lst.end(), count.begin(), count.end());
    return lst;
}

Bytes makeFullSave(uint8_t empire, uint8_t holder) {
    std::vector<std::pair<std::string, Bytes>> files = galaxyFiles(1, true, holder);
    Bytes info(0x2C0, 0);
    const std::string description = "Tutorial #1";
    std::copy(description.begin(), description.end(), info.begin() + 0x0D);
    set32(info, 0x40, 3);
    info[0x252] = empire;
    set32(info, 0x260, 2); // a ring galaxy
    set32(info, 0x264, 1); // of medium size
    Bytes emps(5 * 444, 0);
    // 1,200 credits now, 1,300 as the turn began: 100 spent.
    set32(emps, 4 * 444 + 0x54, 1200);
    set32(emps, 4 * 444 + 0x98, 1300);
    Bytes shipHead(40, 0);
    set32(shipHead, 0x10, 116);
    set32(shipHead, 0x18, 1);
    Bytes ships(116, 0);
    const std::string name = "IRW Haakona";
    std::copy(name.begin(), name.end(), ships.begin());
    Bytes forceHead(40, 0);
    set32(forceHead, 0x10, 108);
    set32(forceHead, 0x18, 1);
    Bytes forces(108, 0);
    set32(forces, 0x04, 1);
    set32(forces, 0x30, 0xFFFFFFFF);
    // Romulus: one kind of building, 3 of them.
    Bytes buildings;
    put16(buildings, 0);
    put16(buildings, 1);
    for (const uint32_t v : {3U, 22U, 0U, 0U})
        put16(buildings, v);
    files.insert(files.begin(), {"gameInfo", info});
    files.push_back({"empsInfo", emps});
    files.push_back({"GShipHead", shipHead});
    files.push_back({"GShipList", ships});
    files.push_back({"GWTForceHd", forceHead});
    files.push_back({"GWTForce", forces});
    files.push_back({"GTForceHd", forceHead});
    files.push_back({"GTForceList", forces});
    files.push_back({"strcInfo", buildings});
    files.push_back({"alienTFInfo4", Bytes{1, 0, 0, 0, 0, 0}});
    files.push_back({"ShipCntr", Bytes{1, 0, 0, 0}});
    files.push_back({"TForceCntr", Bytes{1, 0, 0, 0}});
    // The system's economy order, building what its queue does first.
    Bytes orders(32 + 52, 0);
    set32(orders, 0, 7);
    orders[8] = 4; // the Romulans'
    set32(orders, 0x1C, 52);
    orders[32 + 8] = 154;
    set32(orders, 32 + 16, 1);
    orders[32 + 20] = orders[32 + 21] = 0xFF; // no ship
    files.push_back({"ordInfo", orders});
    files.push_back({"result.lst", resultList()});
    return makeLzssArchive("game0.sav", files, {"result.lst"});
}

// Laid out as docs/engines/botf/formats/tdb.md says.
Bytes makeTable(const std::vector<std::pair<uint32_t, std::string>> &strings) {
    Bytes text;
    std::vector<uint32_t> offsets(strings.size());
    for (size_t i = strings.size(); i-- > 0;) { // last string first
        offsets[i] = uint32_t(text.size());
        text.insert(text.end(), strings[i].second.begin(), strings[i].second.end());
        text.push_back(0);
    }
    Bytes f;
    uint32_t longest = 0;
    for (const auto &s : strings)
        longest = std::max(longest, uint32_t(s.second.size() + 1));
    put32(f, uint32_t(strings.size()));
    put32(f, 0x005a0628);
    put32(f, longest);
    put32(f, 0);
    for (size_t i = 0; i < strings.size(); ++i) {
        put32(f, strings[i].first);
        put32(f, uint32_t(strings[i].second.size() + 1));
        put32(f, 0x005a0a02 + uint32_t(i));
        put32(f, offsets[i]);
    }
    f.insert(f.end(), text.begin(), text.end());
    return f;
}

} // namespace reluva::botf::test
