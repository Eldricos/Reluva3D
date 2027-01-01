// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The engine's own art, drawn here for it: a tileset and the sprites,
// in the 16 colours of the EGA (and a skin tone), for games that bring
// none of their own. Textures are drawn from rules, faces and figures
// from character grids: one character a pixel, '.' for none.

#include "engines/platformer/render/art.h"

#include "engines/platformer/formats/level.h"
#include "engines/platformer/game/objects.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <string>

namespace reluva::platformer {

namespace {

constexpr int kTilesAcross = 16;

// A few pixels' worth of the same noise wherever it's asked for, so the
// art is the same each time it's drawn.
uint32_t noise(int x, int y, int seed) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(seed) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

// Drawing into one cell of a picture: a tile, or a sprite's frame.
class Painter {
public:
    Painter(image::Image &img, int left, int top, int w, int h) : _img(img), _left(left), _top(top), _w(w), _h(h) {}

    int w() const { return _w; }
    int h() const { return _h; }

    void set(int x, int y, char code) {
        if (code == '.' || code == ' ' || x < 0 || y < 0 || x >= _w || y >= _h)
            return;
        uint8_t *p = _img.pixel(_left + x, _top + y);
        const Color c = artColor(code);
        p[0] = c.r;
        p[1] = c.g;
        p[2] = c.b;
        p[3] = 255;
    }
    void rect(int x, int y, int w, int h, char code) {
        for (int j = y; j < y + h; ++j)
            for (int i = x; i < x + w; ++i)
                set(i, j, code);
    }
    void fill(char code) { rect(0, 0, _w, _h, code); }
    // Rows of characters, from (x, y); `mirror` reads each row right to left.
    void grid(int x, int y, std::initializer_list<const char *> rows, bool mirror = false) {
        int j = 0;
        for (const char *row : rows) {
            const int n = int(std::strlen(row));
            for (int i = 0; i < n; ++i)
                set(x + i, y + j, row[mirror ? n - 1 - i : i]);
            ++j;
        }
    }
    void each(const std::function<char(int, int)> &pick) {
        for (int y = 0; y < _h; ++y)
            for (int x = 0; x < _w; ++x)
                set(x, y, pick(x, y));
    }

private:
    image::Image &_img;
    int _left;
    int _top;
    int _w;
    int _h;
};

// Textures.

char dirt(int x, int y, int seed) {
    const uint32_t n = noise(x, y, seed) % 100;
    return n < 10 ? 'r' : n < 16 ? 'K' : n < 19 ? 'Y' : 'y';
}

char rock(int x, int y, int seed, char base, char dark, char light) {
    const uint32_t n = noise(x / 2, y / 2, seed) % 100;
    return n < 18 ? dark : n < 26 ? light : base;
}

void grassTop(Painter &p, int seed) {
    p.each([&](int x, int y) { return dirt(x, y, seed); });
    for (int x = 0; x < 16; ++x) {
        const int depth = 3 + int(noise(x, 0, seed) % 3);
        for (int y = 0; y < depth; ++y)
            p.set(x, y, y == 0 ? 'G' : (noise(x, y, seed + 1) % 3 == 0 ? 'G' : 'g'));
        p.set(x, depth, 'k');
    }
}

void stoneBlock(Painter &p) {
    p.fill('W');
    for (int x = 0; x < 16; ++x) {
        p.set(x, 7, 'K');
        p.set(x, 15, 'K');
        p.set(x, 0, 'w');
        p.set(x, 8, 'w');
    }
    for (int y = 0; y < 8; ++y) {
        p.set(15, y, 'K');
        p.set(0, y, 'w');
        p.set(7, y + 8, 'K');
        p.set(8, y + 8, 'w');
    }
    p.set(4, 3, 'K');
    p.set(11, 11, 'K');
    p.set(3, 12, 'K');
}

void brick(Painter &p, char base, char light, char mortar) {
    p.fill(base);
    for (int row = 0; row < 4; ++row) {
        const int y = row * 4;
        for (int x = 0; x < 16; ++x) {
            p.set(x, y + 3, mortar);
            p.set(x, y, light);
        }
        const int joint = row % 2 ? 3 : 11;
        for (int j = 0; j < 4; ++j)
            p.set(joint, y + j, mortar);
    }
}

void metalPlate(Painter &p, char base, char light, char dark) {
    p.fill(base);
    for (int i = 0; i < 16; ++i) {
        p.set(i, 0, light);
        p.set(0, i, light);
        p.set(i, 15, dark);
        p.set(15, i, dark);
    }
    for (const int c : {3, 12})
        for (const int r : {3, 12})
            p.set(c, r, dark);
}

// A sloped floor: grass on dirt below the slope, nothing above it.
void slope(Painter &p, Slope s, bool rocky) {
    for (int x = 0; x < 16; ++x) {
        const int top = slopeHeight(s, x);
        for (int y = top; y < 16; ++y) {
            char c;
            if (rocky)
                c = y == top ? 'W' : rock(x, y, 7, 'K', 'k', 'W');
            else
                c = y == top ? 'G' : y < top + 3 ? 'g' : y == top + 3 ? 'k' : dirt(x, y, 3);
            p.set(x, y, c);
        }
    }
}

// A key colour's symbol, 7 pixels square, its top left at (x, y), in one colour; `hollow`, its edge alone.
void keySymbol(Painter &p, int x, int y, int colour, char code, bool hollow = false) {
    for (int j = 0; j < kKeySymbolSize; ++j)
        for (int i = 0; i < kKeySymbolSize; ++i)
            if (inKeySymbol(colour, i, j) &&
                !(hollow && inKeySymbol(colour, i - 1, j) && inKeySymbol(colour, i + 1, j) &&
                  inKeySymbol(colour, i, j - 1) && inKeySymbol(colour, i, j + 1)))
                p.set(x + i, y + j, code);
}

// A door of a key colour (-1 for none): bars across a crossbar, and the colour's symbol on a plate in the middle.
void door(Painter &p, char light, char dark, int colour) {
    p.fill('K');
    for (int x = 1; x < 16; x += 4) {
        p.rect(x, 0, 2, 16, light);
        p.rect(x + 2, 0, 1, 16, dark);
    }
    p.rect(0, 7, 16, 2, dark);
    if (colour < 0)
        return;
    p.rect(3, 3, 9, 9, 'k');
    keySymbol(p, 4, 4, colour, light);
}

void drawTiles(image::Image &img) {
    const auto at = [&](int index) {
        return Painter(img, (index % kTilesAcross) * kTileSize, (index / kTilesAcross) * kTileSize, kTileSize,
                       kTileSize);
    };
    {
        Painter p = at(tile::kGrass);
        grassTop(p, 1);
    }
    at(tile::kDirt).each([](int x, int y) { return dirt(x, y, 2); });
    {
        Painter p = at(tile::kDirtStones);
        p.each([](int x, int y) { return dirt(x, y, 4); });
        p.grid(2, 3, {".KKK.", "KWWwK", "KWWWK", ".KKK."});
        p.grid(9, 9, {".KKKK.", "KWwWWK", "KWWWWK", ".KKKK."});
    }
    {
        Painter p = at(tile::kGrassLeft);
        grassTop(p, 5);
        for (int y = 0; y < 12; ++y)
            for (int x = 0; x < 3 - y / 5; ++x)
                p.set(x, y, x == 0 ? 'G' : 'g');
    }
    {
        Painter p = at(tile::kGrassRight);
        grassTop(p, 6);
        for (int y = 0; y < 12; ++y)
            for (int x = 0; x < 3 - y / 5; ++x)
                p.set(15 - x, y, x == 0 ? 'k' : 'g');
    }
    {
        // A column's top, open both sides: the grass turned down each.
        Painter p = at(tile::kGrassBoth);
        grassTop(p, 9);
        for (int y = 0; y < 12; ++y)
            for (int x = 0; x < 3 - y / 5; ++x) {
                p.set(x, y, x == 0 ? 'G' : 'g');
                p.set(15 - x, y, x == 0 ? 'k' : 'g');
            }
    }
    {
        Painter p = at(tile::kStone);
        stoneBlock(p);
    }
    {
        Painter p = at(tile::kBrick);
        brick(p, 'r', 'R', 'K');
    }
    {
        Painter p = at(tile::kMetal);
        metalPlate(p, 'W', 'w', 'K');
    }
    {
        Painter p = at(tile::kCrate);
        p.fill('y');
        for (int i = 0; i < 16; ++i) {
            p.set(i, 0, 'Y');
            p.set(i, 15, 'k');
            p.set(0, i, 'Y');
            p.set(15, i, 'k');
            p.set(i, i, 'r');
            p.set(i, 7, 'k');
        }
    }
    at(tile::kPlank)
        .grid(0, 0,
              {"YYYYYYYYYYYYYYYY", "yyKyyyyyyyyyKyyy", "yyyyyyyyyyyyyyyy", "rrrrrrrrrrrrrrrr", ".k............k.",
               ".k............k."});
    at(tile::kGirder)
        .grid(0, 0,
              {"wwwwwwwwwwwwwwww", "WKWWWKWWWKWWWKWW", "WWKWKWWWKWKWWWKW", "WWWKWWWWWKWWWWWK", "KKKKKKKKKKKKKKKK"});
    at(tile::kCloud)
        .grid(0, 0,
              {"..wwww....wwww..", ".wwwwwwwwwwwwwww", "wwwwwwwwwwwwwwww", "wwwwwwwwwwwwwwww", "WwwwwwwwwwwwwwwW",
               ".WWwwwWWwwwwWWW.", "..CC.WWCCWW.CC..", ".........C......"});
    for (const int t : {tile::kPole, tile::kPoleTop, tile::kPoleBase}) {
        Painter p = at(t);
        p.rect(6, 0, 1, 16, 'W');
        p.rect(7, 0, 1, 16, 'w');
        p.rect(8, 0, 1, 16, 'W');
        p.rect(9, 0, 1, 16, 'K');
        if (t == tile::kPoleTop)
            p.grid(5, 0, {".YYY.", "YwYYy", "YYYYy", ".yyy."});
        if (t == tile::kPoleBase)
            p.grid(3, 13, {"..KKKKKK..", ".KWWWWWWK.", "KKKKKKKKKK"});
    }
    {
        Painter up = at(tile::kSlopeUp);
        slope(up, Slope::kUp, false);
        Painter down = at(tile::kSlopeDown);
        slope(down, Slope::kDown, false);
        Painter upLow = at(tile::kSlopeUpLow);
        slope(upLow, Slope::kUpLow, false);
        Painter upHigh = at(tile::kSlopeUpHigh);
        slope(upHigh, Slope::kUpHigh, false);
        Painter downHigh = at(tile::kSlopeDownHigh);
        slope(downHigh, Slope::kDownHigh, false);
        Painter downLow = at(tile::kSlopeDownLow);
        slope(downLow, Slope::kDownLow, false);
        Painter caveUp = at(tile::kCaveSlopeUp);
        slope(caveUp, Slope::kUp, true);
        Painter caveDown = at(tile::kCaveSlopeDown);
        slope(caveDown, Slope::kDown, true);
    }
    at(tile::kSpikes)
        .grid(0, 6,
              {"...k.......k....", "..kWk.....kWk...", "..kWk..k..kWk..k", ".kWwWkkWk.kWwWkW", ".kWwWkWwk.kWwWkW",
               "kWWwWKWwWkWWwWKW", "kWWwWKWwWkWWwWKW", "kWWWWKWWWkWWWWKW", "KKKKKKKKKKKKKKKK", "KKKKKKKKKKKKKKKK"});
    for (const int t : {tile::kLava, tile::kLava2}) {
        Painter p = at(t);
        const int shift = t == tile::kLava ? 0 : 4;
        p.each([&](int x, int y) {
            const int wave = ((x + shift) / 4) % 2;
            if (y < 2 + wave)
                return '.';
            if (y < 4 + wave)
                return 'Y';
            return noise(x, y, t) % 9 == 0 ? 'Y' : (noise(x, y, t + 1) % 3 == 0 ? 'R' : 'r');
        });
    }
    at(tile::kLavaDeep).each([](int x, int y) { return noise(x, y, 25) % 4 == 0 ? 'R' : 'r'; });
    at(tile::kIce).each([](int x, int y) {
        if (x == 15 || y == 15)
            return 'c';
        if (x == 0 || y == 0 || (x + y) % 11 == 0)
            return 'w';
        return 'C';
    });
    {
        for (int c = 0; c < kKeyColors; ++c) {
            Painter p = at(tile::kDoorRed + c);
            door(p, "RBGY"[c], "rbgy"[c], c);
        }
        Painter plain = at(tile::kDoorPlain);
        door(plain, 'W', 'K', -1);
    }

    // Behind.
    at(tile::kCave).each([](int x, int y) { return rock(x, y, 32, 'k', 'K', 'k'); });
    at(tile::kCave2).each([](int x, int y) {
        if ((x == 5 && y > 4 && y < 10) || (y == 7 && x > 2 && x < 8))
            return 'B';
        return rock(x, y, 33, 'k', 'K', 'k');
    });
    {
        Painter p = at(tile::kWallBrick);
        brick(p, 'y', 'r', 'k');
    }
    {
        Painter p = at(tile::kWindow);
        brick(p, 'y', 'r', 'k');
        p.rect(3, 2, 10, 11, 'k');
        p.rect(4, 3, 8, 9, 'b');
        p.rect(4, 3, 3, 3, 'C');
        p.rect(7, 3, 1, 9, 'k');
        p.rect(4, 7, 8, 1, 'k');
    }
    at(tile::kStars).each([](int x, int y) {
        const uint32_t n = noise(x, y, 36) % 160;
        return n == 0 ? 'w' : n == 1 ? 'W' : n == 2 ? 'B' : 'k';
    });
    at(tile::kStars2).each([](int x, int y) {
        if ((x == 8 && y >= 6 && y <= 10) || (y == 8 && x >= 6 && x <= 10))
            return (x == 8 && y == 8) ? 'w' : 'W';
        return noise(x, y, 37) % 120 == 0 ? 'W' : 'k';
    });
    at(tile::kTrunk).each([](int x, int y) {
        if (x < 3 || x > 12)
            return '.';
        if (x == 3 || x == 12)
            return 'k';
        return noise(x, y / 3, 38) % 4 == 0 ? 'r' : 'y';
    });
    at(tile::kLeaves).each([](int x, int y) {
        const uint32_t n = noise(x / 2, y / 2, 39) % 10;
        return n == 0 ? 'k' : n < 4 ? 'G' : 'g';
    });
    at(tile::kBush)
        .grid(0, 4,
              {"....gggg..ggg...", "..ggGGggggGGgg..", ".gGGggggGGggggg.", "gGggggGggggGgggg", "ggggGgggggggGggg",
               "gggggggGgggggggg", "ggGgggggggGggggg", "gggggggggggggggg", "kgggggggggggggk.", "kkggggggggggkkk.",
               "..kkkkkkkkkkk...", "................"});
    at(tile::kFlowers)
        .grid(0, 9,
              {"..R.......Y.....", ".RYR.....YwY..R.", "..R...M...Y..RYR", "..g..MYM..g...R.", ".gg...M..gg...g.",
               "g.gg..g.g.g..gg.", "gGgggggGgggggGgg"});
    at(tile::kFence)
        .grid(0, 4,
              {".Y......Y......Y", "YyY....YyY....Yy", "YyY....YyY....Yy", "YYYYYYYYYYYYYYYY", "yyyyyyyyyyyyyyyy",
               "YyY....YyY....Yy", "YyY....YyY....Yy", "YyY....YyY....Yy", "YYYYYYYYYYYYYYYY", "yyyyyyyyyyyyyyyy",
               "YyY....YyY....Yy", "kyk....kyk....ky"});
    at(tile::kTallGrass)
        .grid(0, 6,
              {"...G.......G....", "..G.G..G..G.G...", "..G.G.G.G.G..G..", ".gG.GgG.GgG..G.G", ".g.gGg.gGg.g.gGg",
               "gg.ggg.ggg.gggg.", "gGgggGggggGgggGg", "gggggggggggggggg", "gggggggggggggggg", "gggggggggggggggg"});
    {
        Painter p = at(tile::kPanel);
        metalPlate(p, 'K', 'W', 'k');
    }
    at(tile::kPipeAcross)
        .grid(0, 4,
              {"KKKKKKKKKKKKKKKK", "wwwwwwwwwwwwwwww", "WWWWWWWWWWWWWWWW", "WWWWWWWKWWWWWWWW", "KKKKKKKKKKKKKKKK",
               "kkkkkkkkkkkkkkkk"});
    at(tile::kPipeDown).each([](int x, int) {
        return x == 5 ? 'K' : x == 6 ? 'w' : x == 7 || x == 8 ? 'W' : x == 9 ? 'K' : x == 10 ? 'k' : '.';
    });
    for (const int t : {tile::kLamp, tile::kLamp2}) {
        const bool on = t == tile::kLamp;
        Painter p = at(t);
        p.rect(7, 0, 2, 5, 'K');
        p.grid(4, 5, {"..KKKK..", ".KWWWWK.", "KWWWWWWK"});
        const char glass = on ? 'Y' : 'y';
        p.grid(5, 8, {std::string(6, glass).c_str(), std::string(6, glass).c_str()});
        p.grid(6, 10, {std::string(4, glass).c_str()});
        if (on)
            p.grid(4, 11, {"Y.Y..Y.Y", "..Y..Y.."});
    }
    at(tile::kBridge).grid(0, 0, {"WyyyWyyyWyyyWyyy", "YYYYYYYYYYYYYYYY", "yyyyyyyyyyyyyyyy", "kkkkkkkkkkkkkkkk"});
    at(tile::kChain).each([](int x, int y) {
        const int link = y % 6;
        if (link < 3)
            return (x == 6 || x == 9) && link > 0 ? 'W' : (x >= 6 && x <= 9 && (link == 0)) ? 'W' : '.';
        return x == 7 || x == 8 ? 'K' : '.';
    });
    at(tile::kMushroom)
        .grid(0, 2,
              {".....rrrrrr.....", "...rrRRrrwwrr...", "..rrwwrrrrwwrrr.", ".rrrwwrrRRrrrrrr", ".rrrrrrrrrrrwwrr",
               "rrwwrrrrrrrrwwrr", "kkkkkkkkkkkkkkkk", ".....wwwwww.....", ".....wwwwWW.....", ".....wwwwWW.....",
               ".....wwwwWW.....", "....gwwwwWWg....", "...ggggggggggg.."});
    at(tile::kCrystal)
        .grid(0, 3,
              {".......M........", "......MmM.......", "..C...MwM...C...", ".CwC..MmM..CwC..", ".CwC.MmmmM.CwC..",
               ".CcC.MwmmM.CcC..", "CwccCMwmmMCwccC.", "CwccCMmmmMCwccC.", "CccccMmmmmCcccC.", "kkkkkkkkkkkkkkkk"});
    for (const int t : {tile::kTorch, tile::kTorch2}) {
        Painter p = at(t);
        if (t == tile::kTorch)
            p.grid(5, 1, {"...Y..", "..YRY.", ".YRRY.", ".YRwRY", "..YwY.", "..YY.."});
        else
            p.grid(5, 1, {"..Y...", ".YRY..", ".YRRY.", "YRwRY.", ".YwY..", "..YY.."});
        p.grid(5, 7, {".kyyk.", ".kyyk.", "..yy..", "..yy..", "..yy..", ".KKKK.", "..KK.."});
    }
    at(tile::kHill).each([](int x, int y) { return noise(x, y, 55) % 11 == 0 ? 'G' : 'g'; });
    at(tile::kHillTop).each([](int x, int y) {
        const int dx = x - 8;
        const int top = 6 + dx * dx / 10;
        if (y < top - 3)
            return '.';
        if (y < top)
            return 'G';
        return noise(x, y, 56) % 11 == 0 ? 'G' : 'g';
    });
    at(tile::kCaveFloor).each([](int x, int y) {
        if (y == 0)
            return 'W';
        if (y == 1)
            return noise(x, y, 57) % 3 ? 'W' : 'K';
        return rock(x, y, 57, 'K', 'k', 'W');
    });
    at(tile::kCaveRock).each([](int x, int y) { return rock(x, y, 58, 'K', 'k', 'W'); });
    // The floor's ends: its top edge turned down the open side, the corner cut round.
    for (const int t : {tile::kCaveFloorLeft, tile::kCaveFloorRight}) {
        const bool left = t == tile::kCaveFloorLeft;
        at(t).each([&](int x, int y) {
            const int side = left ? x : 15 - x;
            if ((side == 0 && y < 2) || (side == 1 && y == 0))
                return '.';
            if (y == 0 || side == 0 || (side == 1 && y < 3))
                return 'W';
            if (y == 1 || side == 1)
                return noise(x, y, t) % 3 ? 'W' : 'K';
            return rock(x, y, 57, 'K', 'k', 'W');
        });
    }

    // The world map's, from above.
    at(tile::kMapGrass).each([](int x, int y) { return noise(x, y, 64) % 13 == 0 ? 'G' : 'g'; });
    at(tile::kMapPath).each([](int x, int y) { return noise(x, y, 65) % 9 == 0 ? 'r' : 'y'; });
    for (const int t : {tile::kMapWater, tile::kMapWater2}) {
        const int shift = t == tile::kMapWater ? 0 : 4;
        at(t).each([&](int x, int y) {
            const int band = (y + 2) % 8;
            const int along = (x + shift + (y / 8) * 5) % 8;
            return band == 0 && along < 4 ? 'B' : 'b';
        });
    }
    {
        Painter p = at(tile::kMapTree);
        p.each([](int x, int y) { return noise(x, y, 64) % 13 == 0 ? 'G' : 'g'; });
        p.grid(1, 0,
               {"....kkkkkk....", "..kkGGgGGgkk..", ".kGGgGGGggGgk.", ".kGgGGgGGGggk.", "kGGGgGGGgGGggk",
                "kgGGGgGGGGggk.", "kGgGGGgGGgggk.", ".kggGGggGgggk.", ".kggggggggggk.", "..kkggggggkk..",
                "....kkyykk....", ".....kyyk.....", ".....kyyk.....", "....gkkkkg...."});
    }
    {
        Painter p = at(tile::kMapRock);
        p.each([](int x, int y) { return noise(x, y, 64) % 13 == 0 ? 'G' : 'g'; });
        p.grid(1, 3,
               {"....KKKKKK....", "..KKWWWWWWKK..", ".KWWwwWWWWWWK.", "KWWwwWWWWWWWWK", "KWWWWWWWWWWKWK",
                "KWWWWWWWWWKKWK", "KKWWWWWWWKKKK.", ".KKKKKKKKKKKk.", "..kkkkkkkkkk.."});
    }
    at(tile::kMapSand).each([](int x, int y) { return noise(x, y, 70) % 8 == 0 ? 'y' : 'Y'; });
    at(tile::kMapBridge).each([](int x, int y) {
        if (y == 0 || y == 15)
            return 'k';
        if (y == 1 || y == 14)
            return 'r';
        return x % 4 == 3 ? 'r' : (x % 4 == 0 ? 'Y' : 'y');
    });
    {
        Painter p = at(tile::kMapFlowers);
        p.each([](int x, int y) { return noise(x, y, 64) % 13 == 0 ? 'G' : 'g'; });
        p.grid(1, 1,
               {".R.....Y...", "RYR...YwY..", ".R.....Y...", ".....M.....", "....MYM...R", ".....M...RYR",
                "..Y.......R.", ".YwY...R....", "..Y...RYR...", ".......R...."});
    }
    {
        Painter p = at(tile::kMapHill);
        p.each([](int x, int y) { return noise(x, y, 64) % 13 == 0 ? 'G' : 'g'; });
        p.grid(0, 1,
               {".......k........", "......kwk.......", ".....kwwWk......", "....kwwWWWk.....", "....kWWyWWk.....",
                "...kWyyyyWWk....", "..kWyyyyyyyWk...", "..kyyyyyyyyyyk..", ".kyyyryyyyryyyk.", ".kyyyyyyyyyyyyk.",
                "kyyryyyyyyyyryyk", "kyyyyyyryyyyyyyk", "kkkkkkkkkkkkkkkk"});
    }
    {
        Painter p = at(tile::kMapFence);
        p.each([](int x, int y) { return noise(x, y, 64) % 13 == 0 ? 'G' : 'g'; });
        p.rect(0, 6, 16, 2, 'Y');
        p.rect(0, 8, 16, 1, 'y');
        for (const int x : {1, 7, 13})
            p.grid(x, 4, {"kYk", "kYk", "kYk", "kYk", "kyk", "kyk", "kkk"});
    }
    {
        Painter p = at(tile::kMapGate);
        p.each([](int x, int y) { return noise(x, y, 65) % 9 == 0 ? 'r' : 'y'; });
        p.grid(0, 4, {"kkkkkkkkkkkkkkkk", "kRRRRwwwwRRRRwwk", "kRRRRwwwwRRRRwwk", "kkkkkkkkkkkkkkkk"});
        p.grid(0, 8, {"kKk..........kKk", "kWk..........kWk", "kWk..........kWk", "kKk..........kKk"});
    }

    // The moon base's.
    {
        Painter p = at(tile::kBaseFloor);
        metalPlate(p, 'W', 'w', 'K');
        p.rect(0, 0, 16, 2, 'w');
        for (int x = 0; x < 16; x += 4)
            p.rect(x, 2, 2, 1, 'Y');
    }
    // The floor's ends: a striped post at the open side.
    for (const int t : {tile::kBaseFloorLeft, tile::kBaseFloorRight}) {
        Painter p = at(t);
        metalPlate(p, 'W', 'w', 'K');
        p.rect(0, 0, 16, 2, 'w');
        for (int x = 0; x < 16; x += 4)
            p.rect(x, 2, 2, 1, 'Y');
        const int x = t == tile::kBaseFloorLeft ? 0 : 13;
        for (int y = 0; y < 16; ++y)
            p.rect(x, y, 3, 1, (y / 3) % 2 ? 'k' : 'Y');
    }
    {
        Painter p = at(tile::kBaseBlock);
        metalPlate(p, 'K', 'W', 'k');
        p.rect(4, 6, 8, 4, 'b');
        p.rect(5, 7, 2, 2, 'B');
    }
    at(tile::kBaseWall).each([](int x, int y) {
        if (y % 16 == 0 || x % 16 == 0)
            return 'B';
        if (y % 16 == 15 || x % 16 == 15)
            return 'k';
        return (x == 4 || x == 11) && (y == 4 || y == 11) ? 'k' : 'b';
    });
    at(tile::kBaseStripe).each([](int x, int y) {
        if (y == 0 || y == 15)
            return 'K';
        return ((x + y) / 4) % 2 ? 'k' : 'Y';
    });
    at(tile::kBaseLedge)
        .grid(0, 0,
              {"wwwwwwwwwwwwwwww", "WWWWWWWWWWWWWWWW", "YkYkYkYkYkYkYkYk", "KKKKKKKKKKKKKKKK", "..K..........K..",
               "..K..........K.."});
    at(tile::kBaseGrate).each([](int x, int y) { return x % 4 == 0 || y % 4 == 0 ? 'K' : 'k'; });
    for (const int t : {tile::kBaseScreen, tile::kBaseScreen2}) {
        Painter p = at(t);
        metalPlate(p, 'K', 'W', 'k');
        p.rect(2, 2, 12, 10, 'k');
        const int seed = t == tile::kBaseScreen ? 3 : 9;
        for (int row = 0; row < 4; ++row) {
            const int len = 3 + int(noise(row, 0, seed) % 8);
            p.rect(3, 3 + row * 2, len, 1, 'G');
        }
        p.rect(3, 13, 2, 1, t == tile::kBaseScreen ? 'R' : 'G');
    }
    {
        Painter p = at(tile::kBaseWindow);
        metalPlate(p, 'K', 'W', 'k');
        p.rect(2, 2, 12, 12, 'k');
        p.set(5, 4, 'w');
        p.set(11, 7, 'W');
        p.set(7, 11, 'w');
        p.grid(8, 8, {".BB", "BBC", "BCC"});
    }
    at(tile::kMoonRock).each([](int x, int y) {
        const int cx = x - 10;
        const int cy = y - 5;
        if (cx * cx + cy * cy < 7)
            return cy < 0 ? 'K' : 'w';
        return rock(x, y, 89, 'W', 'K', 'w');
    });
    at(tile::kMoonSurface).each([](int x, int y) {
        if (y == 0)
            return 'w';
        return rock(x, y, 90, 'W', 'K', 'w');
    });
    {
        Painter up = at(tile::kBaseSlopeUp);
        Painter down = at(tile::kBaseSlopeDown);
        for (Painter *p : {&up, &down}) {
            const Slope s = p == &up ? Slope::kUp : Slope::kDown;
            for (int x = 0; x < 16; ++x) {
                const int top = slopeHeight(s, x);
                for (int y = top; y < 16; ++y)
                    p->set(x, y, y == top ? 'w' : y == top + 1 ? 'Y' : 'W');
            }
        }
    }

    // That do more.
    for (const int t : {tile::kConveyorLeft, tile::kConveyorLeft2, tile::kConveyorRight, tile::kConveyorRight2}) {
        Painter p = at(t);
        const bool left = t == tile::kConveyorLeft || t == tile::kConveyorLeft2;
        const int shift = t == tile::kConveyorLeft2 || t == tile::kConveyorRight2 ? 2 : 0;
        p.fill('k');
        p.rect(0, 0, 16, 1, 'W');
        // Chevrons pointing the way it carries, each frame a step along.
        for (int y = 1; y < 6; ++y)
            for (int x = 0; x < 16; ++x) {
                const int bend = y < 3 ? y : 5 - y;
                const int along = left ? x + bend + shift : x - bend - shift + 16;
                p.set(x, y, along % 4 < 2 ? 'Y' : 'K');
            }
        p.rect(0, 6, 16, 1, 'W');
        for (const int cx : {4, 11})
            p.grid(cx - 3, 8, {"..WW..", ".WKKW.", "WKwkKW", "WKkwKW", ".WKKW.", "..WW.."});
        p.rect(0, 15, 16, 1, 'K');
    }
    at(tile::kSpring)
        .grid(0, 0,
              {"RRRRRRRRRRRRRRRR", "rrrrrrrrrrrrrrrr", "..kkkkkkkkkkkk..", "...WWWWWWWWWW...", "....KK....KK....",
               "...WWWWWWWWWW...", "....KK....KK....", "...WWWWWWWWWW...", "....KK....KK....", "...WWWWWWWWWW...",
               "....KK....KK....", "...WWWWWWWWWW...", "..kkkkkkkkkkkk..", "KKKKKKKKKKKKKKKK", "KWWWWWWWWWWWWWWK",
               "KKKKKKKKKKKKKKKK"});
    // Every other pixel clear, so that what's in it shows through.
    for (const int t : {tile::kWater, tile::kWater2}) {
        const int shift = t == tile::kWater ? 0 : 4;
        at(t).each([&](int x, int y) {
            const int crest = (x + shift) % 8 < 4 ? 2 : 3;
            if (y < crest)
                return '.';
            if (y == crest)
                return (x + shift) % 8 == 1 ? 'w' : 'C';
            return (x + y) % 2 ? '.' : y == crest + 1 ? 'B' : 'b';
        });
    }
    at(tile::kWaterDeep).each([](int x, int y) { return (x + y) % 2 ? '.' : 'b'; });
    {
        Painter p = at(tile::kCrackedBrick);
        brick(p, 'r', 'R', 'K');
        p.grid(3, 1, {"k.....", ".k....", ".kk...", "...k..", "...k.k", "....k.", "...k..", "..k...", "..k..."});
        p.grid(9, 8, {"....k", "...k.", "..kk.", ".k...", "k...."});
    }
    {
        Painter p = at(tile::kCrackedRock);
        p.each([](int x, int y) { return rock(x, y, 58, 'K', 'k', 'W'); });
        p.grid(2, 2, {"w.......", ".k......", ".kk.....", "...k....", "...kkw..", "......k.", ".......k"});
        p.grid(8, 9, {"...k..", "..k...", ".kk...", "k.....", "......"});
    }
    at(tile::kSecretDirt).each([](int x, int y) { return dirt(x, y, 2); });
    {
        Painter p = at(tile::kSecretStone);
        stoneBlock(p);
    }
    // Two rails and three rungs, the wood's grain in the rails; see-through between them.
    at(tile::kLadder).each([](int x, int y) {
        if (x == 2 || x == 13)
            return 'k';
        if (x == 3 || x == 12)
            return y % 5 == 0 ? 'y' : 'Y';
        if (x > 3 && x < 12 && (y % 5 == 2 || y % 5 == 3))
            return y % 5 == 2 ? 'Y' : 'y';
        return '.';
    });
    // A vine: two strands twisting about the middle, leaves off them; its end, the strands coming to a point.
    for (const int t : {tile::kVine, tile::kVineEnd})
        at(t).each([t](int x, int y) {
            const int bend = (y / 2) % 4;
            const int left = 6 + (bend == 1 || bend == 2 ? 1 : 0);
            const int right = 9 - (bend == 1 || bend == 2 ? 1 : 0);
            if (t == tile::kVineEnd && y > 11)
                return y < 15 && x == 7 + (y % 2) ? 'g' : '.';
            if (x == left || x == right)
                return y % 3 == 0 ? 'G' : 'g';
            if (y % 8 == 3 && (x == 3 || x == 4 || x == 5))
                return x == 3 ? 'G' : 'g';
            if (y % 8 == 7 && (x == 10 || x == 11 || x == 12))
                return x == 12 ? 'G' : 'g';
            return '.';
        });
    // Polished metal, lines of shine across it: nothing holds to it.
    at(tile::kSlickWall).each([](int x, int y) {
        if (x == 0 || y == 0)
            return 'W';
        if (x == 15 || y == 15)
            return 'K';
        return (x + y) % 7 == 0 ? 'w' : (x + y) % 7 == 1 ? 'W' : 'C';
    });
}

void describeTiles(std::vector<TileInfo> &info) {
    const auto set = [&](int t, uint8_t solid, Slope slope = Slope::kNone, TileKind kind = TileKind::kNone) {
        info[size_t(t)].solid = solid;
        info[size_t(t)].slope = slope;
        info[size_t(t)].kind = kind;
    };
    for (const int t :
         {tile::kGrass,         tile::kDirt,          tile::kDirtStones, tile::kGrassLeft,     tile::kGrassRight,
          tile::kStone,         tile::kBrick,         tile::kMetal,      tile::kCrate,         tile::kDoorRed,
          tile::kDoorBlue,      tile::kDoorGreen,     tile::kDoorYellow, tile::kDoorPlain,     tile::kCaveFloor,
          tile::kCaveRock,      tile::kBaseFloor,     tile::kBaseBlock,  tile::kBaseStripe,    tile::kMoonRock,
          tile::kMoonSurface,   tile::kSpring,        tile::kGrassBoth,  tile::kCaveFloorLeft, tile::kCaveFloorRight,
          tile::kBaseFloorLeft, tile::kBaseFloorRight})
        set(t, side::kAll);
    set(tile::kIce, side::kAll, Slope::kNone, TileKind::kIce);
    for (const int t : {tile::kPlank, tile::kGirder, tile::kCloud, tile::kBridge, tile::kBaseLedge})
        set(t, side::kTop);
    set(tile::kSlopeUp, side::kTop, Slope::kUp);
    set(tile::kSlopeDown, side::kTop, Slope::kDown);
    set(tile::kSlopeUpLow, side::kTop, Slope::kUpLow);
    set(tile::kSlopeUpHigh, side::kTop, Slope::kUpHigh);
    set(tile::kSlopeDownHigh, side::kTop, Slope::kDownHigh);
    set(tile::kSlopeDownLow, side::kTop, Slope::kDownLow);
    set(tile::kCaveSlopeUp, side::kTop, Slope::kUp);
    set(tile::kCaveSlopeDown, side::kTop, Slope::kDown);
    set(tile::kBaseSlopeUp, side::kTop, Slope::kUp);
    set(tile::kBaseSlopeDown, side::kTop, Slope::kDown);
    for (const int t : {tile::kPole, tile::kPoleTop, tile::kPoleBase})
        set(t, 0, Slope::kNone, TileKind::kPole);
    for (const int t : {tile::kSpikes, tile::kLava, tile::kLava2, tile::kLavaDeep})
        set(t, 0, Slope::kNone, TileKind::kHazard);
    // From above, anything solid at all is in the way.
    for (const int t : {tile::kMapWater, tile::kMapWater2, tile::kMapTree, tile::kMapRock, tile::kMapHill,
                        tile::kMapFence, tile::kMapGate})
        set(t, side::kAll);
    for (const int t : {tile::kConveyorLeft, tile::kConveyorLeft2})
        set(t, side::kAll, Slope::kNone, TileKind::kConveyorLeft);
    for (const int t : {tile::kConveyorRight, tile::kConveyorRight2})
        set(t, side::kAll, Slope::kNone, TileKind::kConveyorRight);
    info[tile::kSpring].kind = TileKind::kSpring;
    for (const int t : {tile::kWater, tile::kWater2, tile::kWaterDeep}) {
        set(t, 0, Slope::kNone, TileKind::kWater);
        info[size_t(t)].front = true;
    }
    for (const int t : {tile::kCrackedBrick, tile::kCrackedRock})
        set(t, side::kAll, Slope::kNone, TileKind::kBreakable);
    set(tile::kLadder, 0, Slope::kNone, TileKind::kLadder);
    for (const int t : {tile::kVine, tile::kVineEnd})
        set(t, 0, Slope::kNone, TileKind::kVine);
    set(tile::kSlickWall, side::kAll, Slope::kNone, TileKind::kSlick);
    info[tile::kSecretDirt].front = true;
    info[tile::kSecretStone].front = true;
    info[tile::kBush].front = true;
    info[tile::kTallGrass].front = true;
    const auto anim = [&](int a, int b, int ticks) {
        info[size_t(a)].animNext = b;
        info[size_t(a)].animTicks = ticks;
        info[size_t(b)].animNext = a;
        info[size_t(b)].animTicks = ticks;
    };
    // What lights a dark level: lava, flames and lamps, and the glowing crystals a little.
    for (const int t : {tile::kLava, tile::kLava2, tile::kLavaDeep})
        info[size_t(t)].light = 40;
    info[tile::kTorch].light = info[tile::kTorch2].light = 56;
    info[tile::kLamp].light = info[tile::kLamp2].light = 48;
    info[tile::kCrystal].light = 24;
    anim(tile::kLava, tile::kLava2, 14);
    anim(tile::kLamp, tile::kLamp2, 40);
    anim(tile::kTorch, tile::kTorch2, 8);
    anim(tile::kMapWater, tile::kMapWater2, 30);
    anim(tile::kBaseScreen, tile::kBaseScreen2, 45);
    anim(tile::kConveyorLeft, tile::kConveyorLeft2, 6);
    anim(tile::kConveyorRight, tile::kConveyorRight2, 6);
    anim(tile::kWater, tile::kWater2, 30);
}

// Sprites. Each frame in a 32x32 cell of the sheet, 16 cells a row.
constexpr int kCell = 32;
constexpr int kCellsAcross = 16;

class SheetBuilder {
public:
    explicit SheetBuilder(SpriteSheet &sheet) : _sheet(sheet) {
        _sheet.image.w = kCell * kCellsAcross;
        _sheet.image.h = kCell * 8;
        _sheet.image.rgba.assign(size_t(_sheet.image.w) * size_t(_sheet.image.h) * 4, 0);
    }
    // A frame `w` x `h` with its handle at the middle of its bottom, drawn by `paint`.
    Painter add(const std::string &name, int w, int h, int handleX = -1, int handleY = -1) {
        const int x = (_next % kCellsAcross) * kCell;
        const int y = (_next / kCellsAcross) * kCell;
        ++_next;
        // A row more of cells once those there are full, below the rest, which keep their places.
        if (y + kCell > _sheet.image.h) {
            _sheet.image.h = y + kCell;
            _sheet.image.rgba.resize(size_t(_sheet.image.w) * size_t(_sheet.image.h) * 4, 0);
        }
        _sheet.frames[name] = {x, y, w, h, handleX < 0 ? w / 2 : handleX, handleY < 0 ? h : handleY};
        return Painter(_sheet.image, x, y, w, h);
    }

private:
    SpriteSheet &_sheet;
    int _next = 0;
};

// The hero, facing right: messy hair, goggles, a teal jacket, blue
// trousers and red boots. Rows 0-8 the head.
const std::initializer_list<const char *> kHead = {
    "....yyyyyy......", "..yyyyyyyyyy....", ".yyyyyyyyyyyy...", ".yykkkkkkkkkk...", ".yykCCkkkCCkk...",
    "..ysssssssssk...", "..yssssskssks...", "...ssssssssss...", "....sssrrsss....",
};
const std::initializer_list<const char *> kHeadUp = {
    "....yyyyyy......", "..yyyyyyyyyy....", ".yyyyyyyyyyyy...", ".yykkkkkkkkkk...", ".yykCCkkkCCkk...",
    "..ysssskssksk...", "..ysssssssssk...", "...ssssssssss...", "....ssssssss....",
};
const std::initializer_list<const char *> kHeadDown = {
    "....yyyyyy......", "..yyyyyyyyyy....", ".yyyyyyyyyyyy...", ".yykkkkkkkkkk...", ".yykCCkkkCCkk...",
    "..ysssssssssk...", "..ysssssssssk...", "...sssskssks....", "....ssssrsss....",
};
const std::initializer_list<const char *> kBackHead = {
    "....yyyyyy......", "..yyyyyyyyyy....", ".yyyyyyyyyyyy...", ".yykkkkkkkkky...", ".yyyyyyyyyyyy...",
    "..yyyyyyyyyyy...", "..yyyyyyyyyyy...", "...syyyyyyys....", "....ssssssss....",
};
// Rows 9-15: the jacket and arms.
const std::initializer_list<const char *> kBody = {
    "....cccccc......", "...cCCcccCc.....", "..ccCcccccCcc...", "..scCcccccCcs...",
    "..sscccccccss...", "....cccccccc....", "....kkkkkkkk....",
};
const std::initializer_list<const char *> kBodyShoot = {
    "....cccccc......", "...cCCccccCcccKK", "..ccCcccccsssWWK", "..scCcccccc..KK.",
    "..sscccccccc....", "....cccccccc....", "....kkkkkkkk....",
};
const std::initializer_list<const char *> kBodyUp = {
    "....cccccc..KK..", "...cCCcccCcsWK..", "..ccCcccccCs....", "..scCcccccCc....",
    "..sscccccccc....", "....cccccccc....", "....kkkkkkkk....",
};
const std::initializer_list<const char *> kBodyDown = {
    "....cccccc......", "...cCCcccCcc....", "..ccCcccccCcs...", "..scCcccccCsK...",
    "..sscccccccWK...", "....ccccccKKc...", "....kkkkkkkk....",
};
const std::initializer_list<const char *> kBodyArmsUp = {
    "...ccccccc......", "..cCCcccCcc.....", "..cCcccccCc.....", "...cCcccccc.....",
    "....ccccccc.....", "....ccccccc.....", "....kkkkkkk.....",
};
// Rows 16-23: the legs.
const std::initializer_list<const char *> kLegsStand = {
    "....bbbbbbbb....", "....bbbbbbbb....", "....bbb..bbb....", "....bbb..bbb....",
    "....bbb..bbb....", "...rrrr..rrrr...", "...rrrRr.rrrRr..", "...kkkkk.kkkkk..",
};
const std::initializer_list<const char *> kLegsWalk1 = {
    "....bbbbbbbb....", "....bbbbbbbbb...", "...bbb....bbb...", "..bbb......bbb..",
    "..bbb......bbb..", ".rrrr......rrrr.", ".rrrRr.....rrrRr", ".kkkkk.....kkkkk",
};
const std::initializer_list<const char *> kLegsWalk2 = {
    "....bbbbbbbb....", "....bbbbbbbb....", "....bbbbbbb.....", ".....bbbbbb.....",
    ".....bbbbb......", "....rrrrrr......", "....rrrrRrr.....", "....kkkkkkk.....",
};
const std::initializer_list<const char *> kLegsJump = {
    "....bbbbbbbb....", "...bbbbbbbbbb...", "..bbbb....bbbb..", "..rrrr....bbbb..",
    "..rrrRr...rrrr..", "..kkkkk...rrrRr.", "..........kkkkk.", "................",
};
const std::initializer_list<const char *> kLegsClimb = {
    "....bbbbbbb.....", "....bbbbbbb.....", "...bbb...bbb....", "...bbb...bbb....",
    "..rrrr....rrrr..", "..rrRr....rRrr..", "..kkkk....kkkk..", "................",
};

void hero(Painter &p, const std::initializer_list<const char *> &head, const std::initializer_list<const char *> &body,
          const std::initializer_list<const char *> &legs, int dy = 0) {
    p.grid(0, dy, head);
    p.grid(0, dy + 9, body);
    p.grid(0, dy + 16, legs);
}

void drawHero(SheetBuilder &b) {
    {
        Painter p = b.add("player.stand", 16, 24);
        hero(p, kHead, kBody, kLegsStand);
    }
    {
        Painter p = b.add("player.walk0", 16, 24);
        hero(p, kHead, kBody, kLegsWalk1);
    }
    {
        Painter p = b.add("player.walk1", 16, 24);
        hero(p, kHead, kBody, kLegsWalk2);
    }
    {
        Painter p = b.add("player.walk2", 16, 24);
        hero(p, kHead, kBody, kLegsWalk1, 0);
        p.grid(0, 16, {"....bbbbbbbb....", "....bbbbbbbbb..."});
    }
    {
        Painter p = b.add("player.walk3", 16, 24);
        hero(p, kHead, kBody, kLegsStand);
    }
    {
        Painter p = b.add("player.jump", 16, 24);
        hero(p, kHeadUp, kBodyUp, kLegsJump);
    }
    {
        Painter p = b.add("player.fall", 16, 24);
        hero(p, kHeadDown, kBody, kLegsJump);
        p.grid(0, 11, {".s............s.", ".s............s."});
    }
    {
        Painter p = b.add("player.shoot", 16, 24);
        hero(p, kHead, kBodyShoot, kLegsStand);
    }
    {
        Painter p = b.add("player.shootup", 16, 24, 8, 24);
        hero(p, kHeadUp, kBodyUp, kLegsStand);
        p.grid(11, 4, {"KK", "WK", "WK", "sK"});
    }
    {
        Painter p = b.add("player.shootdown", 16, 24);
        hero(p, kHeadDown, kBodyDown, kLegsJump);
    }
    {
        Painter p = b.add("player.lookup", 16, 24);
        hero(p, kHeadUp, kBody, kLegsStand);
    }
    {
        Painter p = b.add("player.lookdown", 16, 24);
        hero(p, kHeadDown, kBody, kLegsStand);
    }
    {
        Painter p = b.add("player.back", 16, 24);
        hero(p, kBackHead, kBodyArmsUp, kLegsStand);
    }
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("player.die" + std::to_string(i), 16, 24);
        hero(p, i ? kHeadUp : kHeadDown, kBodyArmsUp, kLegsJump);
        p.grid(0, 6, {i ? "....kk.kk......." : "....k.k.k.k....."});
        p.grid(1, 9, {"s.............s.", "s.............s."});
    }
    // On the pogo stick: its handle in front, its spring under the feet.
    for (int i = 0; i < 2; ++i) {
        const int h = 28;
        Painter p = b.add("player.pogo" + std::to_string(i), 16, h);
        const int lift = i ? 0 : 2;
        hero(p, kHeadUp, kBodyUp, kLegsClimb, lift);
        p.rect(11, 9 + lift, 1, 19 - lift, 'K');
        p.rect(12, 9 + lift, 1, 19 - lift, 'W');
        p.rect(9, 9 + lift, 5, 1, 'k');
        p.grid(9, 21, {"kkkkk"});
        if (i == 0)
            p.grid(10, 24, {"KWK", ".K.", "KWK", ".K."});
        else
            p.grid(10, 24, {"KWK", "KWK", "KWK", ".K."});
    }
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("player.pole" + std::to_string(i), 16, 24);
        p.grid(0, 0, kBackHead);
        p.grid(0, 9, kBodyArmsUp);
        p.grid(0, 16, kLegsClimb, i == 1);
        p.grid(3, i ? 0 : 2, {"ss.......ss"});
    }
    {
        Painter p = b.add("player.poleshoot", 16, 24);
        hero(p, kHead, kBodyShoot, kLegsClimb);
    }
    {
        Painter p = b.add("player.hang", 16, 24);
        p.grid(0, 2, kHeadUp);
        p.grid(0, 11, kBodyArmsUp);
        p.grid(0, 17, kLegsStand);
        p.grid(4, 0, {"sss...sss", "sss...sss"});
        p.grid(4, 2, {"c.......c", "c.......c"});
    }
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("player.climb" + std::to_string(i), 16, 24);
        p.grid(0, i ? 0 : 2, kHead);
        p.grid(0, i ? 9 : 11, kBodyArmsUp);
        p.grid(0, 16, kLegsClimb);
    }
    // The map's walker, seen from above at a slant.
    const std::initializer_list<const char *> kMapHead = {"....yyyyyy......", "...yyyyyyyy.....", "...ykCCkCCky....",
                                                          "...ysssssssy....", "....sskssks.....", ".....ssrss......"};
    for (int i = 0; i < 2; ++i) {
        Painter down = b.add("player.map.down" + std::to_string(i), 16, 16);
        down.grid(0, 0, kMapHead);
        down.grid(0, 6,
                  {"...ccccccccc....", "..sccCcccCccs...", "...ccccccccc....", "....bbbbbbb.....",
                   i ? "....bbb.bbb....." : "...bbb...bbb....", i ? "....rrr.rr......" : "...rrr...rrr....",
                   i ? "....kkk........." : "...kkk...kkk...."});
        Painter up = b.add("player.map.up" + std::to_string(i), 16, 16);
        up.grid(0, 0,
                {"....yyyyyy......", "...yyyyyyyy.....", "...ykkkkkkky....", "...yyyyyyyyy....", "....yyyyyyy.....",
                 ".....sssss......"});
        up.grid(0, 6,
                {"...ccccccccc....", "..sccccccccs....", "...ccccccccc....", "....bbbbbbb.....",
                 i ? "....bbb.bbb....." : "...bbb...bbb....", i ? "......rr.rrr...." : "...rrr...rrr....",
                 i ? ".........kkk...." : "...kkk...kkk...."});
        Painter sidePic = b.add("player.map.side" + std::to_string(i), 16, 16);
        sidePic.grid(0, 0,
                     {"....yyyyyy......", "...yyyyyyyy.....", "...yykkkkCCk....", "...yysssssss....",
                      "....ssssskss.....", ".....sssrs......"});
        sidePic.grid(0, 6,
                     {"....cccccc......", "....cCccccs.....", "....cccccc......", "....bbbbbb......",
                      i ? "...bbb..bbb....." : ".....bbbb.......", i ? "..rrr....rrr...." : ".....rrrr.......",
                      i ? "..kkk....kkk...." : ".....kkkk......."});
    }
}

