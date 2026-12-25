// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: tile groups, their rules in tiles.ini, the tiles
// they pick by their neighbours, and the editor's group brush
// (docs/engines/platformer/formats/tiles-ini.md#groups).

#include "common/stream.h"
#include "engines/platformer/editor/autotile.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/formats/tileset.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/sample/sample_game.h"

#include "tests/engines/platformer/unit/editing.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::platformer;
using namespace reluva::platformer::editing;

namespace {

// Where the editor's Group Brush row is in the palette's panel, and its Groups button.
constexpr int kGroupBrushX = 520;
constexpr int kGroupBrushY = 260;
constexpr int kGroupsButtonX = 490;
constexpr int kGroupsButtonY = 274;

const TileGroup &builtinGroup(const std::string &name) {
    const std::vector<TileGroup> &groups = builtinTiles().groups;
    const auto it = std::find_if(groups.begin(), groups.end(), [&](const TileGroup &g) { return g.name == name; });
    CHECK(it != groups.end());
    return it != groups.end() ? *it : groups.front();
}

TileRule rule(const char *pattern, std::vector<uint16_t> tiles) {
    TileRule r;
    CHECK(parsePattern(pattern, r));
    r.tiles = std::move(tiles);
    return r;
}

// The level's tile at a point of the screen, at the editor's 200% zoom.
std::pair<int, int> tileAt(const Editor &ed, int sx, int sy) {
    const auto down = [](int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); };
    return {down(ed.viewAt().first + sx / 2, kTileSize), down(ed.viewAt().second + (sy - 20) / 2, kTileSize)};
}

// An empty level of w x h tiles.
Level emptyLevel(int w, int h) {
    Level level;
    level.create(w, h);
    return level;
}

void testFormat() {
    // Patterns: the sides, then the corners when any is set.
    TileRule r;
    CHECK(parsePattern("10*1", r));
    CHECK(r.same == (neighbour::kUp | neighbour::kLeft) && r.other == neighbour::kRight);
    CHECK(writePattern(r) == "10*1");
    CHECK(parsePattern("****0**1", r));
    CHECK(r.same == neighbour::kUpLeft && r.other == neighbour::kUpRight);
    CHECK(writePattern(r) == "****0**1");
    CHECK(!parsePattern("10*", r) && !parsePattern("10*12", r) && !parsePattern("1x**", r));

    std::vector<TileInfo> info(20);
    info[1].solid = side::kAll;
    std::vector<TileGroup> groups(2);
    groups[0].name = "Red Rock";
    groups[0].joins = {7, 8};
    groups[0].rules = {rule("0**0", {2}), rule("0***", {3, 3, 4}), rule("1111*0**", {5}), rule("****", {6})};
    groups[1].name = "Pipe";
    groups[1].openEdge = true;
    groups[1].rules = {rule("*1*0", {10}), rule("****", {11})};
    const std::string text = writeTileInfo(info, groups);
    CHECK(text.find("[group Red Rock]\njoins=7 8\n0**0=2\n0***=3 3 4\n1111*0**=5\n****=6\n") != std::string::npos);
    CHECK(text.find("[group Pipe]\nedge=open\n") != std::string::npos);
    std::vector<TileInfo> infoBack(20);
    std::vector<TileGroup> back;
    CHECK(!parseTileInfo(text, infoBack, &back));
    CHECK(infoBack == info && back == groups);
    // A reader that passes groups over reads the tiles alike.
    std::vector<TileInfo> alone(20);
    CHECK(!parseTileInfo(text, alone));
    CHECK(alone == info);

    // The engine's own tiles, their settings and groups, write and read back the same.
    std::vector<TileInfo> builtin(builtinTiles().info.size());
    std::vector<TileGroup> builtinGroups;
    CHECK(!parseTileInfo(writeTileInfo(builtinTiles().info, builtinTiles().groups), builtin, &builtinGroups));
    CHECK(builtin == builtinTiles().info && builtinGroups == builtinTiles().groups);
    CHECK(builtinGroups.size() >= 7);

    // A file from before groups is read as it was: its tiles, and no groups.
    std::vector<TileGroup> none = groups;
    std::vector<TileInfo> old(6);
    CHECK(!parseTileInfo("[tiles]\n1=solid\n3=top\n", old, &none));
    CHECK(old[1].solid == side::kAll && old[3].solid == side::kTop && none.empty());

    // Tiles past the picture's end are left out of a group, and a rule left with none is dropped.
    std::vector<TileInfo> small(8);
    std::vector<TileGroup> smallGroups;
    CHECK(!parseTileInfo(text, small, &smallGroups));
    CHECK(smallGroups.size() == 2 && smallGroups[0].joins == std::vector<uint16_t>{7});
    CHECK(smallGroups[0].rules.size() == 4 && smallGroups[0].rules[3].tiles == std::vector<uint16_t>{6});
    CHECK(smallGroups[1].rules.empty());

    // A bad line refuses the whole file, its tiles' settings too: nothing is changed.
    for (const char *bad :
         {"[tiles]\n1=top\n[group A]\n0*=2\n", "[tiles]\n1=top\n[group A]\n****=0\n",
          "[tiles]\n1=top\n[group A]\n****=x\n", "[tiles]\n1=top\n[group A]\nedge=sometimes\n",
          "[tiles]\n1=top\n[group A]\ncolour=red\n", "[tiles]\n1=top\n[group A]\n[group A]\n",
          "[tiles]\n1=top\n[group ]\n", "[tiles]\n1=top\n[group This Name Is Far Too Long For Any Group]\n"}) {
        std::vector<TileInfo> kept = info;
        std::vector<TileGroup> keptGroups = groups;
        CHECK(parseTileInfo(bad, kept, &keptGroups));
        CHECK(kept == info && keptGroups == groups);
    }
}

