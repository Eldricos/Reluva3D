// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A level made up for tests: two rooms with an opening between them, each
// texture of one colour, so that a pixel says what's there.

#include "engines/jedi/formats/level.h"
#include "tests/engines/jedi/fixtures.h"

#include <cstdio>
#include <string>
#include <vector>

namespace reluva::test {

/** The colours of the made-up level's surfaces. */
enum LevelColor : uint8_t {
    kWallPaint = 40,
    kFloorPaint,
    kCeilingPaint,
    kSkyPaint,
    kTopPaint,
    kBottomPaint,
    kSignPaint,
    kFencePaint,
    kLampPaint,
    kBoxPaint,
    /** The one the made-up colormap darkens: by a level of light, one more than this. */
    kLitPaint = 100,
};

/** A texture of one colour; with `holes`, its left half can be seen through. */
inline Bytes makeTexture(int size, uint8_t color, bool holes = false) {
    Bytes out = bytesOf("BM \x1e");
    put16(out, {size, size, size, size});
    out.insert(out.end(), {uint8_t(holes ? 0x3e : 0x36), 0});
    put16(out, {0});
    put32(out, {size_t(size) * size_t(size)});
    out.resize(32);
    out.resize(out.size() + size_t(size) * size_t(size), color);
    if (holes)
        std::fill_n(out.begin() + 32, size * size / 2, uint8_t(0));
    return out;
}

/** A switch's texture: 64 by 64 pixels of one colour, and as many of another. */
inline Bytes makeSwitch(uint8_t off, uint8_t on) {
    constexpr int kSize = 64;
    constexpr size_t kPart = 28 + size_t(kSize) * kSize;
    Bytes parts;
    for (const uint8_t color : {off, on}) {
        put16(parts, {kSize, kSize, kSize, kSize});
        put32(parts, {size_t(kSize) * kSize});
        parts.resize(parts.size() + 12);
        parts.insert(parts.end(), {0x36, 0, 0, 0});
        parts.resize(parts.size() + size_t(kSize) * kSize, color);
    }
    Bytes out = bytesOf("BM \x1e");
    put16(out, {1, int(2 + 8 + parts.size()), -2, 2}); // of one column: several pictures
    out.insert(out.end(), {0x36, 0});
    out.resize(32);
    out.insert(out.end(), {0, 2}); // it doesn't go on by itself
    put32(out, {8, 8 + kPart});
    put(out, parts);
    return out;
}

/** A .fme of one colour, standing on its place's height with its middle there. */
inline Bytes makeLamp(int size, uint8_t color) {
    Bytes out;
    put32(out, {size_t(-size / 2), size_t(-size), 0, 32, 0, 0, 0, 0});
    put32(out, {size_t(size), size_t(size), 0, 0, 0, 0});
    out.resize(out.size() + size_t(size) * size_t(size), color);
    return out;
}

/** A .fnt whose letters are rectangles of one colour. */
inline Bytes makeFont(int width, int height, int first, int last, uint8_t color) {
    Bytes font = bytesOf("FNT\x15");
    put(font, {uint8_t(height), 1, 3, 2, uint8_t(first), uint8_t(last)});
    font.resize(32);
    for (int letter = first; letter <= last; ++letter) {
        font.push_back(uint8_t(width));
        font.resize(font.size() + size_t(width) * size_t(height), color);
    }
    return font;
}

/** What the words over a mission are made of: letters of one colour, and a few messages. */
constexpr uint8_t kWordsPaint = 99;
inline std::vector<Packed> makeWords() {
    return {{"GLOWING.FNT", makeFont(4, 6, '!', 'z', kWordsPaint)},
            {"TEXT.MSG", bytesOf("MSG 1.0\r\nMSGS 4\r\n300 3: \"red key\"\r\n400 1: \"plans\"\r\n"
                                 "461 0: \"done\"\r\n500 5: \"no matter\"\r\nEND\r\n")}};
}

/** The colours of what's drawn in front of a mission's picture. */
enum DisplayColor : uint8_t { kHandPaint = 90, kMaskPaint, kStatusPaint, kLampOnPaint, kLampOffPaint, kDigitPaint };
/** The weapons' pictures and the status display, which is 40 pixels square on each side. */
inline std::vector<Packed> makeDisplay() {
    std::vector<Packed> files = {{"GMASK.BM", makeTexture(4, kMaskPaint)},
                                 {"STATUSLF.BM", makeTexture(40, kStatusPaint)},
                                 {"STATUSRT.BM", makeTexture(40, kStatusPaint)},
                                 {"LIGHTON.BM", makeTexture(4, kLampOnPaint)},
                                 {"LIGHTOFF.BM", makeTexture(4, kLampOffPaint)}};
    for (const char *hand :
         {"RHAND1",   "PUNCH1",   "PUNCH2",   "PUNCH3",   "PISTOL1",  "PISTOL2",  "PISTOL3", "RIFLE1",  "RIFLE2",
          "THERM1",   "THERM2",   "THERM3",   "AUTOGUN1", "AUTOGUN2", "AUTOGUN3", "FUSION1", "FUSION2", "FUSION3",
          "FUSION4",  "FUSION5",  "FUSION6",  "MORTAR1",  "MORTAR2",  "MORTAR3",  "MORTAR4", "CLAY1",   "CLAY2",
          "CONCUSS1", "CONCUSS2", "CONCUSS3", "ASSAULT1", "ASSAULT2", "ASSAULT3", "ASSAULT4"})
        files.push_back({std::string(hand) + ".BM", makeTexture(8, kHandPaint)});
    for (const char *font : {"AMONUM.FNT", "SUPERWEP.FNT", "ARMNUM.FNT", "HELNUM.FNT", "MAP-NUMS.FNT"})
        files.push_back({font, makeFont(3, 5, '0', ':', kDigitPaint)});
    return files;
}

/** What a test may change of the made-up level. */
struct MadeUpLevel {
    int light = 31;     // of the nearer room; the farther is always in full light
    int floorPaint = 1; // which of the textures the nearer room's floor has
    const char *farName = "far";
    int farFloor = -2; // the farther room's heights, over the nearer's -10 to 0
    int farCeiling = -8;
    int farFlags = jedi::Level::kSectorSky;
    int farSecond = 0; // the farther room's walkway or water, from its floor
    int nearFlags = 0;
    int farWallFlags = 0; // the farther room's walls'
    bool hasLamp = true;
    bool hasFence = false;
    bool hasSign = false;
    bool isSwitch = false; // the sign
    std::string objects;   // more lines of the .o, `count` objects
    int count = 0;
    std::string machines; // the items of the .inf
};

/**
 * The files of a level called ONE. The nearer room, "near", is 16 by 16 from (0, 0),
 * and the player starts at (8, 2) in it, looking along z; the farther one,
 * "far" if nothing else is said, is behind it, up to z = 32, with a lamp at (8, 24). Each room's wall 1
 * is the farther one, and wall 3 the nearer.
 */
inline std::vector<Packed> makeLevel(const MadeUpLevel &made = {}) {
    const auto wall = [](int left, int right, int next, int mirror, int sign, int flags) {
        char line[256];
        std::snprintf(line, sizeof line,
                      "WALL LEFT: %d RIGHT: %d MID: %d 0.00 0.00 0 TOP: 4 0.00 0.00 0 BOT: 5 0.00 0.00 0 "
                      "SIGN: %d 7.50 -0.50 ADJOIN: %d MIRROR: %d WALK: %d FLAGS: %d 0 0 LIGHT: 0\n",
                      left, right, (flags & 1) ? 7 : 0, sign, next, mirror, next, flags);
        return std::string(line);
    };
    const auto room = [&made](int number, int light, int floor, int floorHeight, int ceiling, int ceilingHeight,
                              int flags, int second, int z) {
        char text[512];
        std::snprintf(text, sizeof text,
                      "SECTOR %d\nNAME %s\nAMBIENT %d\nFLOOR TEXTURE %d 0.00 0.00 0\nFLOOR ALTITUDE %d.00\n"
                      "CEILING TEXTURE %d 0.00 0.00 0\nCEILING ALTITUDE %d.00\nSECOND ALTITUDE %d.00\nFLAGS %d 0 0\n"
                      "LAYER 0\nVERTICES 4\nX: 0.00 Z: %d.00\nX: 0.00 Z: %d.00\nX: 16.00 Z: %d.00\n"
                      "X: 16.00 Z: %d.00\nWALLS 4\n",
                      number, number == 0 ? "near" : made.farName, light, floor, floorHeight, ceiling, ceilingHeight,
                      second, flags, z, z + 16, z + 16, z);
        return std::string(text);
    };
    size_t machines = 0;
    for (size_t at = 0; (at = made.machines.find("ITEM:", at)) != std::string::npos; ++at)
        ++machines;
    const std::string level =
        "LEV 2.1\nLEVELNAME one\nPALETTE ONE.PAL\nPARALLAX 1024.0000 1024.0000\nTEXTURES 9\nTEXTURE: WALL.BM\n"
        "TEXTURE: FLOOR.BM\nTEXTURE: CEILING.BM\nTEXTURE: SKY.BM\nTEXTURE: TOP.BM\nTEXTURE: BOTTOM.BM\n"
        "TEXTURE: SIGN.BM\nTEXTURE: FENCE.BM\nTEXTURE: LIT.BM\nNUMSECTORS 2\n" +
        room(0, made.light, made.floorPaint, 0, 2, -10, made.nearFlags, 0, 0) + wall(0, 1, -1, -1, -1, 0) +
        wall(1, 2, 1, 3, made.hasSign ? 6 : -1, made.hasFence ? 1 : 0) + wall(2, 3, -1, -1, -1, 0) +
        wall(3, 0, -1, -1, -1, 0) +
        room(1, 31, 1, made.farFloor, 3, made.farCeiling, made.farFlags, made.farSecond, 16) +
        wall(0, 1, -1, -1, -1, made.farWallFlags) + wall(1, 2, -1, -1, -1, made.farWallFlags) +
        wall(2, 3, -1, -1, -1, made.farWallFlags) + wall(3, 0, 0, 1, -1, made.farWallFlags);
    const std::string objects =
        "O 1.1\nLEVELNAME one\nPODS 1\nPOD: BOX.3DO\nSPRS 0\nFMES 1\nFME: LAMP.FME\nSOUNDS 0\nOBJECTS " +
        std::to_string(1 + int(made.hasLamp) + made.count) +
        "\nCLASS: SPIRIT DATA: 0 X: 8.00 Y: 0.00 Z: 2.00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: 1\n"
        "SEQ\nLOGIC: PLAYER\nEYE: TRUE\nSEQEND\n" +
        (made.hasLamp ? "CLASS: FRAME DATA: 0 X: 8.00 Y: -2.00 Z: 24.00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: 1\n" : "") +
        made.objects;
    // A square, seen from the south of it.
    const std::string box = "3DO 1.20\n3DONAME box\nOBJECTS 1\nVERTICES 4\nPOLYGONS 1\nPALETTE ONE.PAL\nTEXTURES 0\n"
                            "OBJECT \"box\"\nTEXTURE -1\nVERTICES 4\n0: -1.0 -1.0 0.0\n1: 1.0 -1.0 0.0\n"
                            "2: 1.0 1.0 0.0\n3: -1.0 1.0 0.0\nQUADS 1\n0: 0 1 2 3 " +
                            std::to_string(kBoxPaint) + " FLAT\n";
    Bytes palette(768);
    for (size_t i = 0; i < palette.size(); ++i)
        palette[i] = uint8_t(i / 3 % 64);
    Bytes shades(size_t(32) * 256 + 128);
    for (size_t i = 0; i < size_t(32) * 256; ++i)
        shades[i] = uint8_t(i % 256 == kLitPaint ? kLitPaint + i / 256 : i % 256);
    return {{"ONE.LEV", bytesOf(level)},
            {"ONE.O", bytesOf(objects)},
            {"ONE.INF", bytesOf("INF 1.0\nLEVELNAME one\nITEMS " + std::to_string(machines) + "\n" + made.machines)},
            {"ONE.PAL", palette},
            {"ONE.CMP", shades},
            {"WALL.BM", makeTexture(8, kWallPaint)},
            {"FLOOR.BM", makeTexture(64, kFloorPaint)},
            {"CEILING.BM", makeTexture(64, kCeilingPaint)},
            {"SKY.BM", makeTexture(64, kSkyPaint)},
            {"TOP.BM", makeTexture(8, kTopPaint)},
            {"BOTTOM.BM", makeTexture(8, kBottomPaint)},
            {"SIGN.BM", made.isSwitch ? makeSwitch(kSignPaint, kLitPaint) : makeTexture(8, kSignPaint)},
            {"FENCE.BM", makeTexture(64, kFencePaint, true)},
            {"LIT.BM", makeTexture(64, kLitPaint)},
            {"LAMP.FME", makeLamp(20, kLampPaint)},
            {"BOX.3DO", bytesOf(box)}};
}

} // namespace reluva::test
