// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/sample/sample_game.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/sample/music.h"

#include <system_error>

namespace reluva::platformer {

namespace {

enum class Theme { kMeadow, kCaves, kBase, kClouds };

uint32_t hash(int x, int y, int seed) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(seed) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

// A level drawn in letters first, then made into the theme's tiles:
// '#' ground, 'M' moon rock, '=' a ledge, '/' and '\' slopes, '|' a pole,
// '^' spikes, '~' lava, 'I' ice, 'b' a bridge, 'R' 'B' 'G' 'Y' 'P' doors,
// 'X' a crate, 'W' a wall of the theme's own.
class Builder {
public:
    Builder(int w, int h, Theme theme) : _w(w), _h(h), _theme(theme), _cells(size_t(w) * size_t(h), ' ') {
        _level.create(w, h);
    }

    void set(int x, int y, char c) {
        if (x >= 0 && y >= 0 && x < _w && y < _h)
            _cells[size_t(y) * size_t(_w) + size_t(x)] = c;
    }
    char at(int x, int y) const {
        return x >= 0 && y >= 0 && x < _w && y < _h ? _cells[size_t(y) * size_t(_w) + size_t(x)] : '#';
    }
    void block(int x0, int y0, int x1, int y1, char c = '#') {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                set(x, y, c);
    }
    void ground(int x0, int x1, int top, char c = '#') { block(x0, top, x1, _h - 1, c); }
    void carve(int x0, int y0, int x1, int y1) { block(x0, y0, x1, y1, ' '); }
    void ledge(int x0, int x1, int y) { block(x0, y, x1, y, '='); }
    // Rising to the right from (x, y), a tile up each tile across.
    void slopeUp(int x, int y, int n) {
        for (int i = 0; i < n; ++i) {
            set(x + i, y - i, '/');
            block(x + i, y - i + 1, x + i, _h - 1);
        }
    }
    // Falling to the right from (x, y).
    void slopeDown(int x, int y, int n) {
        for (int i = 0; i < n; ++i) {
            set(x + i, y + i, '\\');
            block(x + i, y + i + 1, x + i, _h - 1);
        }
    }
    void pole(int x, int y0, int y1) { block(x, y0, x, y1, '|'); }
    void spikes(int x0, int x1, int y) { block(x0, y, x1, y, '^'); }
    void lava(int x0, int x1, int y) { block(x0, y, x1, y, '~'); }

    void object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}, int w = 1,
                int h = 1) {
        _level.objects.push_back({type, x, y, w, h, std::move(props)});
    }
    // An exit or a checkpoint: two tiles tall, standing on the tile below (x, y).
    void tall(const std::string &type, int x, int y) { object(type, x, y - 1, {}, 1, 2); }
    void items(const std::string &type, int x0, int x1, int y, int step = 1,
               const std::map<std::string, std::string> &props = {}) {
        for (int x = x0; x <= x1; x += step)
            object(type, x, y, props);
    }
    void door(int x, int y0, int y1, const std::string &color, const std::string &id) {
        const char c = color == "red"      ? 'R'
                       : color == "blue"   ? 'B'
                       : color == "green"  ? 'G'
                       : color == "yellow" ? 'Y'
                                           : 'P';
        block(x, y0, x, y1, c);
        std::map<std::string, std::string> props = {{"color", color}};
        if (!id.empty())
            props["id"] = id;
        object("door", x, y0, props, 1, y1 - y0 + 1);
    }
    void bridge(int x0, int x1, int y, const std::string &id, bool on) {
        block(x0, y, x1, y, 'b');
        object("bridge", x0, y, {{"id", id}, {"on", on ? "on" : "off"}}, x1 - x0 + 1, 1);
    }
    // A platform's way, turned by arrows at each end.
    void platform(int x, int y, const std::string &dir, int ex, int ey, const std::string &back, int speed = 12) {
        object("platform", x, y, {{"dir", dir}, {"speed", std::to_string(speed)}}, 2, 1);
        object("arrow", x, y, {{"dir", dir}});
        object("arrow", ex, ey, {{"dir", back}});
    }