void drawEnemies(SheetBuilder &b) {
    // The walker: a shelled beetle.
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("walker" + std::to_string(i), 16, 14);
        p.grid(0, 0,
               {".....mmmmmm.....", "...mmMMmmmmmm...", "..mMMmmmmMmmmm..", ".mMmmmmmMMmmmmm.", ".mmmmMmmmmmmmMmk",
                "mmmmmmmmmmmmmkwk", "mMmmmmmmmMmmmkkk", "mmmmmmmmmmmmmmkk", "kkkkkkkkkkkkkkk.", ".kmmmmmmmmmmmk.."});
        if (i == 0)
            p.grid(0, 10, {"..k...k...k...k.", ".k...k...k...k..", ".k...k...k...k..", "................"});
        else
            p.grid(0, 10, {"...k...k...k...k", "....k...k...k...", "....k...k...k...", "................"});
    }
    {
        Painter p = b.add("walker.stun", 16, 14);
        p.grid(0, 4,
               {"..k...k...k...k.", "..k..k..k..k..k.", ".mmmmmmmmmmmmm..", "mmMmmmmmmMmmmmm.", "mmmmmmmmmmmmmmmm",
                "mMMmmmmMMmmmmmmm", "mmmmmmmmmmmmmmmm", ".mmmmMmmmmmmmm..", "...mmmmmmmmm....", "................"});
    }
    // The hopper: a ball on a coil.
    const std::initializer_list<const char *> kBall = {".....GGGGGG.....", "...GGwwGGGGGG...", "..GGwwGGGGGGGG..",
                                                       ".GGGGGGGkkGkkGG.", ".GGGGGGGwkGwkGG.", "GGGGGGGGkkGkkGGg",
                                                       "GGGGGGGGGGGGGGGg", "GGGgGGGGGGGGGggg", ".GGggGGGGGGggggg",
                                                       "..gggggggggggg..", "...gggggggggg..."};
    {
        Painter p = b.add("hopper0", 16, 14);
        p.grid(0, 0, kBall);
        p.grid(5, 11, {"KWWWK", "KWWWK", "KKKKK"});
    }
    {
        Painter p = b.add("hopper1", 16, 20);
        p.grid(0, 0, kBall);
        p.grid(6, 11, {"KWK", ".K.", "KWK", ".K.", "KWK", ".K.", "KWK", "KKK", "KKK"});
    }
    {
        Painter p = b.add("hopper.stun", 16, 14);
        p.grid(0, 3,
               {".....GGGGGG.....", "...GGGGGGGGGG...", "..GGGGGkGkGGGG..", ".GGGGGGGkGGGGGG.", ".GGGGGGkGkGGGGG.",
                "GGGGGGGGGGGGGGGg", ".GGggGGGGGGgggg.", "..gggggggggggg..", "...KWWWWWWWWK..."});
    }
    // The flyer: an eye on bat's wings.
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("flyer" + std::to_string(i), 16, 12);
        if (i == 0)
            p.grid(0, 0,
                   {"B..............B", "BB............BB", "BBB...RRRR...BBB", "BBBBRRwwwwRRBBBB", ".BBBRwwkkwwRBBB.",
                    "..BBRwwkkwwRBB..", "....RRwwwwRR....", "......RRRR......", ".....R....R.....",
                    "................"});
        else
            p.grid(0, 2,
                   {"......RRRR......", "....RRwwwwRR....", "...BRwwkkwwRB...", "..BBRwwkkwwRBB..", ".BBBBRwwwwRBBBB.",
                    "BBB...RRRR...BBB", "BB...R....R...BB", "B..............B"});
    }
    {
        Painter p = b.add("flyer.stun", 16, 12);
        p.grid(0, 4,
               {"......RRRR......", "....RRwwwwRR....", "BBBBRwkwwkwRBBBB", ".BBBRwwkkwwRBBB.", "....RRwwwwRR....",
                "......RRRR......", "................", "................"});
    }
    // The charger: a horned, stocky beast.
    const auto charger = [&](const std::string &name, bool run, bool step) {
        Painter p = b.add(name, 16, 16);
        p.grid(0, 0,
               {"..............w.", "...yyyyyyy...wW.", "..yyYYyyyyy.wW..", ".yyYyyyyyyyyyy..", ".yyyyyyyyyykyyy.",
                "yyyyyyyyyyyywyyy", "yyyyyyyyyyyyyyRR", "yyYyyyyyyyyyyyyR", "yyyyyyyyyyyyyyy.", ".yyyyyyyyyyyyy..",
                "..yyyyyyyyyyy..."});
        if (run)
            p.grid(0, 4, {".........RR....."});
        if (step)
            p.grid(0, 11, {"..kk..kk..kk.kk.", ".kk..kk..kk.kk..", ".kk..kk..kk.kk..", "kkk.kkk.kkk.kkk.", "........"});
        else
            p.grid(0, 11, {"..kk..kk..kk.kk.", "..kk..kk..kk.kk.", "..kk..kk..kk.kk.", ".kkk.kkk.kkk.kkk", "........"});
    };
    charger("charger0", false, false);
    charger("charger1", false, true);
    charger("charger.run0", true, false);
    charger("charger.run1", true, true);
    {
        Painter p = b.add("charger.stun", 16, 16);
        p.grid(0, 5,
               {"...........w....", "...yyyyyyyyyW...", ".yyYYyyyyyyyyy..", "yyYyyyyyyyykyyy.", "yyyyyyyyyyyyyyRR",
                "yyyyyyyyyyyyyyyR", ".yyyyyyyyyyyyy..", "..kk.kk..kk.kk..", ".kkk.kkk.kkk.kkk", "................",
                "................"});
    }
    // The dropper: a ceiling clinger with a sack of a body.
    {
        Painter p = b.add("dropper0", 16, 12);
        p.grid(0, 0,
               {"kk..kk....kk..kk", ".k...k....k...k.", ".kMMMMMMMMMMMMk.", "..MMmmMMMMmmMM..", "..MMwkMMMMwkMM..",
                "..MMkkMMMMkkMM..", "..MMMMMMMMMMMM..", "...MMMwwwwMMM...", "....MMMMMMMM....", ".....MMMMMM....."});
    }
    {
        Painter p = b.add("dropper1", 16, 14);
        p.grid(0, 0,
               {"k..k..........k.", ".k.k...k.....k..", "..MMMMMMMMMMMM..", ".MMmmMMMMMMmmMM.", ".MMwkMMMMMMwkMM.",
                ".MMkkMMMMMMkkMM.", ".MMMMMwwwwMMMMM.", ".MMMMwkkkkwMMMM.", "..MMMwwwwwwMMM..", "...MMMMMMMMMM...",
                "....MMMMMMMM....", ".....kk..kk....."});
    }
    {
        Painter p = b.add("dropper.stun", 16, 12);
        p.grid(0, 2,
               {"....MMMMMMMM....", "..MMMMMMMMMMMM..", ".MMkMkMMMMkMkMM.", ".MMMkMMMMMMkMMM.", ".MMkMkMwwMkMkMM.",
                "MMMMMMMMMMMMMMMM", ".MMMMMMMMMMMMMM.", "..kk..kk..kk.kk.", "................", "................"});
    }
    // The guard: a squat robot with an antenna, shots bounce off.
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("guard" + std::to_string(i), 16, 22);
        p.grid(0, 0,
               {"........R.......", "........K.......", "....KKKKKKKK....", "...KWWWWWWWWK...", "...KWRRRRRRWK...",
                "...KWRwRRwRWK...", "...KWWWWWWWWK...", "....KKKKKKKK....", "..KKWWWWWWWWKK..", ".KWWWKKKKKKWWWK.",
                ".KWWKYYYYYYKWWK.", ".KWWKYKKKKYKWWK.", ".KWWKYYYYYYKWWK.", ".KWWWKKKKKKWWWK.", "..KKWWWWWWWWKK..",
                "...KKKKKKKKKK...", "....KWK..KWK...."});
        if (i == 0)
            p.grid(0, 17, {"....KWK..KWK....", "...KKWK..KWKK...", "..KKKKK..KKKKK..", "..kkkkk..kkkkk.."});
        else
            p.grid(0, 17, {"...KWK....KWK...", "..KKWK....KWKK..", ".KKKKK....KKKKK.", ".kkkkk....kkkkk."});
    }
    // The shooter: a nozzle in the wall, firing left (and right, flipped).
    {
        Painter p = b.add("shooter", 16, 16);
        p.grid(0, 0,
               {"......KKKKKKKKKK", ".....KWWWWWWWWWK", "....KWwwwwwwwWWK", "KKKKKWwKKKKKwWWK", "kWWWKWwKRRRKwWWK",
                "kWkWKWwKRYRKwWWK", "kWWWKWwKRRRKwWWK", "KKKKKWwKKKKKwWWK", "....KWwwwwwwwWWK", ".....KWWWWWWWWWK",
                "......KKKKKKKKKK"});
    }
    {
        Painter p = b.add("shooter.up", 16, 16);
        p.grid(3, 0,
               {"..KkkkK..", "..KWkWK..", "..KWWWK..", "..KKKKK..", ".KWwwwWK.", "KWwwwwwWK", "KWwKKKwWK", "KWwKRKwWK",
                "KWwKYKwWK", "KWwKRKwWK", "KWwKKKwWK", "KWwwwwwWK", "KWWWWWWWK", "KKKKKKKKK"});
    }
    {
        Painter p = b.add("shooter.down", 16, 16);
        p.grid(3, 2,
               {"KKKKKKKKK", "KWWWWWWWK", "KWwwwwwWK", "KWwKKKwWK", "KWwKRKwWK", "KWwKYKwWK", "KWwKRKwWK", "KWwKKKwWK",
                "KWwwwwwWK", ".KWwwwWK.", "..KKKKK..", "..KWWWK..", "..KWkWK..", "..KkkkK.."});
    }
    for (int i = 0; i < 2; ++i) {
        Painter across = b.add("dart" + std::to_string(i), 8, 4, 4, 2);
        across.grid(0, 0, {i ? "..RR...." : "...RR...", "RRRYYYYw", "RRRYYYYw", i ? "...RR..." : "..RR...."});
        Painter down = b.add("dart.v" + std::to_string(i), 4, 8, 2, 4);
        down.grid(0, 0, {".RR.", "RRR.", "RRRR", ".YY.", ".YY.", "YYYY", ".ww.", ".ww."});
    }
    for (int i = 0; i < 3; ++i) {
        Painter p = b.add("stars" + std::to_string(i), 16, 6, 8, 6);
        const int at = i * 5;
        p.grid(at % 12, 0, {".Y.", "YwY", ".Y."});
        p.grid((at + 6) % 12 + 2, 2, {".Y.", "YwY", ".Y."});
    }
}

