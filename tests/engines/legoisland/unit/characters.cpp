// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Island's unit tests: the characters' looks in LEGO1.DLL
// (docs/engines/legoisland/formats/characters.md), from a DLL built here
// with two characters and two colours laid out as the game's tables are.

#include "engines/legoisland/formats/characters.h"

#include "tests/support/test.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::legoisland;

namespace {

constexpr uint32_t kBase = 0x10000000;
constexpr uint32_t kDataRva = 0x1000;
constexpr uint32_t kDataRaw = 0x200;
constexpr uint32_t kDataSize = 0x1000;

// A DLL of one data section, filled in by address.
class Dll {
public:
    Dll() : _f(kDataRaw + kDataSize, 0) {
        _f[0] = 'M';
        _f[1] = 'Z';
        put32(0x3c, 0x80);
        put32(0x80, 0x00004550);
        put16(0x84, 0x14c);       // i386
        put16(0x86, 1);           // a section
        put16(0x94, 224);         // the optional header's size
        put16(0x98, 0x10b);       // PE32
        put32(0x98 + 28, kBase);  // image base
        put32(0x98 + 32, 0x1000); // section alignment
        put32(0x98 + 36, 0x200);  // file alignment
        put32(0x98 + 56, kDataRva + kDataSize);
        put32(0x98 + 60, 0x200);
        put32(0x98 + 92, 16);
        const size_t sec = 0x98 + 224;
        std::memcpy(&_f[sec], ".data", 5);
        put32(sec + 8, kDataSize);
        put32(sec + 12, kDataRva);
        put32(sec + 16, kDataSize);
        put32(sec + 20, kDataRaw);
    }
    const std::vector<uint8_t> &bytes() const { return _f; }