void testRules() {
    // Every one of the 16 ways the sides can be: the grass's top, its ends, and dirt below.
    const TileGroup grass = builtinGroup("Grass");
    for (int sides = 0; sides < 16; ++sides) {
        const bool up = sides & neighbour::kUp;
        const bool right = sides & neighbour::kRight;
        const bool left = sides & neighbour::kLeft;
        const uint16_t got = grass.pick(uint8_t(sides), 3, 4);
        if (up)
            CHECK(got == tile::kDirt || got == tile::kDirtStones);
        else if (!left && !right)
            CHECK(got == tile::kGrassBoth);
        else if (!left)
            CHECK(got == tile::kGrassLeft);
        else if (!right)
            CHECK(got == tile::kGrassRight);
        else
            CHECK(got == tile::kGrass);
        // The corners change nothing in a group whose rules are of the sides alone.
        CHECK(grass.pick(uint8_t(sides | 0xF0), 3, 4) == got);
    }
    // Among a rule's tiles, the place picks, the same each time: dirt with stones in one place of five.
    int stones = 0;
    for (int x = 0; x < 100; ++x) {
        const uint16_t t = grass.pick(neighbour::kUp, x, 7);
        CHECK(t == (placeHash(x, 7, 1) % 5 == 0 ? tile::kDirtStones : tile::kDirt));
        stones += t == tile::kDirtStones ? 1 : 0;
    }
    CHECK(stones > 5 && stones < 40);
    // A rule of corners: an inside corner where the side's the group's but the corner isn't.
    TileGroup g;
    g.name = "Corners";
    g.rules = {rule("1*1***0*", {9}), rule("****", {8})};
    CHECK(g.pick(neighbour::kUp | neighbour::kDown, 0, 0) == 9);
    CHECK(g.pick(neighbour::kUp | neighbour::kDown | neighbour::kDownLeft, 0, 0) == 8);
    CHECK(g.pick(neighbour::kUp, 0, 0) == 8);
    // No rule for it: none.
    g.rules = {rule("1***", {9})};
    CHECK(g.pick(0, 0, 0) == 0);

    // Neighbours: the group's pieces and the tiles it joins; past the level's edge, the group's, or open.
    Level level = emptyLevel(4, 3);
    level.setTile(kFrontPlane, 1, 1, tile::kGrass);
    level.setTile(kFrontPlane, 2, 1, tile::kStone);
    level.setTile(kFrontPlane, 1, 0, tile::kBush);
    CHECK(groupNeighbours(level, kFrontPlane, grass, 1, 1) == neighbour::kRight);
    CHECK(groupNeighbours(level, kFrontPlane, grass, 0, 1) ==
          (neighbour::kRight | neighbour::kLeft | neighbour::kUpLeft | neighbour::kDownLeft));
    TileGroup open = grass;
    open.openEdge = true;
    CHECK(groupNeighbours(level, kFrontPlane, open, 0, 1) == neighbour::kRight);
    CHECK(groupOf(builtinTiles().groups, tile::kGrassLeft) == &builtinGroup("Grass"));
    CHECK(groupOf(builtinTiles().groups, tile::kStone) == nullptr);
    CHECK(groupTile(grass) == tile::kGrassBoth);
}