// A cut gem, `size` pixels across (even), its left half lit: the yellow key's.
void gem(Painter &p, int left, int top, int size, char light, char dark) {
    const int half = size / 2;
    const int crown = size / 3;
    for (int y = 0; y < size - 1; ++y)
        for (int x = 0; x < size; ++x) {
            const int dx = x < half ? half - 1 - x : x - half;
            const int dy = y < crown ? crown - y : y - crown;
            const int edge = dx + dy;
            if (edge > half - 1)
                continue;
            const char c = edge == half - 1 ? 'k' : (x == half - 2 && y < crown + 1) ? 'w' : x < half ? light : dark;
            p.set(left + x, top + y, c);
        }
}

// Whether (x, y) is inside the red, blue or green key's gem, `size` pixels across (even): round, square, or a
// triangle on its base.
bool inShapedGem(int colour, int size, int x, int y) {
    if (x < 0 || y < 0 || x >= size || y >= size)
        return false;
    const int dx = 2 * x + 1 - size;
    const int dy = 2 * y + 1 - size;
    switch (colour) {
    case 0:
        return dx * dx + dy * dy <= size * size;
    case 1:
        return x > 0 && y > 0 && x < size - 1 && y < size - 1;
    default:
        return std::abs(dx) <= 2 * (y / 2) + 1;
    }
}