    Level finish(const std::string &name, Color sky, const std::string &music) {
        _level.name = name;
        _level.sky = sky;
        _level.music = music;
        for (int y = 0; y < _h; ++y)
            for (int x = 0; x < _w; ++x) {
                _level.setTile(kFrontPlane, x, y, frontTile(x, y));
                _level.setTile(kBackPlane, x, y, backTile(x, y));
            }
        return _level;
    }

    // Where the base's inside is, walled behind.
    void inside(int x0, int y0, int x1, int y1) {
        _inX0 = x0;
        _inY0 = y0;
        _inX1 = x1;
        _inY1 = y1;
    }

private:
    bool solid(char c) const {
        return c == '#' || c == 'M' || c == 'W' || c == 'X' || c == 'I' || c == '/' || c == '\\';
    }
    bool isInside(int x, int y) const { return x >= _inX0 && x <= _inX1 && y >= _inY0 && y <= _inY1; }

    uint16_t frontTile(int x, int y) const {
        const char c = at(x, y);
        const bool open = !solid(at(x, y - 1)) && at(x, y - 1) != '|';
        switch (c) {
        case '#':
            switch (_theme) {
            case Theme::kCaves:
                return open ? tile::kCaveFloor : tile::kCaveRock;
            case Theme::kBase:
                return open ? tile::kBaseFloor : tile::kBaseBlock;
            default:
                if (open) {
                    if (!solid(at(x - 1, y)))
                        return tile::kGrassLeft;
                    if (!solid(at(x + 1, y)))
                        return tile::kGrassRight;
                    return tile::kGrass;
                }
                return hash(x, y, 1) % 5 == 0 ? tile::kDirtStones : tile::kDirt;
            }
        case 'M':
            return open ? tile::kMoonSurface : tile::kMoonRock;
        case 'W':
            return _theme == Theme::kCaves ? tile::kCaveRock : _theme == Theme::kBase ? tile::kBaseBlock : tile::kStone;
        case 'X':
            return tile::kCrate;
        case '=':
            return _theme == Theme::kClouds ? tile::kCloud : _theme == Theme::kBase ? tile::kBaseLedge : tile::kPlank;
        case '/':
            return _theme == Theme::kCaves  ? tile::kCaveSlopeUp
                   : _theme == Theme::kBase ? tile::kBaseSlopeUp
                                            : tile::kSlopeUp;
        case '\\':
            return _theme == Theme::kCaves  ? tile::kCaveSlopeDown
                   : _theme == Theme::kBase ? tile::kBaseSlopeDown
                                            : tile::kSlopeDown;
        case '|':
            if (at(x, y - 1) != '|')
                return tile::kPoleTop;
            return solid(at(x, y + 1)) ? tile::kPoleBase : tile::kPole;
        case '^':
            return tile::kSpikes;
        case '~':
            return at(x, y - 1) == '~' ? tile::kLavaDeep : tile::kLava;
        case 'I':
            return tile::kIce;
        case 'b':
            return tile::kBridge;
        case 'R':
            return tile::kDoorRed;
        case 'B':
            return tile::kDoorBlue;
        case 'G':
            return tile::kDoorGreen;
        case 'Y':
            return tile::kDoorYellow;
        case 'P':
            return tile::kDoorPlain;
        default:
            return tile::kEmpty;
        }
    }