void testLikeTheSample() {
    // A block painted with the grass group is as the sample's builder makes its ground: grass on top, its ends
    // turned down, dirt with stones below.
    const TileGroup grass = builtinGroup("Grass");
    const Level level = emptyLevel(30, 20);
    std::vector<PlacedTile> block;
    for (int y = 8; y <= 12; ++y)
        for (int x = 5; x <= 14; ++x)
            block.push_back({x, y, groupTile(grass)});
    Level painted = level;
    for (const PlacedTile &t : autotile(level, kFrontPlane, builtinTiles().groups, &grass, block))
        painted.setTile(kFrontPlane, t.x, t.y, t.tile);
    for (int y = 8; y <= 12; ++y)
        for (int x = 5; x <= 14; ++x) {
            const uint16_t want = y > 8     ? placeHash(x, y, 1) % 5 == 0 ? tile::kDirtStones : tile::kDirt
                                  : x == 5  ? tile::kGrassLeft
                                  : x == 14 ? tile::kGrassRight
                                            : tile::kGrass;
            CHECK(painted.tile(kFrontPlane, x, y) == want);
        }
    CHECK(painted.tile(kFrontPlane, 4, 8) == 0 && painted.tile(kFrontPlane, 15, 12) == 0);

    // And every tile of the sample's levels that's a group's piece is what its group picks for it there, but grass
    // under a pole's base, which the builder takes as covered.
    int checked = 0;
    for (const char *name : {"Grass", "Cave Floor", "Base Floor", "Moon", "Pole", "Lava", "Water"}) {
        const TileGroup group = builtinGroup(name);
        for (const auto &[file, l] : sampleLevels())
            for (int y = 0; y < l.height; ++y)
                for (int x = 0; x < l.width; ++x) {
                    const uint16_t t = l.tile(kFrontPlane, x, y);
                    if (!group.isPiece(t))
                        continue;
                    ++checked;
                    const std::vector<PlacedTile> changed =
                        autotile(l, kFrontPlane, builtinTiles().groups, &group, {{x, y, t}});
                    const bool same = std::none_of(changed.begin(), changed.end(),
                                                   [&](const PlacedTile &c) { return c.x == x && c.y == y; });
                    CHECK(same || l.tile(kFrontPlane, x, y - 1) == tile::kPoleBase);
                }
    }
    CHECK(checked > 500);
}