// A key colour's gem, `size` pixels across (8 or 12): its own shape, outlined, its left half lit, as gem()'s.
void keyGem(Painter &p, int left, int top, int size, int colour) {
    const char light = "RBGY"[colour];
    const char dark = "rbgy"[colour];
    if (colour == 3)
        return gem(p, left, top, size, light, dark);
    const int half = size / 2;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            if (!inShapedGem(colour, size, x, y))
                continue;
            const bool edge = !inShapedGem(colour, size, x - 1, y) || !inShapedGem(colour, size, x + 1, y) ||
                              !inShapedGem(colour, size, x, y - 1) || !inShapedGem(colour, size, x, y + 1);
            const char c = edge ? 'k' : (x == half - 2 && y < size / 3 + 1) ? 'w' : x < half ? light : dark;
            p.set(left + x, top + y, c);
        }
}

void drawItems(SheetBuilder &b) {
    b.add("item.100", 12, 12)
        .grid(0, 0,
              {"....kk......", "...kgk......", "....kGk.....", "..RRRkRRR...", ".RRwRRRRRR..", ".RwRRRRRRRr.",
               ".RRRRRRRRRr.", ".RRRRRRRRrr.", "..RRRRRRrr..", "...rrrrrr...", "............"});
    b.add("item.200", 12, 14)
        .grid(0, 0,
              {"...BBBBBB...", "..BwwBBBBB..", ".BwBBMMBBBB.", ".BBBMBBMBBb.", ".BBBBMBBBBb.", ".BBBBBBBBbb.",
               "..BBBBBBbb..", "...bbbbbb...", ".....WW.....", ".....WW.....", ".....WW.....", ".....WW.....",
               ".....WW....."});
    b.add("item.500", 14, 12)
        .grid(0, 0,
              {"......R.......", ".....RYR......", "......R.......", "..wwwwwwwwww..", ".wMMMMMMMMMMw.",
               ".wwwwwwwwwwww.", ".YyYyYyYyYyYy.", ".yyyyyyyyyyyy.", ".MMMMMMMMMMMM.", ".yyyyyyyyyyyy.",
               ".kkkkkkkkkkkk."});
    b.add("item.1000", 14, 12)
        .grid(0, 0,
              {"...kkkkkkkk...", "..kYYYYYYYYk..", ".kYYwYYYYYyYk.", ".kYwYYyyYYYyk.", ".kYYYyYYyYYyk.",
               ".kYYYYyyYYYyk.", ".kYYYyYYyYYyk.", ".kYYYYyyYYYyk.", ".kYYYYYYYYyyk.", "..kyyyyyyyyk..",
               "...kkkkkkkk..."});
    b.add("item.2000", 14, 12)
        .grid(0, 0,
              {"..Y...Y...Y...", ".YRY.YBY.YRY..", ".YYY.YYY.YYY..", ".YYYYYYYYYYY..", ".YwYYYYYYYYy..",
               ".YYYRYYBYYRy..", ".YYYYYYYYYYy..", ".yyyyyyyyyyy..", ".kkkkkkkkkkk.."});
    b.add("item.5000", 14, 14)
        .grid(0, 0,
              {".YYYYYYYYYYYY.", "YYwYYYYYYYYYyY", "Y.YwYYYYYYYYy.Y", "Y.YYYYYYYYYYy.Y", ".YYYYYYYYYYyy.",
               "..YYYYYYYYyy..", "...YYYYYYyy...", ".....YYyy.....", "......Yy......", "......Yy......",
               "....YYYYyy....", "...kkkkkkkk...", "...kYYYYyyk...", "...kkkkkkkk..."});
    for (int i = 0; i < 2; ++i)
        b.add("item.drop" + std::to_string(i), 10, 10)
            .grid(0, 0,
                  i ? std::initializer_list<const char *>{"....C.....", "...CwC....", "..CCwCC...", ".CCwwCCC..",
                                                          "CwwwwwwwC.", ".CCwwCCC..", "..CCwCC...", "...CwC....",
                                                          "....C....."}
                    : std::initializer_list<const char *>{"..........", "....C.....", "...CCC....", "..CCwCC...",
                                                          ".CCwwwCC..", "..CCwCC...", "...CCC....", "....C.....",
                                                          ".........."});
    b.add("item.life", 14, 13)
        .grid(0, 0,
              {"..kkk...kkk...", ".kRRRk.kRRRk..", "kRwwRRkRRRRRk.", "kRwRRRRRRRRrk.", "kRRRRRRRRRRrk.",
               ".kRRRRRRRRrk..", "..kRRRRRRrk...", "...kRRRRrk....", "....kRRrk.....", ".....kRk......",
               "......k......."});
    b.add("item.ammo", 10, 14)
        .grid(0, 0,
              {"...kkkk...", "...kWWk...", "..kkkkkk..", "..kYYYYk..", "..kYwYYk..", "..kYYYYk..", "..kGGGGk..",
               "..kGGGGk..", "..kGwGGk..", "..kGGGGk..", "..kGGGGk..", "..kGGGGk..", "..kkkkkk.."});
    for (int c = 0; c < kKeyColors; ++c) {
        Painter p = b.add(std::string("item.key.") + kKeyColorNames[c], 12, 12);
        keyGem(p, 0, 0, 12, c);
    }
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("item.goal" + std::to_string(i), 14, 16);
        p.grid(0, 0,
               {"....kkkkkk....", "...kWWWWWWk...", "..kkkkkkkkkk..", "..kCCCCCCCck..", "..kCwCCCCCck..",
                "..kCwCCCCCck..", "..kCCCCCCCck..", "..kCCMMCCCck..", "..kCCMMCCCck..", "..kCCCCCCCck..",
                "..kCCCCCCCck..", "..kcccccccck..", "..kkkkkkkkkk..", "...kWWWWWWk...", "....kkkkkk...."});
        if (i == 1)
            p.grid(0, 3, {"w............w", "..............", "w............w"});
    }
}