    uint16_t backTile(int x, int y) const {
        const char c = at(x, y);
        const uint32_t h = hash(x, y, 7);
        switch (_theme) {
        case Theme::kCaves:
            if (c == '|' || c == ' ' || c == '=' || c == 'b' || c == '~' || c == '^') {
                if (c == ' ' && solid(at(x, y + 1)) && h % 9 == 0)
                    return tile::kMushroom;
                if (c == ' ' && (solid(at(x - 1, y)) || solid(at(x + 1, y))) && h % 13 == 0)
                    return tile::kTorch;
                if (c == ' ' && h % 31 == 0)
                    return tile::kCrystal;
                return h % 4 == 0 ? tile::kCave2 : tile::kCave;
            }
            return tile::kEmpty;
        case Theme::kBase:
            if (solid(c))
                return tile::kEmpty;
            if (isInside(x, y)) {
                if (h % 97 == 0)
                    return tile::kBaseScreen;
                if (h % 61 == 0)
                    return tile::kBaseWindow;
                if (h % 53 == 0)
                    return tile::kLamp;
                if (h % 41 == 0)
                    return tile::kPanel;
                return tile::kBaseWall;
            }
            return h % 9 == 0 ? tile::kStars : h % 13 == 0 ? tile::kStars2 : tile::kEmpty;
        default:
            if (c != ' ')
                return tile::kEmpty;
            // Flowers and grass on the meadow's ground; trees now and then.
            if (y + 1 < _h && at(x, y + 1) == '#' && frontTile(x, y + 1) != tile::kDirt) {
                if (_theme == Theme::kMeadow && x % 13 == 5 && at(x, y - 1) == ' ' && at(x, y - 2) == ' ')
                    return tile::kTrunk;
                if (h % 7 == 0)
                    return tile::kFlowers;
                if (h % 11 == 0)
                    return tile::kTallGrass;
                if (h % 17 == 0)
                    return tile::kBush;
            }
            if (_theme == Theme::kMeadow) {
                if (y + 2 < _h && at(x, y + 2) == '#' && at(x, y + 1) == ' ' && x % 13 == 5)
                    return tile::kTrunk;
                for (int dx = -1; dx <= 1; ++dx)
                    for (int dy = 3; dy <= 4; ++dy)
                        if ((x + dx) % 13 == 5 && y + dy < _h && at(x + dx, y + dy) == '#' &&
                            at(x + dx, y + dy - 1) == ' ' && at(x + dx, y + dy - 2) == ' ' &&
                            at(x + dx, y + dy - 3) == ' ')
                            return tile::kLeaves;
            }
            return tile::kEmpty;
        }
    }

    int _w;
    int _h;
    Theme _theme;
    std::vector<char> _cells;
    Level _level;
    int _inX0 = -1;
    int _inY0 = -1;
    int _inX1 = -2;
    int _inY1 = -2;
};

Level meadow() {
    Builder b(120, 28, Theme::kMeadow);
    b.ground(0, 33, 23);
    b.object("start", 3, 22);
    b.object("sign", 6, 22, {{"text", "Welcome to Skyseed Valley! Find a sky seed in each land, and the exit door."}});
    b.items("points", 9, 13, 21, 2);
    // A hill, a walker on it, drops above.
    b.slopeUp(14, 22, 3);
    b.ground(17, 24, 20);
    b.slopeDown(25, 20, 3);
    b.object("walker", 20, 19);
    b.ledge(18, 22, 16);
    b.items("drop", 18, 22, 15);
    // A pit of spikes, a plank to cross it by.
    b.ground(34, 41, 26);
    b.spikes(34, 41, 25);
    b.ledge(36, 38, 20);
    b.object("points", 37, 19, {{"value", "200"}});
    b.ground(42, 60, 23);
    b.tall("checkpoint", 44, 22);
    b.object("hopper", 48, 22);
    // A pole up to two ledges.
    b.pole(52, 10, 22);
    b.ledge(53, 58, 13);
    b.items("points", 55, 57, 12, 2, {{"value", "500"}});
    b.object("ammo", 54, 12);
    b.ledge(46, 50, 9);
    b.object("life", 48, 8);
    // Ledges in a stair to the red key.
    b.ground(61, 81, 23);
    b.ledge(62, 65, 20);
    b.ledge(66, 69, 17);
    b.ledge(62, 65, 14);
    b.ledge(66, 69, 11);
    b.object("key", 68, 10, {{"color", "red"}});
    b.items("drop", 62, 65, 13);
    b.object("flyer", 74, 15);
    b.object("sign", 78, 22, {{"text", "Too high to jump? Hold on to a ledge's edge as you fall, and climb up."}});
    b.block(82, 0, 82, 19, 'W');
    b.door(82, 20, 22, "red", "");
    b.ground(82, 119, 23);
    // A wall to climb by its ledge, or to bounce over on the pogo stick.
    b.block(92, 19, 97, 22);
    b.object("points", 94, 18, {{"value", "1000"}});
    b.object("hopper", 102, 22, {{"skill", "normal"}});
    b.object("walker", 88, 22, {{"skill", "hard"}});
    b.ledge(104, 105, 20);
    b.ledge(107, 109, 17);
    b.object("goal", 108, 16);
    b.tall("exit", 116, 22);
    return b.finish("Bramble Meadow", {85, 170, 255}, "meadow.mid");
}

