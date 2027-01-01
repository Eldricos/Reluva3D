// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/tile_edit.h"

#include "engines/tilepuzzle/editor/strokes.h"
#include "engines/tilepuzzle/formats/text_file.h"

#include <algorithm>
#include <iterator>
#include <string>

namespace reluva::tilepuzzle {

namespace {

// Each has some 22 KB.
constexpr size_t kMostUndo = 200;

// In Tile's order.
constexpr const char *kNames[] = {
    "Floor",
    "Flagstones",
    "Stone wall",
    "Brick wall",
    "Idol",
    "Torch, first picture",
    "Torch, second picture",
    "Water, first picture",
    "Water, second picture",
    "Stepping stone",
    "Sand",
    "Ice",
    "Rollers up",
    "Rollers right",
    "Rollers down",
    "Rollers left",
    "Red door",
    "Blue door",
    "Green door",
    "Yellow door",
    "Gate, shut",
    "Gate, open",
    "Switch",
    "Pressure plate, up",
    "Pressure plate, down",
    "Sign",
    "Exit, shut",
    "Exit, open",
    "Gem, first picture",
    "Gem, second picture",
    "Red key",
    "Blue key",
    "Green key",
    "Yellow key",
    "Boulder",
    "Venom",
    "Player going down, first foot",
    "Player going down, second foot",
    "Player going up, first foot",
    "Player going up, second foot",
    "Player going right, first foot",
    "Player going right, second foot",
    "Player going left, first foot",
    "Player going left, second foot",
    "Player, dead",
    "Spider, first picture",
    "Spider, second picture",
    "Scorpion going up",
    "Scorpion going right",
    "Scorpion going down",
    "Scorpion going left",
    "Beetle going up",
    "Beetle going right",
    "Beetle going down",
    "Beetle going left",
    "Snake looking right",
    "Snake looking left",
    "Mummy, first foot",
    "Mummy, second foot",
    "Cracked wall",
    "Crumbling floor",
    "Pit",
    "One-way up",
    "One-way right",
    "One-way down",
    "One-way left",
    "Teleporter, first picture",
    "Teleporter, second picture",
    "Burrow, shut",
    "Burrow, open",
    "Spiked boots",
    "Flippers",
    "Heavy boots",
    "Powder keg",
    "Lit keg, first picture",
    "Lit keg, second picture",
    "Blast, first picture",
    "Blast, second picture",
    "Golem going up",
    "Golem going right",
    "Golem going down",
    "Golem going left",
    "Golem at rest, looking up",
    "Golem at rest, looking right",
    "Golem at rest, looking down",
    "Golem at rest, looking left",
    "Level door",
    "Level door, shut",
    "Level door, beaten",
    "Fire, first picture",
    "Fire, second picture",
    "Fire jets, off",
    "Fire jets lit, first picture",
    "Fire jets lit, second picture",
    "Fireproof boots",
    "Mine, first picture",
    "Mine, second picture",
    "Trap, set",
    "Trap, open",
    "Dirt",
    "Secret door, in the editor",
    "Invisible wall, in the editor",
    "Fake wall, in the editor",
    "Gem gate, shut",
    "Gem gate, open",
    "Brazier, in the dark",
    "Brazier lit, first picture",
    "Brazier lit, second picture",
    "Treasure, first picture",
    "Treasure, second picture",
    "Lantern",
    "Ice corner, walls up and left",
    "Ice corner, walls up and right",
    "Ice corner, walls down and right",
    "Ice corner, walls down and left",
    "Snake looking up",
    "Snake looking down",
    "Statue looking up",
    "Statue looking right",
    "Statue looking down",
    "Statue looking left",
    "Dart going up",
    "Dart going right",
    "Dart going down",
    "Dart going left",
    "Goal square",
    "Thief",
    "Boulder on a goal square",
    "Lever",
    "Lever, pulled",
    "Crystal",
    "Crystal, lit",
    "Pipe up",
    "Pipe right",
    "Pipe down",
    "Pipe left",
    "Broken pipe",
    "Running water going up",
    "Running water going right",
    "Running water going down",
    "Running water going left",
    "Lamp up",
    "Lamp right",
    "Lamp down",
    "Lamp left",
    "Beam, from the middle up",
    "Beam, from the middle right",
    "Beam, from the middle down",
    "Beam, from the middle left",
    "Mirror, like /",
    "Mirror, like \\",
    "Boulder maker, up",
    "Boulder maker, right",
    "Boulder maker, down",
    "Boulder maker, left",
    "Thin wall, upright",
    "Thin wall, level",
    "Spear's hole, up",
    "Spear's hole, right",
    "Spear's hole, down",
    "Spear's hole, left",
    "Spear's tip, up",
    "Spear's tip, right",
    "Spear's tip, down",
    "Spear's tip, left",
    "Spear's shaft, upright",
    "Spear's shaft, level",
};
static_assert(std::size(kNames) == size_t(Tile::kCount));

bool isIn(Tile tile, Tile first, Tile last) {
    return tile >= first && tile <= last;
}

bool isEmpty(const TilePixels &picture) {
    return std::all_of(picture.begin(), picture.end(), [](uint8_t c) { return c == kClear; });
}

bool isInside(Point p) {
    return p.x >= 0 && p.y >= 0 && p.x < kTileSize && p.y < kTileSize;
}

size_t indexOf(Point p) {
    return size_t(p.y * kTileSize + p.x);
}

} // namespace

const char *tileName(Tile tile) {
    return kNames[size_t(tile)];
}

bool isLinked(Tile tile) {
    return isIn(tile, Tile::kGateShut, Tile::kPlateDown) || isIn(tile, Tile::kTeleporter1, Tile::kBurrowOpen) ||
           isIn(tile, Tile::kGolemUp, Tile::kGolemRestLeft) || isIn(tile, Tile::kJetsOff, Tile::kJetsOn2) ||
           isIn(tile, Tile::kTrapSet, Tile::kTrapOpen) || isIn(tile, Tile::kLever, Tile::kCrystalLit) ||
           isIn(tile, Tile::kMakerUp, Tile::kMakerLeft) || isIn(tile, Tile::kSpearHoleUp, Tile::kSpearHoleLeft);
}

bool isOfGround(Tile tile) {
    return tile < Tile::kGem1 || isIn(tile, Tile::kCrackedWall, Tile::kBurrowOpen) ||
           isIn(tile, Tile::kLevelDoor, Tile::kJetsOn2) || isIn(tile, Tile::kMine1, Tile::kBrazierLit2) ||
           isIn(tile, Tile::kIceCornerUpLeft, Tile::kIceCornerDownLeft) || isIn(tile, Tile::kGoal, Tile::kThief) ||
           isIn(tile, Tile::kLever, Tile::kLampLeft) || isIn(tile, Tile::kMakerUp, Tile::kMakerLeft) ||
           isIn(tile, Tile::kSpearHoleUp, Tile::kSpearHoleLeft);
}

Tile otherFrame(Tile tile) {
    constexpr Tile kFirst[] = {
        Tile::kTorch1,      Tile::kWater1,  Tile::kGem1,   Tile::kPlayerDown1, Tile::kPlayerUp1, Tile::kPlayerRight1,
        Tile::kPlayerLeft1, Tile::kSpider1, Tile::kMummy1, Tile::kTeleporter1, Tile::kKegLit1,   Tile::kBlast1,
        Tile::kFire1,       Tile::kJetsOn1, Tile::kMine1,  Tile::kBrazierLit1, Tile::kTreasure1};
    for (const Tile first : kFirst) {
        const Tile second = Tile(int(first) + 1);
        if (tile == first)
            return second;
        if (tile == second)
            return first;
    }
    return tile;
}

std::vector<std::pair<Tile, TilePixels>> otherWays(Tile tile, const TilePixels &picture) {
    // Those seen from above, or that lie on the floor: up, right, down and left.
    for (const Tile up :
         {Tile::kRollerUp, Tile::kScorpionUp, Tile::kBeetleUp, Tile::kOneWayUp, Tile::kDartUp, Tile::kPipeUp,
          Tile::kFlowUp, Tile::kLampUp, Tile::kBeamUp, Tile::kMakerUp, Tile::kSpearHoleUp, Tile::kSpearTipUp}) {
        const int way = int(tile) - int(up);
        if (way < 0 || way > 3)
            continue;
        // As the engine's own are made: left is right mirrored, not turned round.
        const TilePixels right = way == 1   ? picture
                                 : way == 3 ? mirrored(picture)
                                 : way == 2 ? rotated(rotated(rotated(picture)))
                                            : mirrored(rotated(rotated(rotated(picture))));
        const TilePixels all[] = {rotated(mirrored(right)), right, rotated(right), mirrored(right)};
        std::vector<std::pair<Tile, TilePixels>> others;
        for (int d = 0; d < 4; ++d)
            if (d != way)
                others.emplace_back(Tile(int(up) + d), all[d]);
        return others;
    }
    if (isIn(tile, Tile::kIceCornerUpLeft, Tile::kIceCornerDownLeft)) {
        std::vector<std::pair<Tile, TilePixels>> others;
        TilePixels turning = picture;
        for (int quarters = 1; quarters < 4; ++quarters) {
            turning = rotated(turning);
            const int corner = (int(tile) - int(Tile::kIceCornerUpLeft) + quarters) & 3;
            others.emplace_back(Tile(int(Tile::kIceCornerUpLeft) + corner), turning);
        }
        return others;
    }
    for (const Tile upright : {Tile::kThinUpright, Tile::kSpearUpright}) {
        const Tile level = Tile(int(upright) + 1);
        if (tile == upright)
            return {{level, rotated(picture)}};
        if (tile == level)
            return {{upright, rotated(rotated(rotated(picture)))}};
    }
    constexpr std::pair<Tile, Tile> kMirrored[] = {
        {Tile::kPlayerDown1, Tile::kPlayerDown2},    {Tile::kPlayerUp1, Tile::kPlayerUp2},
        {Tile::kPlayerRight1, Tile::kPlayerLeft1},   {Tile::kPlayerRight2, Tile::kPlayerLeft2},
        {Tile::kSnakeRight, Tile::kSnakeLeft},       {Tile::kMummy1, Tile::kMummy2},
        {Tile::kGolemRight, Tile::kGolemLeft},       {Tile::kGolemRestRight, Tile::kGolemRestLeft},
        {Tile::kStatueRight, Tile::kStatueLeft},     {Tile::kLever, Tile::kLeverPulled},
        {Tile::kMirrorRising, Tile::kMirrorFalling},
    };
    for (const auto &[a, b] : kMirrored)
        if (tile == a || tile == b)
            return {{tile == a ? b : a, mirrored(picture)}};
    return {};
}

TileEdit::TileEdit(const Art &art) {
    for (size_t t = 0; t < _now.size(); ++t)
        _now[t] = art.pixels(Tile(t));
    _saved = _before.pictures = _now;
}

bool TileEdit::isGames(Tile tile) const {
    return pixels(tile) != own(tile) && !isEmpty(pixels(tile));
}

void TileEdit::begin(Tile tile) {
    _before = {tile, _now};
}

void TileEdit::commit() {
    if (_now == _before.pictures)
        return;
    _undo.push_back(_before);
    if (_undo.size() > kMostUndo)
        _undo.erase(_undo.begin());
    _redo.clear();
    _before.pictures = _now;
}

void TileEdit::line(Tile tile, Point from, Point to, uint8_t color) {
    eachOnLine(from, to, [&](Point p) {
        if (isInside(p))
            _now[size_t(tile)][indexOf(p)] = color;
    });
}

void TileEdit::fill(Tile tile, Point at, uint8_t color) {
    TilePixels &picture = _now[size_t(tile)];
    const uint8_t was = picture[indexOf(at)];
    if (was == color)
        return;
    std::vector<Point> open{at};
    while (!open.empty()) {
        const Point p = open.back();
        open.pop_back();
        if (!isInside(p) || picture[indexOf(p)] != was)
            continue;
        picture[indexOf(p)] = color;
        for (Direction d : kDirections)
            open.push_back({p.x + stepX(d), p.y + stepY(d)});
    }
}

void TileEdit::shift(Tile tile, Direction way) {
    const TilePixels from = pixels(tile);
    for (int y = 0; y < kTileSize; ++y)
        for (int x = 0; x < kTileSize; ++x)
            _now[size_t(tile)][indexOf({x, y})] =
                from[indexOf({(x - stepX(way)) & (kTileSize - 1), (y - stepY(way)) & (kTileSize - 1)})];
}

bool TileEdit::step(std::vector<Step> &from, std::vector<Step> &to, Tile &tile) {
    if (from.empty())
        return false;
    tile = from.back().tile;
    to.push_back({tile, _now});
    _now = from.back().pictures;
    from.pop_back();
    return true;
}

Error TileEdit::save(const std::filesystem::path &file) {
    if (!isUnsaved())
        return Error::success();
    image::Image sheet;
    std::error_code ec;
    if (std::filesystem::exists(file, ec))
        if (Error err = readSheet(file, sheet))
            return err;
    for (size_t t = 0; t < _now.size(); ++t) {
        if (_now[t] == _saved[t])
            continue;
        TilePixels nothing;
        nothing.fill(kClear);
        putOnSheet(sheet, Tile(t), isGames(Tile(t)) ? _now[t] : nothing);
    }
    const std::vector<uint8_t> png = image::encodePng(sheet);
    if (Error err = writeTextFile(file, std::string(png.begin(), png.end())))
        return err;
    _saved = _now;
    return Error::success();
}

void TileEdit::showIn(Art &art) const {
    for (size_t t = 0; t < _now.size(); ++t)
        art.setPixels(Tile(t), isGames(Tile(t)) ? _now[t] : own(Tile(t)));
}

} // namespace reluva::tilepuzzle