void drawMechanisms(SheetBuilder &b) {
    b.add("platform", 32, 8)
        .grid(0, 0,
              {"wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww", "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW",
               "KRKKKKKKKKYKKKKKKKKKKYKKKKKKKKRK", "KWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWK",
               ".KKKKKKKKKKKKKKKKKKKKKKKKKKKKKK.", "........KKKKKKKKKKKKKKKK........",
               "..........BBBBBBBBBBBB..........", "...........B.B.B.B.B............"});
    b.add("fallplat", 32, 8)
        .grid(0, 0,
              {"YYYYYYYYYYYYYYYYYYYYYYYYYYYYYYYY", "yyyykyyyyyyyyyyykyyyyyyyyyyyykyy",
               "yykyyyyyyyykyyyyyyyyykyyyyyyyyyy", "rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr",
               ".k...k.....k.....k.....k.....k..", "..k.k......k..........k...k.k...",
               "................................", "................................"});
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add(i ? "switch.on" : "switch.off", 16, 16);
        p.grid(2, 9, {"..KKKKKKKK..", ".KWWWWWWWWK.", "KWWWWWWWWWWK", "KWWKKKKKKWWK", "KWWWWWWWWWWK", "KKKKKKKKKKKK"});
        p.grid(i ? 8 : 3, 1,
               i ? std::initializer_list<const char *>{"..GG", ".GwG", ".GGG", ".K..", "K...", "K...", "K...", "K..."}
                 : std::initializer_list<const char *>{"RR..", "RwR.", "RRR.", "..K.", "...K", "...K", "...K", "...K"});
    }
    const auto holder = [](Painter &p) {
        p.grid(1, 2,
               {"..KKKKKKKKKK..", ".KWWWWWWWWWWK.", "KWWkkkkkkkkWWK", "KWkk......kkWK", "KWk........kWK",
                "KWk........kWK", "KWk........kWK", "KWkk......kkWK", "KWWkkkkkkkkWWK", ".KWWWWWWWWWWK.",
                "..KKKKKKKKKK..", ".....KWWK.....", "....KWWWWK....", "...KKKKKKKK..."});
    };
    {
        Painter p = b.add("holder.empty", 16, 16);
        holder(p);
    }
    // Empty, with the outline of the gem it takes; then holding it.
    for (int c = 0; c < kKeyColors; ++c) {
        Painter p = b.add(std::string("holder.empty.") + kKeyColorNames[c], 16, 16);
        holder(p);
        keySymbol(p, 4, 4, c, "RBGY"[c], true);
    }
    for (int c = 0; c < kKeyColors; ++c) {
        Painter p = b.add(std::string("holder.") + kKeyColorNames[c], 16, 16);
        holder(p);
        keyGem(p, 4, 4, 8, c);
    }
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add(i ? "checkpoint.on" : "checkpoint.off", 16, 32);
        p.rect(3, 2, 2, 28, 'W');
        p.rect(5, 2, 1, 28, 'K');
        p.grid(2, 0, {".YY.", "YwYY", "YYYy"});
        p.grid(0, 29, {"..KKKKK.", ".KWWWWWK", "KKKKKKKK"});
        if (i)
            p.grid(6, 3, {"GGGGGGGGG.", "GGwGGGGGGG", "GGGGGGGGG.", "gGGGGGGG..", "gggggggg..", "ggggggg..."});
        else
            p.grid(6, 18, {"RRRRRR....", "RRRRRRRR..", "rrrrrr....", "rrrr......"});
    }
    b.add("sign", 16, 16)
        .grid(0, 0,
              {"..kkkkkkkkkkkk..", ".kYYYYYYYYYYYYk.", ".kYkkkYkYkkYYyk.", ".kYYYYYYYYYYYyk.", ".kYkkYkkkYkYYyk.",
               ".kYYYYYYYYYYYyk.", ".kyyyyyyyyyyyyk.", "..kkkkkkkkkkkk..", "......kyyk......", "......kyyk......",
               "......kyyk......", "......kyyk......", "......kyyk......", ".....gkyykg.....", "....ggggggggg...",
               "................"});
    // A lantern with its glow round it: the editor's mark for a light, which play doesn't draw.
    b.add("light", 16, 16)
        .grid(0, 0,
              {"......kkkk......", ".....k....k.....", "..y.kkkkkkkk.y..", "....kYYYYYYk....", "...kYYwwwwYYk...",
               "y..kYwwwwwwYk..y", "...kYwwwwwwYk...", "...kYYwwwwYYk...", "y..kYYwwwwYYk..y", "....kYYYYYYk....",
               "....kkkkkkkk....", "..y..........y..", "................", "......y..y......", "................",
               "................"});
    b.add("exit", 16, 32).grid(0, 0, {"kkkkkkkkkkkkkkkk", "kRRRRRRRRRRRRRRk", "kRwwRwRwRwRwwwRk", "kRwRRRwRRwRRwRRk",
                                      "kRwwRRwRRwRRwRRk", "kRwRRwRwRwRRwRRk", "kRwwRwRwRwRRwRRk", "kRRRRRRRRRRRRRRk",
                                      "kkkkkkkkkkkkkkkk", "....kk....kk....", "..KKKKKKKKKKKK..", ".KyyyyyyyyyyyyK.",
                                      ".KykkkkkkkkkkyK.", ".Kyk.......kkyK.", ".Kyk........kyK.", ".Kyk........kyK.",
                                      ".Kyk........kyK.", ".Kyk........kyK.", ".Kyk........kyK.", ".Kyk.....YY.kyK.",
                                      ".Kyk.....YY.kyK.", ".Kyk........kyK.", ".Kyk........kyK.", ".Kyk........kyK.",
                                      ".Kyk........kyK.", ".Kyk........kyK.", ".Kyk........kyK.", ".Kyk........kyK.",
                                      ".Kyk........kyK.", ".KykkkkkkkkkkyK.", "KKKKKKKKKKKKKKKK", "kkkkkkkkkkkkkkkk"});
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("teleport" + std::to_string(i), 16, 16);
        p.grid(0, 4,
               {"....KKKKKKKK....", "..KKMMMMMMMMKK..", ".KMMmmmmmmmmMMK.", "KMMmmMMMMMMmmMMK", "KMMmMMwwwwMMmMMK",
                "KMMmmMMMMMMmmMMK", ".KMMmmmmmmmmMMK.", "..KKMMMMMMMMKK..", "....KKKKKKKK...."});
        if (i)
            p.grid(0, 0, {"....M......M....", "......M..M......", "..M..........M..", "......M..M......"});
    }
    b.add("entrance", 16, 16)
        .grid(0, 0,
              {"......kkkk......", ".....kRRRRk.....", "....kRRRRRRk....", "...kRRRRRRRRk...", "..kRRRRRRRRRRk..",
               ".kkkkkkkkkkkkkk.", "..kWWWWWWWWWWk..", "..kWWWkkkkWWWk..", "..kWWWkYYkWWWk..", "..kWWWkYYkWWWk..",
               "..kWWWkYYkWWWk..", "..kWWWkYYkWWWk..", "..kkkkkkkkkkkk..", "................"});
    b.add("entrance.done", 16, 16)
        .grid(0, 0,
              {"...KGGGGGG......", "...KGwGGGGGG....", "...KGGGGGGGG....", "...KgGGGGG......", "...KggggG.......",
               "...K............", "...K............", "...K............", "...K............", "...K............",
               "...K............", "..kKk...........", ".kKKKk..........", "................"});
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("shot" + std::to_string(i), 8, 8, 4, 4);
        if (i == 0)
            p.grid(0, 0,
                   {"...Y....", "..YwY...", ".YwwwY..", "YwwwwwY.", ".YwwwY..", "..YwY...", "...Y....", "........"});
        else
            p.grid(0, 0,
                   {"..Y.Y...", "...w....", "Y.www.Y.", ".wwwww..", "Y.www.Y.", "...w....", "..Y.Y...", "........"});
    }
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("zap" + std::to_string(i), 16, 16, 8, 8);
        if (i == 0)
            p.grid(0, 0,
                   {"................", "......Y.........", "..Y...Y...Y.....", "...Y..Y..Y......", "....Y.w.Y.......",
                    ".....www........", "YYYwwwwwwwYYY...", ".....www........", "....Y.w.Y.......", "...Y..Y..Y......",
                    "..Y...Y...Y.....", "......Y........."});
        else
            p.grid(0, 0,
                   {"..Y.........Y...", "...Y.......Y....", "....Y.....Y.....", "................", "......w.w.......",
                    "................", "Y......w......Y.", "................", "......w.w.......", "................",
                    "....Y.....Y.....", "...Y.......Y...."});
    }
    // A floor plate, up and pressed down: same size, so that its base stays put.
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add(i ? "plate.down" : "plate.up", 16, 6);
        if (i)
            p.grid(2, 2, {"kGGGGGGGGGGk"});
        else
            p.grid(2, 0, {"kkkkkkkkkkkk", "kRRwRRRRRRRk", "krrrrrrrrrrk"});
        p.grid(0, 3, {".KKKKKKKKKKKKKK.", "KWWWWWWWWWWWWWWK", "KKKKKKKKKKKKKKKK"});
    }
}