void testEditorBrush(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(ed.newLevel("groups.lvl", LevelKind::kLevel));
    CHECK(ed.step()); // the panel drawn, to be clicked
    const int grass = 0;
    CHECK(ed.tiles().groups[size_t(grass)].name == "Grass");
    // The palette's Group Brush row goes through the groups, then back to tiles.
    e.sys.click(kGroupBrushX, kGroupBrushY);
    CHECK(ed.step());
    CHECK(ed.brushGroup() == 0);
    e.sys.click(kGroupBrushX, kGroupBrushY, MouseButton::kRight);
    CHECK(ed.step());
    CHECK(ed.brushGroup() == -1);
    e.sys.key('a');
    CHECK(ed.step());
    CHECK(ed.brushGroup() == grass);

    // Drawn a tile at a time, each is picked with those beside it: a row of grass, its ends turned down.
    const auto [bx, by] = tileAt(ed, 100, 180);
    const auto screenOf = [&](int tx, int ty) {
        return std::pair((tx * kTileSize - ed.viewAt().first) * 2 + 16,
                         20 + (ty * kTileSize - ed.viewAt().second) * 2 + 16);
    };
    ed.paint(bx, by);
    CHECK(ed.level().tile(kFrontPlane, bx, by) == tile::kGrassBoth);
    ed.paint(bx + 1, by);
    CHECK(ed.level().tile(kFrontPlane, bx, by) == tile::kGrassLeft);
    CHECK(ed.level().tile(kFrontPlane, bx + 1, by) == tile::kGrassRight);
    ed.paint(bx + 1, by + 1);
    const uint16_t below = ed.level().tile(kFrontPlane, bx + 1, by + 1);
    CHECK(below == tile::kDirt || below == tile::kDirtStones);
    // Erasing, with the right button, picks those around it again.
    const auto [ex, ey] = screenOf(bx + 1, by);
    e.sys.click(ex, ey, MouseButton::kRight);
    CHECK(ed.step());
    CHECK(ed.level().tile(kFrontPlane, bx + 1, by) == 0);
    CHECK(ed.level().tile(kFrontPlane, bx, by) == tile::kGrassBoth);
    CHECK(ed.level().tile(kFrontPlane, bx + 1, by + 1) == tile::kGrassBoth);

    // A drag of the mouse is one step to undo, however many tiles it picked.
    const Level before = ed.level();
    CHECK(ed.step());
    const size_t was = ed.history().undoSteps();
    const auto [left, row] = tileAt(ed, 40, 100);
    const auto [right, sameRow] = tileAt(ed, 200, 100);
    CHECK(row == sameRow && right - left == 5);
    e.sys.drag(40, 100, 200, 100);
    CHECK(ed.step());
    CHECK(ed.history().undoSteps() == was + 1);
    CHECK(ed.level().tile(kFrontPlane, left, row) == tile::kGrassLeft);
    CHECK(ed.level().tile(kFrontPlane, left + 2, row) == tile::kGrass);
    CHECK(ed.level().tile(kFrontPlane, right, row) == tile::kGrassRight);
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.level().planes == before.planes);

    // Box and Fill put the group down whole.
    ed.rectangle(10, 2, 13, 4);
    CHECK(ed.level().tile(kFrontPlane, 10, 2) == tile::kGrassLeft);
    CHECK(ed.level().tile(kFrontPlane, 12, 2) == tile::kGrass);
    CHECK(ed.level().tile(kFrontPlane, 13, 2) == tile::kGrassRight);
    ed.rectangle(10, 2, 13, 2, true);
    CHECK(ed.level().tile(kFrontPlane, 10, 3) == tile::kGrassLeft &&
          ed.level().tile(kFrontPlane, 11, 3) == tile::kGrass);
    ed.setBrushGroup(4); // the pole's
    CHECK(ed.tiles().groups[4].name == "Pole");
    ed.rectangle(20, 1, 20, 4);
    CHECK(ed.level().tile(kFrontPlane, 20, 1) == tile::kPoleTop && ed.level().tile(kFrontPlane, 20, 2) == tile::kPole);
    CHECK(ed.level().tile(kFrontPlane, 20, 4) == tile::kPoleBase);
    ed.setBrushGroup(5); // lava, into the empty space around (25, 1), a box of walls round it first
    CHECK(ed.tiles().groups[5].name == "Lava");
    ed.setBrush(tile::kStone);
    ed.rectangle(24, 0, 28, 3);
    ed.rectangle(25, 1, 27, 2, true);
    ed.setBrushGroup(5);
    ed.fill(25, 1);
    CHECK(ed.level().tile(kFrontPlane, 26, 1) == tile::kLava && ed.level().tile(kFrontPlane, 26, 2) == tile::kLavaDeep);
    CHECK(ed.level().tile(kFrontPlane, 24, 1) == tile::kStone);
    // The tile brush again puts down just its tile, nothing picked around it.
    ed.setBrush(tile::kLava);
    ed.paint(26, 2);
    CHECK(ed.level().tile(kFrontPlane, 26, 2) == tile::kLava && ed.level().tile(kFrontPlane, 26, 1) == tile::kLava);
    CHECK(ed.brushGroup() == -1);
}