Level caves() {
    Builder b(100, 40, Theme::kCaves);
    b.block(0, 0, 99, 39);
    // The first cave: a dropper on its ceiling, lava and the bridge that a switch puts over it.
    b.carve(2, 26, 30, 33);
    b.object("start", 4, 33);
    b.items("points", 8, 12, 32, 2, {{"value", "200"}});
    b.object("dropper", 14, 26);
    b.carve(18, 34, 25, 34);
    b.lava(18, 25, 35);
    b.bridge(18, 25, 34, "bridge1", false);
    b.object("switch", 15, 33, {{"target", "bridge1"}});
    b.object("sign", 11, 33, {{"text", "Press up at a switch to work it."}});
    // The second: ledges up to a pole.
    b.carve(26, 20, 50, 33);
    b.tall("checkpoint", 28, 33);
    b.ledge(30, 34, 29);
    b.ledge(36, 40, 25);
    b.ledge(42, 46, 21);
    b.items("drop", 30, 34, 28);
    b.object("flyer", 38, 23);
    b.block(44, 30, 50, 33);
    b.object("points", 47, 29, {{"value", "1000"}});
    b.carve(27, 13, 27, 19);
    b.pole(27, 6, 33);
    // Above: the blue key, and the door it opens.
    b.carve(10, 4, 60, 12);
    b.object("key", 12, 12, {{"color", "blue"}});
    b.object("hopper", 40, 12);
    b.object("dropper", 50, 4, {{"skill", "normal"}});
    b.items("points", 30, 38, 11, 2);
    b.carve(60, 10, 62, 12);
    b.door(61, 10, 12, "blue", "");
    // The last: down by ledges over a lake of lava to the exit.
    b.carve(63, 4, 97, 34);
    b.ledge(63, 70, 13);
    b.ledge(73, 78, 17);
    b.ledge(66, 71, 21);
    b.ledge(75, 80, 25);
    b.ledge(84, 89, 29);
    b.lava(63, 82, 34);
    b.object("goal", 68, 20);
    b.object("flyer", 80, 15);
    b.object("life", 76, 24);
    b.object("ammo", 86, 28);
    b.tall("exit", 95, 34);
    return b.finish("Crystal Caves", {0, 0, 0}, "caves.mid");
}