// The groups the editor paints the engine's ground, poles, lava and water with, by the rules the sample's levels
// are made by: a ground's top where nothing of it, nor a pole, is above, its ends where nothing is beside.
std::vector<TileGroup> describeGroups() {
    using Rules = std::initializer_list<std::pair<const char *, std::vector<uint16_t>>>;
    const auto group = [](const char *name, Rules rules, std::vector<uint16_t> joins = {}) {
        TileGroup g;
        g.name = name;
        g.joins = std::move(joins);
        for (const auto &[pattern, tiles] : rules) {
            TileRule rule;
            parsePattern(pattern, rule);
            rule.tiles = tiles;
            g.rules.push_back(std::move(rule));
        }
        // A ground's P is the pole, whose foot covers the ground's top.
        if (std::any_of(g.rules.begin(), g.rules.end(), [](const TileRule &r) { return r.asks[0] == 'P'; }))
            g.conditions.push_back({'P', TileAsk::kGroup, {}, "Pole"});
        std::erase_if(g.joins, [&](uint16_t t) { return g.isPiece(t); });
        return g;
    };
    // Every ground, what else is solid all round, and slopes, count as ground beside ground: the sample's levels
    // are made so.
    const std::vector<uint16_t> ground = {tile::kGrass,        tile::kDirt,          tile::kDirtStones,
                                          tile::kGrassLeft,    tile::kGrassRight,    tile::kGrassBoth,
                                          tile::kStone,        tile::kBrick,         tile::kMetal,
                                          tile::kCrate,        tile::kSlopeUp,       tile::kSlopeDown,
                                          tile::kSlopeUpLow,   tile::kSlopeUpHigh,   tile::kSlopeDownHigh,
                                          tile::kSlopeDownLow, tile::kIce,           tile::kCaveFloor,
                                          tile::kCaveRock,     tile::kCaveFloorLeft, tile::kCaveFloorRight,
                                          tile::kCaveSlopeUp,  tile::kCaveSlopeDown, tile::kBaseFloor,
                                          tile::kBaseBlock,    tile::kBaseFloorLeft, tile::kBaseFloorRight,
                                          tile::kBaseSlopeUp,  tile::kBaseSlopeDown, tile::kMoonRock,
                                          tile::kMoonSurface,  tile::kCrackedBrick,  tile::kCrackedRock,
                                          tile::kSecretDirt,   tile::kSecretStone};
    // Dirt with stones in one place of five, as the sample's.
    const std::vector<uint16_t> dirt = {tile::kDirtStones, tile::kDirt, tile::kDirt, tile::kDirt, tile::kDirt};
    return {
        group("Grass",
              {{"P***", dirt},
               {"00*0", {tile::kGrassBoth}},
               {"0**0", {tile::kGrassLeft}},
               {"00**", {tile::kGrassRight}},
               {"0***", {tile::kGrass}},
               {"****", dirt}},
              ground),
        group("Cave Floor",
              {{"P***", {tile::kCaveRock}},
               {"0**0", {tile::kCaveFloorLeft}},
               {"00**", {tile::kCaveFloorRight}},
               {"0***", {tile::kCaveFloor}},
               {"****", {tile::kCaveRock}}},
              ground),
        group("Base Floor",
              {{"P***", {tile::kBaseBlock}},
               {"0**0", {tile::kBaseFloorLeft}},
               {"00**", {tile::kBaseFloorRight}},
               {"0***", {tile::kBaseFloor}},
               {"****", {tile::kBaseBlock}}},
              ground),
        group("Moon", {{"P***", {tile::kMoonRock}}, {"0***", {tile::kMoonSurface}}, {"****", {tile::kMoonRock}}},
              ground),
        group("Pole", {{"0***", {tile::kPoleTop}}, {"1*0*", {tile::kPoleBase}}, {"****", {tile::kPole}}}),
        group("Lava", {{"0***", {tile::kLava}}, {"****", {tile::kLavaDeep}}}, {tile::kLava2}),
        group("Water", {{"0***", {tile::kWater}}, {"****", {tile::kWaterDeep}}}, {tile::kWater2}),
    };
}