void testEditorGroups(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const size_t builtin = ed.tiles().groups.size();
    CHECK(ed.step());
    // Made in the Groups panel: its name typed.
    e.sys.click(kGroupsButtonX, kGroupsButtonY);
    CHECK(ed.step());
    ed.setBrush(tile::kBrick);
    e.sys.click(480, 54); // New
    CHECK(ed.step());
    CHECK(ed.typing());
    e.sys.type("Bricks");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.tiles().groups.size() == builtin + 1);
    const int made = int(builtin);
    CHECK(ed.tiles().groups[size_t(made)].name == "Bricks");
    CHECK(ed.brushGroup() == made);
    CHECK(ed.dirty(Part::kTiles));
    CHECK(ed.addGroup("Bricks") == -1);
    CHECK(ed.addGroup("") == -1 && ed.addGroup("A [bad] name") == -1);
    // Its rules: a top where none of it is above, the rest inside.
    TileGroup g = ed.tiles().groups[size_t(made)];
    g.rules = {rule("0***", {tile::kBrick}), rule("****", {tile::kWallBrick})};
    g.joins = {tile::kStone};
    CHECK(ed.setGroup(made, g));
    CHECK(ed.newLevel("bricks.lvl", LevelKind::kLevel));
    ed.setBrushGroup(made);
    ed.rectangle(2, 2, 3, 4);
    CHECK(ed.level().tile(kFrontPlane, 2, 2) == tile::kBrick && ed.level().tile(kFrontPlane, 2, 3) == tile::kWallBrick);
    // Renamed onto another's name, it's refused.
    g.name = "Grass";
    CHECK(!ed.setGroup(made, g));
    // Saved in tiles.ini, with the engine's tiles copied in, and read back by an editor opened afresh.
    CHECK(ed.save());
    CHECK(!ed.dirty());
    std::string text;
    CHECK(readText(e.target.path / "tiles.ini", text));
    CHECK(text.find("[group Bricks]\njoins=6\n0***=7\n****=34\n") != std::string::npos);
    CHECK(text.find("[group Grass]") != std::string::npos);
    Editing afresh(tmp, true);
    CHECK(afresh.ed().tiles().groups == ed.tiles().groups);
    CHECK(afresh.ed().art().ownTiles());
    // Undo takes a group's change back as a change to the tiles' settings.
    g = ed.tiles().groups[size_t(made)];
    g.openEdge = true;
    CHECK(ed.setGroup(made, g));
    CHECK(ed.step());
    CHECK(ed.dirty(Part::kTiles));
    ed.undo();
    CHECK(!ed.tiles().groups[size_t(made)].openEdge);
    CHECK(!ed.dirty(Part::kTiles));
    ed.redo();
    CHECK(ed.tiles().groups[size_t(made)].openEdge);
    // Deleted, its tiles in the level stay; the brush is tiles again.
    ed.setBrushGroup(made);
    ed.deleteGroup(made);
    CHECK(ed.tiles().groups.size() == builtin && ed.brushGroup() == -1);
    CHECK(ed.level().tile(kFrontPlane, 2, 2) == tile::kBrick);
    ed.undo();
    CHECK(ed.tiles().groups.size() == builtin + 1);
    // The brush is the group it was across an undo or a redo that moves the groups, and none once it's gone.
    ed.setBrushGroup(made);
    ed.deleteGroup(0);
    CHECK(ed.brushGroup() == made - 1);
    ed.undo();
    CHECK(ed.brushGroup() == made && ed.tiles().groups[size_t(made)].name == "Bricks");
    ed.redo();
    CHECK(ed.brushGroup() == made - 1 && ed.tiles().groups[size_t(made - 1)].name == "Bricks");
    ed.undo();
    const int stones = ed.addGroup("Stones");
    ed.setBrushGroup(stones);
    ed.undo();
    CHECK(ed.tiles().groups.size() == builtin + 1 && ed.brushGroup() == -1);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.autotile",
           {
               {"format", [](const std::filesystem::path &) { testFormat(); }},
               {"rules", [](const std::filesystem::path &) { testRules(); }},
               {"like the sample", [](const std::filesystem::path &) { testLikeTheSample(); }},
               {"editor brush", [](const std::filesystem::path &tmp) { testEditorBrush(tmp); }},
               {"editor groups", [](const std::filesystem::path &tmp) { testEditorGroups(tmp); }},
           });