Level base() {
    Builder b(100, 26, Theme::kBase);
    b.inside(20, 2, 99, 22);
    b.ground(0, 19, 22, 'M');
    b.object("start", 2, 21);
    b.object("charger", 14, 21);
    b.items("points", 6, 10, 20, 2, {{"value", "200"}});
    // The base: walls, a roof, and a way in.
    b.block(20, 2, 99, 2, 'W');
    b.block(20, 3, 20, 18, 'W');
    b.block(99, 3, 99, 21, 'W');
    b.ground(20, 99, 22);
    b.object("guard", 30, 21);
    b.ledge(24, 28, 19);
    b.ledge(31, 35, 16);
    b.object("key", 33, 15, {{"color", "green"}});
    b.object("switch", 36, 21, {{"target", "zap3"}});
    b.object("sign", 23, 21, {{"text", "Beams come and go: wait for them. The switch stops the last one."}});
    // Beams in turn, then one that's always on until switched off.
    b.block(38, 3, 47, 14, 'W');
    b.object("zapper", 40, 15, {{"id", "zap1"}, {"on_ticks", "50"}, {"off_ticks", "70"}}, 1, 7);
    b.object("zapper", 43, 15, {{"id", "zap2"}, {"on_ticks", "50"}, {"off_ticks", "70"}, {"delay", "60"}}, 1, 7);
    b.object("zapper", 46, 15, {{"id", "zap3"}, {"on_ticks", "1"}, {"off_ticks", "0"}}, 1, 7);
    // A platform over spikes.
    b.spikes(50, 60, 21);
    b.platform(49, 20, "right", 59, 20, "left");
    b.items("points", 52, 58, 17, 3, {{"value", "500"}});
    // The green gem's holder opens the door; darts fall between them.
    b.object("holder", 66, 21, {{"color", "green"}, {"target", "door1"}});
    b.object("shooter", 70, 3, {{"dir", "down"}, {"interval", "90"}});
    b.door(74, 19, 21, "none", "door1");
    b.block(74, 3, 74, 18, 'W');
    // A pole up to the sky seed.
    b.object("charger", 78, 21, {{"dir", "right"}});
    b.pole(80, 6, 21);
    b.ledge(81, 90, 8);
    b.object("goal", 86, 7);
    b.object("points", 88, 7, {{"value", "5000"}});
    b.object("dropper", 84, 3);
    b.object("ammo", 92, 21);
    b.tall("exit", 97, 21);
    return b.finish("Moon Base", {0, 0, 0}, "caves.mid");
}

Level clouds() {
    Builder b(120, 36, Theme::kClouds);
    b.block(0, 30, 10, 31);
    b.object("start", 2, 29);
    b.object("sign", 5, 29, {{"text", "Don't look down! Falling platforms sink while stood on."}});
    b.ledge(13, 16, 28);
    b.ledge(19, 22, 25);
    b.items("drop", 19, 22, 24);
    b.ledge(25, 28, 27);
    b.object("fallplat", 31, 26, {}, 2, 1);
    b.object("fallplat", 35, 24, {}, 2, 1);
    // An island of ice.
    b.block(39, 24, 48, 24, 'I');
    b.block(39, 25, 48, 25);
    b.object("walker", 44, 23);
    b.items("points", 41, 47, 22, 3, {{"value", "500"}});
    b.platform(50, 24, "right", 60, 24, "left");
    b.block(63, 22, 72, 23);
    b.tall("checkpoint", 65, 21);
    b.object("hopper", 70, 21);
    // A lift up to the high clouds.
    b.platform(74, 22, "up", 74, 10, "down", 10);
    b.ledge(77, 81, 11);
    b.object("flyer", 85, 6);
    b.ledge(84, 88, 9);
    b.object("life", 86, 8);
    b.ledge(91, 95, 12);
    b.items("points", 91, 95, 11, 2, {{"value", "1000"}});
    b.pole(98, 13, 22);
    b.ledge(96, 97, 13);
    b.block(96, 23, 112, 24);
    b.ledge(100, 102, 20);
    b.ledge(104, 106, 17);
    b.object("goal", 105, 16);
    b.object("charger", 103, 22, {{"skill", "normal"}});
    b.tall("exit", 110, 22);
    return b.finish("Cloud Tops", {85, 85, 255}, "meadow.mid");
}