TileSet makeTiles() {
    TileSet set;
    set.image.w = kTilesAcross * kTileSize;
    set.image.h = (tile::kCount / kTilesAcross) * kTileSize;
    set.image.rgba.assign(size_t(set.image.w) * size_t(set.image.h) * 4, 0);
    drawTiles(set.image);
    set.info.assign(size_t(tile::kCount), TileInfo());
    describeTiles(set.info);
    set.groups = describeGroups();
    return set;
}

// The items that give the player an ability: a bubble to swim, the pogo stick, the blaster. After the rest, so that
// the frames before keep their places in the sheet that export-art writes.
void drawAbilities(SheetBuilder &b) {
    b.add("item.ability.swim", 14, 14)
        .grid(0, 0,
              {"....kkkkkk....", "..kkCCCCCCkk..", ".kCCwwCCCCCCk.", ".kCwwCCCCCCCk.", "kCCwCCCCCCCCck",
               "kCCCCCCCCCCCck", "kCCBBCCCCBBCck", "kCBccBCCBccBck", "kCCCCCBBCCCcck", "kCCCCCCCCCccck",
               ".kCCCCCCcccck.", ".kcCCCCccccck.", "..kkcccccckk..", "....kkkkkk...."});
    b.add("item.ability.pogo", 10, 16)
        .grid(0, 0,
              {"kkkkkkkkkk", "kRRRRRRRRk", "kkkkWWkkkk", "....WW....", "....WW....", "...kYYk...", "...YkkY...",
               "...kYYk...", "...YkkY...", "...kYYk...", "....WW....", "..kkWWkk..", "..kRRRRk..", "...kkkk...",
               "....WW....", "....kk...."});
    b.add("item.ability.shoot", 14, 9)
        .grid(0, 0,
              {".kkkkkkkkkk...", "kWWWWWWWWWWkkk", "kWwwwwwwwWWCCk", "kKKKKKKKKKWkkk", "kkkkkKKKkkkk..",
               "....kyyk......", "....kyyk......", "...kyyyk......", "...kkkkk......"});
}

// The world map's wanderers, each two steps: a spiny beast that sends the player back, and a knight with a pennant
// who plays a level; its blocker, arms folded; and the editor's mark for a level's darkness, which play doesn't draw.
// After the rest, so that the frames before keep their places.
void drawMapThings(SheetBuilder &b) {
    for (int i = 0; i < 2; ++i) {
        Painter beast = b.add("wanderer" + std::to_string(i), 14, 12);
        beast.grid(0, 0,
                   {"....M....M....", "...MmM..MmM...", "..MmmmMMmmmM..", ".MmwwmmmmwwmM.", ".MmwkmmmmwkmM.",
                    "MmmmmmmmmmmmmM", "MmmmkkkkkkmmmM", "MmmmkRRRRkmmmM", ".MmmmkkkkmmmM.", "..MmmmmmmmmM.."});
        beast.grid(0, 10,
                   i ? std::initializer_list<const char *>{"..kk......kk..", ".kkk......kkk."}
                     : std::initializer_list<const char *>{"...kk....kk...", "..kkk....kkk.."});
        Painter knight = b.add("wanderer.level" + std::to_string(i), 16, 15);
        knight.grid(0, 0,
                    {"...........kRR..", "...........kRRRR", "....KKKK...kRR..", "...KWWWWK..k....", "...KWkkWK..k....",
                     "...KWWWWK..k....", "..KKKKKKKK.k....", ".KWWWWWWWWKs....", ".KWRRRRRRWKk....", ".KWRRYYRRWKk....",
                     ".KWRRRRRRWKk....", "..KWWWWWWK.k....", "..KKKKKKKK.k...."});
        knight.grid(0, 13,
                    i ? std::initializer_list<const char *>{"..KK....KK.k....", "..kk....kk.k...."}
                      : std::initializer_list<const char *>{"...KK..KK..k....", "...kk..kk..k...."});
    }
    b.add("blocker", 16, 16)
        .grid(0, 0,
              {"....KKKKKKKK....", "...KWWWWWWWWK...", "...KWkKWWKkWK...", "...KWWWWWWWWK...", "...KWWkkkkWWK...",
               "....KKKKKKKK....", ".KKKWWWWWWWWKKK.", "KWWWKKKKKKKKWWWK", "KWWKyyyyyyyyKWWK", "KWWWKKKKKKKKWWWK",
               ".KKKWWWWWWWWKKK.", "...KWWWWWWWWK...", "...KWWWKKWWWK...", "...KWWWKKWWWK...", "..KKKKK..KKKKK..",
               "..kkkkk..kkkkk.."});
    b.add("darkness", 16, 15)
        .grid(0, 0,
              {"kkkkkkkkkkkkkkkk", "kbbbbbbbbbbbbbbk", "kbbbbbYYYbbbwbbk", "kbbbbYYbbbbbbbbk", "kbbbYYbbbbbbbbbk",
               "kbbbYYbbbbbwbbbk", "kbbYYbbbbbbbbbbk", "kbbYYbbbbbbbbbbk", "kbbYYbbbbbbbbbbk", "kbbbYYbbbbbbbwbk",
               "kbbbYYbbbbbbbbbk", "kbbbbYYbbbbbbbbk", "kbwbbbYYYbbbbbbk", "kbbbbbbbbbbbbbbk", "kkkkkkkkkkkkkkkk"});
}

// The editor's mark for a collection, which play doesn't draw: three gems in a row, ticked off. After the rest, so
// that the frames before keep their places.
void drawSecrets(SheetBuilder &b) {
    b.add("counter", 16, 14)
        .grid(0, 0,
              {"kkkkkkkkkkkkkkkk", "kWWWWWWWWWWWWWWk", "kWWWWWWWWWWWWGWk", "kWWWWWWWWWWWGGWk", "kWWWWWWWWWWGGWWk",
               "kWWWWWWWWWGGWWWk", "kWGWWWWWWGGWWWWk", "kWGGWWWWGGWWWWWk", "kWWGGWWGGWWWWWWk", "kWWWGGGGWWWWWWWk",
               "kWWWWGGWWWWWWWWk", "kWWWWWWWWWWWWWWk", "kWCWWWCWWWCWWWWk", "kkkkkkkkkkkkkkkk"});
}

// What a game with health, weapons or boosts places: a red heart that gives health back and a gold one with a plus
// that gives more; a pickup for each of the weapons' looks, and two shots' frames for each but the blaster, whose shot
// is the engine's first; and a boost's orb, a star for invincibility, an arrow for the jump, a bolt for speed and a two
// for double points. After the rest, so that the frames before keep their places.
void drawHealthAndWeapons(SheetBuilder &b) {
    b.add("item.health", 14, 13)
        .grid(0, 0,
              {"..kkk...kkk...", ".kRRRk.kRRRk..", "kRwwRRkRRRRRk.", "kRwRRRRRRRRrk.", "kRRRRRRRRRRrk.",
               ".kRRRRRRRRrk..", "..kRRRRRRrk...", "...kRRRRrk....", "....kRRrk.....", ".....kRk......",
               "......k......."});
    b.add("item.health_up", 14, 13)
        .grid(0, 0,
              {"..kkk...kkk...", ".kYYYk.kYYYk..", "kYwwYYkYYYYYk.", "kYwYYYRRYYYyk.", "kYYYYYRRYYYyk.",
               ".kYYRRRRRRyk..", "..kYRRRRRRk...", "...kYYRRyk....", "....kYRRk.....", ".....kYk......",
               "......k......."});
    b.add("item.weapon.blaster", 14, 12)
        .grid(0, 0,
              {"..............", ".kkkkkkkkkk...", "kWWWWWWWWWWkkk", "kWwwwwwwwWWYYk", "kKKKKKKKKKWkkk",
               "kkkkkKKKkkkk..", "....kyyk......", "....kyyk......", "...kyyyk......", "...kkkkk......",
               "..............", ".............."});
    b.add("item.weapon.pellet", 14, 12)
        .grid(0, 0,
              {"..............", ".kkkkkkkkk....", "kGGGGGGGGGkkk.", "kGwwwwwwGGkGGk", "kgggggggGGkGGk",
               "kkkkkgggkkkkk.", "....kggk......", "....kggk......", "...kgggk......", "...kkkkk......",
               "..............", ".............."});
    b.add("item.weapon.bolt", 14, 12)
        .grid(0, 0,
              {"..........kk..", ".kkkkkkkkkBBk.", "kBBBBBBBBBkCk.", "kBwwwwwwBBBCCk", "kbbbbbbbBBkCk.",
               "kkkkkbbbkkkBBk", "....kbbk..kk..", "....kbbk......", "...kbbbk......", "...kkkkk......",
               "..............", ".............."});
    for (int i = 0; i < 2; ++i) {
        Painter pellet = b.add("shot.pellet" + std::to_string(i), 6, 6, 3, 3);
        pellet.grid(0, 0,
                    i ? std::initializer_list<const char *>{".GG...", "GwwG..", "GwwG..", ".GG...", "......"}
                      : std::initializer_list<const char *>{"......", ".GG...", "GwwG..", "GwwG..", ".GG..."});
        Painter bolt = b.add("shot.bolt" + std::to_string(i), 12, 6, 6, 3);
        bolt.grid(0, 0,
                  i ? std::initializer_list<const char *>{"............", ".B..B..B....", "CCwwwwwwwwCC",
                                                          ".B..B..B....", "............"}
                    : std::initializer_list<const char *>{"............", "..B..B..B...", "CCwwwwwwwwCC",
                                                          "..B..B..B...", "............"});
    }
    const char *const marks[kBoosts][6] = {
        {"...k...", "..kkk..", "kkkkkkk", ".kkkkk.", ".kk.kk.", "k.....k"},
        {"...k...", "..kkk..", ".kkkkk.", "kkkkkkk", "..kkk..", "..kkk.."},
        {"....kk.", "...kk..", "..kkkk.", "....kk.", "...kk..", "..kk..."},
        {".kkkk..", "k....k.", "....k..", "..kk...", ".k.....", "kkkkkk."},
    };
    const char orb[] = "YMCG";
    for (int i = 0; i < kBoosts; ++i) {
        Painter p = b.add(std::string("item.boost.") + kBoostNames[i], 14, 14);
        const char c = orb[i];
        for (int y = 0; y < 14; ++y)
            for (int x = 0; x < 14; ++x) {
                const int dx = 2 * x - 13;
                const int dy = 2 * y - 13;
                const int d = dx * dx + dy * dy;
                if (d <= 13 * 13)
                    p.set(x, y, d > 11 * 11 ? 'k' : (x < 6 && y < 6 && d < 7 * 7) ? 'w' : c);
            }
        p.grid(3, 4, {marks[i][0], marks[i][1], marks[i][2], marks[i][3], marks[i][4], marks[i][5]});
    }
}

// What a game's items to carry look like, by their use: a bomb, a key card, a flask of health and a charm that
// holds a boost; and a bomb put down, its spark lit and dark in turn. After the rest, so that the frames before keep
// their places.
void drawCarried(SheetBuilder &b) {
    b.add("item.carry.bomb", 13, 13)
        .grid(0, 0,
              {".........YR..", "........kY...", ".......kk....", "....kkkkk....", "..kkKKKKkkk..", ".kKwwKKKKKkk.",
               ".kKwKKKKKKkk.", "kkKKKKKKKKkkk", "kkKKKKKKKKkkk", "kkKKKKKKKkkkk", ".kkKKKKKkkkk.", "..kkkkkkkkk..",
               "....kkkkk...."});
    b.add("item.carry.card", 14, 10)
        .grid(0, 0,
              {"kkkkkkkkkkkkkk", "kWWWWWWWWWWWWk", "kkkkkkkkkkkkkk", "kWWWWWWWWWWWWk", "kWYYkWWWWWWWWk",
               "kWYYkWKKKKKWWk", "kWkkkWWWWWWWWk", "kWWWWWKKKWWWWk", "kWWWWWWWWWWWWk", "kkkkkkkkkkkkkk"});
    b.add("item.carry.heal", 10, 14)
        .grid(0, 0,
              {"...kkkk...", "...kyyk...", "...kkkk...", "...kWWk...", "...kWWk...", "..kWWWWk..", ".kWwRRRWk.",
               "kWwRRRRRWk", "kWRRRRRRWk", "kWRRwwRRWk", "kWRRwwRRWk", "kWRRRRRRWk", ".kWRRRRWk.", "..kkkkkk.."});
    b.add("item.carry.boost", 12, 14)
        .grid(0, 0,
              {"...kkkkkk...", "..k......k..", ".k........k.", ".k........k.", "..k......k..", "...kkYYkk...",
               "..kYYYYYYk..", ".kYYMMMMYYk.", ".kYMMwMMMYk.", ".kYMwMMMMYk.", ".kYMMMMMMYk.", ".kYYMMMMYYk.",
               "..kYYYYYYk..", "...kkkkkk..."});
    for (int i = 0; i < 2; ++i)
        b.add("bomb" + std::to_string(i), 12, 13)
            .grid(0, 0,
                  {i ? "........Y..." : "........R...", i ? ".......YWY.." : "............",
                   i ? "........Y..." : "........k...", ".......kk...", "...kkkkkk...", ".kkKKKKkkk..", "kkKwwKKKKkk.",
                   "kKKwKKKKKKk.", "kKKKKKKKKKk.", "kKKKKKKKKkk.", "kkKKKKKKkkk.", ".kkkkkkkkk..", "...kkkkk...."});
}