    // Each address is the section's from offset 0x10 on: a NUL before the first string.
    uint32_t text(const std::string &s) {
        const uint32_t at = next(uint32_t(s.size() + 1));
        std::memcpy(&_f[raw(at)], s.c_str(), s.size() + 1);
        return at;
    }
    uint32_t bytesAt(const std::vector<uint8_t> &b) {
        const uint32_t at = next(uint32_t(b.size()));
        std::memcpy(&_f[raw(at)], b.data(), b.size());
        return at;
    }
    uint32_t words(const std::vector<uint32_t> &w) {
        const uint32_t at = next(uint32_t(w.size() * 4));
        for (size_t i = 0; i < w.size(); i++)
            put32(raw(at) + 4 * i, w[i]);
        return at;
    }

private:
    uint32_t next(uint32_t size) {
        _used = (_used + 3) & ~3u;
        const uint32_t at = kBase + kDataRva + _used;
        _used += size + 1;
        return at;
    }
    static size_t raw(uint32_t address) { return address - kBase - kDataRva + kDataRaw; }
    void put16(size_t at, uint32_t v) {
        _f[at] = uint8_t(v);
        _f[at + 1] = uint8_t(v >> 8);
    }
    void put32(size_t at, uint32_t v) {
        put16(at, v & 0xffff);
        put16(at + 2, v >> 16);
    }
    std::vector<uint8_t> _f;
    uint32_t _used = 0x10;
};

std::vector<uint8_t> charactersDll() {
    Dll d;
    std::map<std::string, uint32_t> s;
    for (const char *t : {"pepper", "mama", "lego black", "lego red", "bodyred", "bodyblck", "phat", "chef",
                          "peprchst.gif", "peprface.gif", "mamaface.gif", "body"})
        s[t] = d.text(t);
    const uint32_t bodies = d.words({s["bodyred"], s["bodyblck"]});
    const uint32_t hats = d.words({s["phat"], s["chef"]});
    const uint32_t chests = d.words({s["peprchst.gif"]});
    const uint32_t faces = d.words({s["peprface.gif"], s["mamaface.gif"]});
    const uint32_t colors = d.words({s["lego black"], s["lego red"]});
    const uint32_t firstSecond = d.bytesAt({0, 1, 0xff});
    const uint32_t secondFirst = d.bytesAt({1, 0, 0xff});
    // A character: its name, five words, then (allowed, list, which) twice a piece.
    std::vector<uint32_t> table;
    auto character = [&](const std::string &name, uint32_t which) {
        table.push_back(s[name]);
        table.insert(table.end(), 5, 0);
        auto piece = [&](uint32_t a, uint32_t la, uint32_t ia, uint32_t b, uint32_t lb, uint32_t ib) {
            table.insert(table.end(), {a, la, ia, b, lb, ib});
        };
        piece(firstSecond, bodies, which, firstSecond, chests, 0); // body
        piece(secondFirst, hats, which, firstSecond, colors, 0);   // infohat
        for (int p = 2; p < 10; p++)
            if (p == 3)
                piece(0, 0, 0, firstSecond, faces, which); // head
            else
                piece(0, 0, 0, firstSecond, colors, uint32_t(p % 2));
    };
    character("pepper", 0);
    character("mama", 1);
    table.insert(table.end(), 0x108 / 4, 0); // then no more
    d.words(table);
    d.words({s["lego black"], 33, 33, 33, 0, s["lego red"], 203, 18, 32, 0, s["body"], 1, 2, 3, 0});
    // The pieces: each its name twice, flags, a sphere and box, then
    // position, direction and up; "body" already has its string.
    std::vector<uint32_t> pieces;
    auto bits = [](float f) {
        uint32_t b = 0;
        std::memcpy(&b, &f, 4);
        return b;
    };
    for (size_t p = 0; p < kCharacterPieces.size(); p++) {
        const uint32_t name = p == 0 ? s["body"] : d.text(kCharacterPieces[p]);
        pieces.insert(pieces.end(), {name, name, 2});
        pieces.insert(pieces.end(), 10, 0);
        pieces.insert(pieces.end(),
                      {bits(0.1f * float(p)), bits(1), 0, 0, 0, bits(1), bits(p == 4 ? 0.2f : 0.0f), bits(1), 0});
    }
    d.words(pieces);
    // The paints' defaults: a "c_" name, then its colour's.
    d.words({d.text("c_rcwhl2y0"), s["lego red"], d.text("c_jsdashy0"), s["lego black"]});
    return d.bytes();
}

void testRead() {
    CharacterLooks looks;
    CHECK(!readCharacterLooks(charactersDll(), looks));
    CHECK(looks.characters.size() == 2);
    const CharacterLook *pepper = looks.find("PEPPER");
    CHECK(pepper && pepper->pieces[0].part == "bodyred" && pepper->pieces[0].texture == "peprchst.gif");
    CHECK(pepper && pepper->pieces[1].part == "chef" && pepper->pieces[1].color == "lego black");
    CHECK(pepper && pepper->pieces[3].part.empty() && pepper->pieces[3].texture == "peprface.gif");
    CHECK(pepper && pepper->pieces[4].color == "lego black" && pepper->pieces[5].color == "lego red");
    const CharacterLook *mama = looks.find("mama");
    CHECK(mama && mama->pieces[0].part == "bodyblck" && mama->pieces[1].part == "phat");
    CHECK(mama && mama->pieces[3].texture == "mamaface.gif");
    // The colours, up to the first that isn't one.
    CHECK(looks.colors.size() == 2);
    const LegoColor *red = looks.color("Lego Red");
    CHECK(red && red->rgb[0] == 203 && red->rgb[1] == 18 && red->rgb[2] == 32);
    CHECK(!looks.find("nick") && !looks.color("lego blue"));
    // Colours by a material's name: the colour itself, or a paint's default.
    CHECK(looks.paints.size() == 2 && looks.paints.at("c_rcwhl2y0") == "lego red");
    CHECK(looks.colorByName("LEGO RED") == red && looks.colorByName("INDIR-F-RCWHL2Y0") == red);
    CHECK(looks.colorByName("indir-g-jsdashy0") == looks.color("lego black"));
    CHECK(!looks.colorByName("indir-f-nothing") && !looks.colorByName("WINDSHLD"));
    // Where each piece starts.
    CHECK(looks.hasStarts);
    CHECK(looks.starts[3].position[0] > 0.29f && looks.starts[3].position[0] < 0.31f);
    CHECK(looks.starts[3].position[1] == 1 && looks.starts[3].direction[2] == 1);
    CHECK(looks.starts[4].up[0] > 0.19f && looks.starts[4].up[1] == 1);
}

void testBroken() {
    CharacterLooks looks;
    CHECK(bool(readCharacterLooks({'M', 'Z'}, looks)));
    Dll empty;
    CHECK(bool(readCharacterLooks(empty.bytes(), looks)) && looks.characters.empty() && !looks.hasStarts);
}

} // namespace

static const reluva::test::Suite kSuite("legoisland.unit.characters",
                                        {
                                            {"read", [](const std::filesystem::path &) { testRead(); }},
                                            {"broken", [](const std::filesystem::path &) { testBroken(); }},
                                        });