// The world map, from above: its own letters, '.' grass, ':' a path, '~'
// water, 'T' trees, 'R' rocks, 'H' hills, '=' a bridge, 'X' a gate on one.
Level worldMap() {
    const int w = 48;
    const int h = 34;
    std::vector<char> cells(size_t(w) * size_t(h), '.');
    const auto set = [&](int x, int y, char c) {
        if (x >= 0 && y >= 0 && x < w && y < h)
            cells[size_t(y) * size_t(w) + size_t(x)] = c;
    };
    const auto at = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < w && y < h ? cells[size_t(y) * size_t(w) + size_t(x)] : 'T';
    };
    const auto rect = [&](int x0, int y0, int x1, int y1, char c) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                set(x, y, c);
    };
    // A path from one point to another: across first, then up or down.
    const auto path = [&](int x0, int y0, int x1, int y1) {
        for (int x = std::min(x0, x1); x <= std::max(x0, x1); ++x)
            if (at(x, y0) == '.')
                set(x, y0, ':');
        for (int y = std::min(y0, y1); y <= std::max(y0, y1); ++y)
            if (at(x1, y) == '.')
                set(x1, y, ':');
    };
    rect(22, 0, 23, h - 1, '~');
    rect(24, 12, w - 1, 13, '~');
    rect(22, 26, 23, 26, 'X');
    rect(36, 12, 37, 13, 'X');
    rect(39, 22, 43, 25, 'H');
    path(6, 28, 12, 28);
    path(12, 28, 12, 24);
    path(6, 28, 6, 20);
    path(6, 20, 8, 20);
    path(8, 20, 8, 14);
    path(12, 26, 21, 26);
    path(24, 26, 30, 26);
    path(30, 26, 30, 18);
    path(30, 18, 36, 18);
    path(36, 18, 36, 14);
    path(36, 11, 36, 6);
    path(36, 6, 38, 6);
    path(12, 28, 18, 28);
    path(18, 28, 18, 30);
    path(8, 14, 3, 14);
    path(3, 14, 3, 10);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
                set(x, y, 'T');
                continue;
            }
            if (at(x, y) != '.')
                continue;
            // Trees and rocks, but not beside a path.
            bool nearPath = false;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    nearPath = nearPath || at(x + dx, y + dy) == ':' || at(x + dx, y + dy) == 'X';
            const uint32_t r = hash(x, y, 3);
            if (!nearPath && r % 4 == 0)
                set(x, y, 'T');
            else if (!nearPath && r % 29 == 0)
                set(x, y, 'R');
        }

    Level level;
    level.create(w, h);
    level.kind = LevelKind::kMap;
    level.name = "Skyseed Valley";
    level.sky = {0, 0, 0};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const char c = at(x, y);
            uint16_t back = hash(x, y, 5) % 14 == 0 ? tile::kMapFlowers : tile::kMapGrass;
            uint16_t front = tile::kEmpty;
            switch (c) {
            case ':':
                back = tile::kMapPath;
                break;
            case '~':
                front = tile::kMapWater;
                break;
            case 'T':
                front = tile::kMapTree;
                break;
            case 'R':
                front = tile::kMapRock;
                break;
            case 'H':
                front = tile::kMapHill;
                break;
            case 'X':
                back = tile::kMapBridge;
                front = tile::kMapGate;
                break;
            default:
                break;
            }
            level.setTile(kBackPlane, x, y, back);
            level.setTile(kFrontPlane, x, y, front);
        }
    const auto object = [&](const std::string &type, int x, int y, std::map<std::string, std::string> props = {},
                            int ow = 1,
                            int oh = 1) { level.objects.push_back({type, x, y, ow, oh, std::move(props)}); };
    object("start", 6, 28);
    object("sign", 7, 29, {{"text", "Four sky seeds were stolen from the valley. Bring them home!"}});
    object("entrance", 12, 24, {{"level", "meadow.lvl"}});
    object("entrance", 8, 14, {{"level", "caves.lvl"}});
    object("entrance", 30, 26, {{"level", "base.lvl"}});
    object("entrance", 38, 6, {{"level", "clouds.lvl"}});
    object("gate", 22, 26, {{"level", "caves.lvl"}}, 2, 1);
    object("gate", 36, 12, {{"level", "base.lvl"}}, 2, 2);
    object("teleport", 18, 30, {{"id", "tele1"}, {"target", "tele2"}});
    object("teleport", 3, 10, {{"id", "tele2"}, {"target", "tele1"}});
    return level;
}

Error writeBytes(const std::filesystem::path &path, const std::vector<uint8_t> &bytes) {
    if (!writeFile(path, bytes))
        return Error::fail("can't write " + path.string());
    return Error::success();
}