// An item box, a crate of planks bound with metal, and the same opened and left empty; a bonus letter's plate, its
// letter drawn on it in play; and the editor's icons for a device and a bonus word. After the rest, so that the
// frames before keep their places.
void drawObjectives(SheetBuilder &b) {
    const std::initializer_list<const char *> kCrate = {
        "kkkkkkkkkkkkkkkk", "kWWWWWWWWWWWWWWk", "kWyYYyYYyYYyYYWk", "kWyyyyyyyyyyyyWk",
        "kWkkkkkkkkkkkkWk", "kWYYyYYkkYyYYyWk", "kWyyyyykkyyyyyWk", "kWyYYykYYkyYYyWk",
        "kWyyyykyykyyyyWk", "kWYYyYYkkYyYYyWk", "kWyyyyykkyyyyyWk", "kWkkkkkkkkkkkkWk",
        "kWyYYyYYyYYyYYWk", "kWyyyyyyyyyyyyWk", "kWWWWWWWWWWWWWWk", "kkkkkkkkkkkkkkkk"};
    b.add("box", 16, 16).grid(0, 0, kCrate);
    b.add("box.empty", 16, 16).each([](int x, int y) {
        if (x == 0 || y == 0 || x == 15 || y == 15)
            return 'k';
        if (x == 1 || y == 1 || x == 14 || y == 14)
            return 'K';
        return (x + y) % 5 == 0 ? 'K' : 'y';
    });
    b.add("item.letter", 12, 12)
        .grid(0, 0,
              {"..kkkkkkkk..", ".kYYYYYYYYk.", "kYwwYYYYYYYk", "kYwYYYYYYYyk", "kYYYYYYYYYyk", "kYYYYYYYYYyk",
               "kYYYYYYYYYyk", "kYYYYYYYYYyk", "kYYYYYYYYYyk", "kYYYYYYYYyyk", ".kyyyyyyyyk.", "..kkkkkkkk.."});
    b.add("device", 16, 16)
        .grid(0, 0,
              {"kkkkkkkkkkkkkkkk", "kWWWWWWWWWWWWWWk", "kWbbbbbbbbbbbbWk", "kWbYbybYbybYbyWk", "kWbbbbbbbbbbbbWk",
               "kWbbbbbbbbbbbbWk", "kWKKKKKKKKKKKKWk", "kWKKKKKKKKKKKKWk", "kWKkkkkkkkkkkKWk", "kWKKKKKKKKKKKKWk",
               "kWKkkkkkkkkkkKWk", "kWKKKKKKKKKKKKWk", "kWKkkkkkkkkkkKWk", "kWKKKKKKKKKKKKWk", "kWWWWWWWWWWWWWWk",
               "kkkkkkkkkkkkkkkk"});
    b.add("word", 16, 12)
        .grid(0, 0,
              {"kkkkk.kkkkk.....", "kYYYk.kYYYk.....", "kYkYk.kYkkk.....", "kYYYk.kYYYk.....", "kYkYk.kkkYk.....",
               "kkkkk.kYYYk.....", "......kkkkk.....", ".....kkkkk.kkkkk", ".....kYYYk.kYYYk", ".....kYkkk.kYkYk",
               ".....kYYYk.kYYYk", ".....kkkkk.kkkkk"});
}

// Climbing: the hero on a ladder, from behind, a hand up on each side in turn; against a wall, facing it, a hand
// and a boot to it; and a crate to push, planks braced across. After the rest, so that the frames before keep
// their places.
void drawClimbing(SheetBuilder &b) {
    for (int i = 0; i < 2; ++i) {
        Painter p = b.add("player.ladder" + std::to_string(i), 16, 24);
        p.grid(0, 0, kBackHead);
        p.grid(0, 9, kBodyArmsUp);
        p.grid(0, 16, kLegsClimb, i == 1);
        p.grid(2, i ? 1 : 4, {"ss"});
        p.grid(12, i ? 4 : 1, {"ss"});
    }
    {
        Painter p = b.add("player.cling", 16, 24);
        p.grid(0, 0, kHeadUp);
        p.grid(0, 9, kBodyUp);
        p.grid(0, 16, kLegsJump);
        p.grid(13, 7, {"ss", "ss"});
    }
    b.add("crate", 16, 16).each([](int x, int y) {
        if (x == 0 || y == 0 || x == 15 || y == 15)
            return 'k';
        if (x == 1 || y == 1 || x == 14 || y == 14)
            return 'K';
        // A brace from corner to corner, the planks' joins across.
        if (std::abs(x - y) <= 1)
            return x == y ? 'Y' : 'k';
        if (y == 5 || y == 10)
            return 'K';
        return (x * 3 + y) % 11 == 0 ? 'Y' : 'y';
    });
}

SpriteSheet makeSprites() {
    SpriteSheet sheet;
    SheetBuilder b(sheet);
    drawHero(b);
    drawEnemies(b);
    drawItems(b);
    drawMechanisms(b);
    drawAbilities(b);
    drawMapThings(b);
    drawSecrets(b);
    drawHealthAndWeapons(b);
    drawCarried(b);
    drawObjectives(b);
    drawClimbing(b);
    return sheet;
}

// Backdrops.

// How far apart two places across a picture repeated across are, the short way round.
int roundDistance(int a, int b, int width) {
    const int d = std::abs(a - b) % width;
    return std::min(d, width - d);
}

// A picture of w x h, clear, drawn into by `paint` through a Painter.
image::Image picture(int w, int h, const std::function<void(Painter &)> &paint) {
    image::Image img;
    img.w = w;
    img.h = h;
    img.rgba.assign(size_t(w) * size_t(h) * 4, 0);
    Painter p(img, 0, 0, w, h);
    paint(p);
    return img;
}

// Far mountains: peaks of grey rock, the sunny side lighter, snow on the high ones, and their ends meeting round.
image::Image mountains() {
    constexpr int kW = 320;
    constexpr int kH = 112;
    struct Peak {
        int x;
        int height;
    };
    const Peak peaks[] = {{20, 92}, {78, 64}, {128, 104}, {190, 74}, {236, 96}, {292, 58}};
    return picture(kW, kH, [&](Painter &p) {
        for (int x = 0; x < kW; ++x) {
            // The highest of the peaks' slopes here, falling a pixel down for a pixel across, and its peak.
            int top = kH;
            int peakX = 0;
            for (const Peak &peak : peaks) {
                const int y = kH - peak.height + roundDistance(x, peak.x, kW);
                if (y < top) {
                    top = y;
                    peakX = peak.x;
                }
            }
            top += int(noise(x / 3, 0, 31) % 3);
            // Left of its peak faces the sun.
            const bool sunny = (x - peakX + kW) % kW > kW / 2 || x == peakX;
            for (int y = std::max(0, top); y < kH; ++y) {
                const int below = y - top;
                char c = sunny ? 'W' : ((x + y) % 2 ? 'K' : 'W');
                if (below < 10 + int(noise(x, 1, 32) % 4) && top < kH - 60)
                    c = sunny ? 'w' : 'W';
                p.set(x, y, c);
            }
        }
    });
}

// Nearer hills: rounded, green, a lighter rim and bushes on them; their ends meeting round.
image::Image hills() {
    constexpr int kW = 320;
    constexpr int kH = 64;
    struct Hill {
        int x;
        int half; // its width either side
        int height;
    };
    const Hill bumps[] = {{40, 70, 44}, {150, 90, 56}, {250, 64, 38}, {310, 50, 30}};
    return picture(kW, kH, [&](Painter &p) {
        for (int x = 0; x < kW; ++x) {
            int top = kH;
            for (const Hill &h : bumps) {
                const int d = roundDistance(x, h.x, kW);
                if (d < h.half)
                    top = std::min(top, kH - h.height + h.height * d * d / (h.half * h.half));
            }
            for (int y = top; y < kH; ++y) {
                char c = y - top < 2 ? 'G' : 'g';
                if (y - top > 3 && noise(x / 4, y / 3, 41) % 23 == 0)
                    c = 'G';
                p.set(x, y, c);
            }
        }
    });
}

// Clouds: puffs of rounds together, white with a light underside, kept off the picture's edges up and down so that
// it repeats every way without a cut.
image::Image clouds() {
    constexpr int kW = 256;
    constexpr int kH = 96;
    struct Puff {
        int x;
        int y;
        int r;
    };
    const Puff puffs[] = {{30, 30, 10}, {44, 24, 13}, {60, 30, 10}, {150, 66, 9}, {164, 60, 12}, {180, 64, 11},
                          {196, 68, 8}, {232, 22, 7}, {242, 18, 9}, {252, 23, 7}, {100, 80, 6},  {110, 77, 8}};
    const auto inCloud = [&](int x, int y) {
        for (const Puff &c : puffs) {
            const int dx = roundDistance(x, c.x, kW);
            const int dy = y - c.y;
            // Flattened below, as clouds are.
            if (dx * dx + dy * dy * (dy > 0 ? 4 : 1) < c.r * c.r)
                return true;
        }
        return false;
    };
    return picture(kW, kH, [&](Painter &p) {
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                if (inCloud(x, y))
                    p.set(x, y, inCloud(x, y + 3) ? 'w' : 'C');
    });
}

// A planet seen from far off: blue seas and green land, white at its poles, its night side dark.
image::Image planet() {
    constexpr int kSize = 64;
    constexpr int kR = 26;
    constexpr int kMiddle = kSize / 2;
    return picture(kSize, kSize, [&](Painter &p) {
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                const int dx = x - kMiddle;
                const int dy = y - kMiddle;
                if (dx * dx + dy * dy >= kR * kR)
                    continue;
                char c = noise(x / 5, y / 4, 51) % 3 == 0 ? 'g' : 'b';
                if (std::abs(dy) > kR - 5)
                    c = 'w';
                // The sun from the top left: past a round shifted that way, night.
                const int nx = dx + 10;
                const int ny = dy + 8;
                if (nx * nx + ny * ny > kR * kR)
                    c = (x + y) % 2 ? 'k' : (c == 'w' ? 'K' : 'b');
                p.set(x, y, c);
            }
    });
}

} // namespace

image::Image backdropArt(BackdropArt which) {
    switch (which) {
    case BackdropArt::kMountains:
        return mountains();
    case BackdropArt::kHills:
        return hills();
    case BackdropArt::kClouds:
        return clouds();
    case BackdropArt::kPlanet:
        break;
    }
    return planet();
}

const char *backdropArtFile(BackdropArt which) {
    switch (which) {
    case BackdropArt::kMountains:
        return "mountains.png";
    case BackdropArt::kHills:
        return "hills.png";
    case BackdropArt::kClouds:
        return "clouds.png";
    case BackdropArt::kPlanet:
        break;
    }
    return "planet.png";
}

bool inKeySymbol(int colour, int x, int y) {
    if (x < 0 || y < 0 || x >= kKeySymbolSize || y >= kKeySymbolSize)
        return false;
    const int dx = std::abs(x - kKeySymbolSize / 2);
    const int dy = std::abs(y - kKeySymbolSize / 2);
    switch (colour) {
    case 0:
        return dx * dx + dy * dy <= 10;
    case 1:
        return true;
    case 2:
        return dx <= (y + 1) / 2;
    case 3:
        return dx + dy <= kKeySymbolSize / 2;
    default:
        return false;
    }
}

Color artColor(char code) {
    switch (code) {
    case 'k':
        return {0, 0, 0};
    case 'b':
        return {0, 0, 170};
    case 'g':
        return {0, 170, 0};
    case 'c':
        return {0, 170, 170};
    case 'r':
        return {170, 0, 0};
    case 'm':
        return {170, 0, 170};
    case 'y':
        return {170, 85, 0};
    case 'W':
        return {170, 170, 170};
    case 'K':
        return {85, 85, 85};
    case 'B':
        return {85, 85, 255};
    case 'G':
        return {85, 255, 85};
    case 'C':
        return {85, 255, 255};
    case 'R':
        return {255, 85, 85};
    case 'M':
        return {255, 85, 255};
    case 'Y':
        return {255, 255, 85};
    case 'w':
        return {255, 255, 255};
    case 's':
        return {255, 187, 136};
    default:
        return {255, 0, 255};
    }
}

const TileSet &builtinTiles() {
    static const TileSet kTiles = makeTiles();
    return kTiles;
}

const SpriteSheet &builtinSprites() {
    static const SpriteSheet kSprites = makeSprites();
    return kSprites;
}

} // namespace reluva::platformer