const char *const kStory = "Long ago the people of Skyseed Valley planted four seeds that grew\n"
                           "into the islands floating over their fields. Last night the seeds were\n"
                           "taken, and the islands have begun to sink.\n"
                           "\n"
                           "Someone has to bring them back: through the meadow, down the crystal\n"
                           "caves, into the moon base and up to the cloud tops.\n"
                           "\n"
                           "Grab your pogo stick. It's going to be a bumpy day.\n";

const char *const kEnding = "The four sky seeds are home, and the islands rise again over the valley.\n"
                            "\n"
                            "Thank you for playing Skyseed Valley, the Platformer engine's sample\n"
                            "game. Open the level editor from the main menu to change it, or to make\n"
                            "a game of your own.\n";

const char *const kReadme = "Skyseed Valley\n"
                            "==============\n"
                            "\n"
                            "The sample game of Reluva's Platformer engine: four levels and a world\n"
                            "map, every tile, sprite, sound and tune of them the engine's own.\n"
                            "\n"
                            "Walk with the arrow keys, jump with Ctrl, bounce on the pogo stick with\n"
                            "Alt and shoot with Space. Up at a door, a switch or a sign uses it; on\n"
                            "the map, jump to go into a level. Enter shows the status window and\n"
                            "Escape the menu.\n"
                            "\n"
                            "Everything here can be changed: game.ini, the levels in levels/, the\n"
                            "music in music/. The level editor is on the main menu.\n";

} // namespace

Project sampleProject(const std::string &title) {
    Project p;
    p.title = title.empty() ? "Skyseed Valley" : title;
    p.author = "The Reluva contributors";
    p.start = "world.lvl";
    p.goalCount = 4;
    p.goalName = "sky seeds";
    p.titleMusic = "title.mid";
    p.mapMusic = "map.mid";
    return p;
}

std::vector<std::pair<std::string, Level>> sampleLevels() {
    return {{"world.lvl", worldMap()},
            {"meadow.lvl", meadow()},
            {"caves.lvl", caves()},
            {"base.lvl", base()},
            {"clouds.lvl", clouds()}};
}

Error writeNewGame(const std::filesystem::path &dir, const std::string &title, bool empty) {
    if (fs::findFile(dir, kProjectFile))
        return Error::fail(dir.string() + " already has a game.ini: a new game isn't made over it");
    std::error_code ec;
    std::filesystem::create_directories(dir / kLevelsFolder, ec);
    if (ec)
        return Error::fail("can't make the folder " + (dir / kLevelsFolder).string());
    if (empty) {
        Project p;
        p.title = title.empty() ? "Untitled Game" : title;
        p.start = "level1.lvl";
        Level level;
        level.create(40, 15);
        level.name = "Level 1";
        level.sky = {85, 170, 255};
        level.final = true; // finished, it wins, with the game's ending.txt once it has one
        for (int x = 0; x < level.width; ++x)
            for (int y = 12; y < level.height; ++y)
                level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
        level.objects.push_back({"start", 2, 11, 1, 1, {}});
        level.objects.push_back({"exit", 36, 10, 1, 2, {}});
        if (const Error e = writeText(dir / kProjectFile, writeProject(p)))
            return e;
        return saveLevel(dir / kLevelsFolder / "level1.lvl", level);
    }
    std::filesystem::create_directories(dir / kMusicFolder, ec);
    if (ec)
        return Error::fail("can't make the folder " + (dir / kMusicFolder).string());
    if (const Error e = writeText(dir / kProjectFile, writeProject(sampleProject(title))))
        return e;
    for (const auto &[file, level] : sampleLevels())
        if (const Error e = saveLevel(dir / kLevelsFolder / file, level))
            return e;
    for (const char *tune : {"title", "map", "meadow", "caves"})
        if (const Error e = writeBytes(dir / kMusicFolder / (std::string(tune) + ".mid"), writeMidi(sampleTune(tune))))
            return e;
    for (const auto &[name, text] : {std::pair{"story.txt", kStory}, {"ending.txt", kEnding}, {"readme.txt", kReadme}})
        if (const Error e = writeText(dir / name, text))
            return e;
    return Error::success();
}

} // namespace reluva::platformer
