// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Changing a level in the editor, apart from its screen (editor/level_edit.h),
// and what the editor finds wrong with one (game/check.h).

#include "engines/tilepuzzle/editor/level_edit.h"
#include "engines/tilepuzzle/game/check.h"
#include "tests/engines/tilepuzzle/pictures.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::tilepuzzle;
using test::levelOf;

namespace {

const Brush kWall{false, Ground::kWall, {}};
const Brush kWater{false, Ground::kWater, {}};
const Brush kGem{true, {}, {ThingKind::kGem, Direction::kNone}};
const Brush kPlayer{true, {}, {ThingKind::kPlayer, Direction::kNone}};

int countGround(const Level &level, Ground ground) {
    int n = 0;
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x)
            n += level.ground(x, y) == ground ? 1 : 0;
    return n;
}

void testPainting() {
    LevelEdit edit(Level(10, 8));
    edit.paint(2, 2, kGem);
    edit.paint(2, 2, kWall);
    CHECK(edit.level().thing(2, 2).kind == ThingKind::kNone);
    edit.paint(2, 2, kGem);
    CHECK(edit.level().ground(2, 2) == Ground::kFloor);
    edit.paint(3, 3, kPlayer);
    edit.paint(4, 4, kPlayer);
    CHECK(edit.level().count(ThingKind::kPlayer) == 1 && edit.level().thing(4, 4).kind == ThingKind::kPlayer);
    edit.paint(-1, 4, kWall);
    edit.paint(4, 8, kWall);

    edit.paint(5, 5, {true, {}, defaultThing(ThingKind::kSpider)});
    edit.turn(5, 5);
    CHECK(edit.level().thing(5, 5).facing == Direction::kDown);
    edit.paint(5, 5, {true, {}, defaultThing(ThingKind::kSnake)});
    edit.turn(5, 5);
    CHECK(edit.level().thing(5, 5).facing == Direction::kLeft);
}

void testShapes() {
    LevelEdit edit(Level(12, 12));
    edit.line({1, 1}, {10, 4}, kWater);
    CHECK(countGround(edit.level(), Ground::kWater) == 10);
    CHECK(edit.level().ground(1, 1) == Ground::kWater && edit.level().ground(10, 4) == Ground::kWater);
    edit = LevelEdit(Level(12, 12));
    edit.rectangle({6, 7}, {3, 2}, kWater);
    CHECK(countGround(edit.level(), Ground::kWater) == 4 * 6);
    edit = LevelEdit(Level(12, 12));
    edit.outline({3, 2}, {6, 7}, kWater);
    CHECK(countGround(edit.level(), Ground::kWater) == 4 * 6 - 2 * 4);
    // A shape dragged out past the level's edge.
    edit.rectangle({-5, -5}, {40, 40}, kWater);
    CHECK(countGround(edit.level(), Ground::kWater) == 144);
}

void testFill() {
    LevelEdit edit(levelOf({"######", "#.#..#", "#.#..#", "######"}));
    edit.fill(4, 1, kWater);
    CHECK(countGround(edit.level(), Ground::kWater) == 4);
    edit.fill(4, 1, kWater);
    CHECK(countGround(edit.level(), Ground::kWater) == 4);
    edit.fill(1, 1, kGem);
    CHECK(edit.level().count(ThingKind::kGem) == 2);
    edit.fill(9, 9, kWater);
}

void testUndo() {
    LevelEdit edit(Level(8, 8));
    CHECK(!edit.undo() && !edit.redo());
    const Level first = edit.level();
    edit.begin();
    edit.commit();
    CHECK(!edit.undo()); // nothing changed, so there's nothing to take back
    edit.begin();
    edit.rectangle({2, 2}, {5, 5}, kWater);
    edit.restart();
    edit.rectangle({2, 2}, {3, 3}, kWater);
    edit.commit();
    CHECK(countGround(edit.level(), Ground::kWater) == 4);
    const Level second = edit.level();
    edit.begin();
    edit.resize(20, 5);
    edit.commit();
    CHECK(edit.level().width() == 20 && edit.level().height() == 5);
    CHECK(edit.undo() && edit.level() == second);
    CHECK(edit.undo() && edit.level() == first);
    CHECK(edit.redo() && edit.level() == second);
    // A new change ends what could be made again.
    edit.begin();
    edit.paint(6, 6, kWater);
    edit.commit();
    CHECK(!edit.redo());
    edit.setSolution("R10");
    CHECK(edit.undo() && edit.level().solution == "R10");
}

void testResize() {
    const Level level = levelOf({"#%!#", "#@*#", "&~.#", "####"});
    LevelEdit edit(level);
    edit.resize(4, 4);
    CHECK(edit.level() == level);
    // The walls around it move with the edges, and new cells are floor.
    edit.resize(6, 5);
    CHECK(edit.level() == levelOf({"#%!###", "#@*..#", "&~...#", "#....#", "######"}));
    edit.resize(4, 4);
    CHECK(edit.level() == level);
    edit.resize(3, 3);
    CHECK(edit.level() == levelOf({"#%#", "#@#", "###"}));
    // Without a whole wall at the edge, there's none to keep.
    LevelEdit open(levelOf({"###.", "#@..", "###."}));
    open.resize(5, 3);
    CHECK(open.level() == levelOf({"###..", "#@...", "###.."}));
    open.resize(1, 500);
    CHECK(open.level().width() == kMinLevelSize && open.level().height() == kMaxLevelSize);
}

void testCopyAndShift() {
    const Level level = levelOf({"#####", "#@S*#", "#~..#", "#####"});
    LevelEdit edit(level);
    const Clip clip = edit.copy({3, 2}, {1, 1});
    CHECK(clip.width == 3 && clip.height == 2);
    LevelEdit other(Level(10, 10));
    other.paste(4, 4, clip);
    CHECK(other.level().thing(4, 4).kind == ThingKind::kPlayer && other.level().ground(4, 5) == Ground::kWater);
    CHECK(other.level().thing(5, 4) == defaultThing(ThingKind::kSpider));
    other.paste(8, 8, clip); // half of it outside
    CHECK(other.level().count(ThingKind::kPlayer) == 1 && other.level().thing(8, 8).kind == ThingKind::kPlayer);
    CHECK(edit.copy({-3, -3}, {-1, -1}).width == 0);

    edit.shift(Direction::kRight);
    CHECK(edit.level().thing(2, 1).kind == ThingKind::kPlayer);
    for (int i = 0; i < 4; ++i)
        edit.shift(Direction::kRight);
    CHECK(edit.level() == level);
}

// What a cell has besides its ground goes with it.
void testLinksAndSigns() {
    LevelEdit edit(Level(8, 6));
    edit.paint(2, 2, {false, Ground::kGateShut, {}, 4});
    edit.paint(3, 2, {false, Ground::kGateShut, {}, 1});
    edit.paint(4, 2, {false, Ground::kSign, {}});
    edit.setMessage(4, 2, "This way");
    edit.setMessage(-1, 2, "Nowhere");
    edit.paint(4, 2, {false, Ground::kSign, {}});
    CHECK(edit.level().message(4, 2) == "This way");
    const auto there = [](const Level &level, int x, int y) {
        return level.linkColor(x, y) == 4 && level.linkColor(x + 1, y) == 1 && level.message(x + 2, y) == "This way";
    };
    CHECK(there(edit.level(), 2, 2));
    const Clip clip = edit.copy({2, 2}, {4, 2});
    edit.paste(1, 4, clip);
    CHECK(there(edit.level(), 1, 4) && there(edit.level(), 2, 2));
    edit.shift(Direction::kUp);
    CHECK(there(edit.level(), 1, 3) && there(edit.level(), 2, 1));
    edit.resize(20, 20);
    CHECK(there(edit.level(), 1, 3) && there(edit.level(), 2, 1));
    // Filling stops where the colour changes.
    edit.fill(2, 1, {false, Ground::kGateOpen, {}, 0});
    CHECK(edit.level().ground(2, 1) == Ground::kGateOpen && edit.level().ground(3, 1) == Ground::kGateShut);
}

bool finds(const Level &level, const std::string &text, bool fatal) {
    const std::vector<Problem> problems = checkLevel(level);
    return std::any_of(problems.begin(), problems.end(),
                       [&](const Problem &p) { return p.fatal == fatal && p.text.find(text) != std::string::npos; });
}

void testChecks() {
    CHECK(checkLevel(levelOf({"#####", "#@*X#", "#####"})).empty());
    CHECK(finds(levelOf({"#####", "#.*X#", "#####"}), "no player", true));
    CHECK(finds(levelOf({"#####", "#@@X#", "#####"}), "more than one player", true));
    CHECK(finds(levelOf({"#####", "#@*.#", "#####"}), "no exit", true));
    CHECK(finds(levelOf({"#####", "#@#X#", "#####"}), "exit is walled off", true));
    CHECK(finds(levelOf({"#######", "#@X#*.#", "#######"}), "needs 1 gems", true));
    Level some = levelOf({"#######", "#@X#*.#", "#######"});
    some.gemsNeeded = 0;
    CHECK(finds(some, "Some gems are walled off", false));
    CHECK(finds(levelOf({"#####", "#@rX#", "#####"}), "Red Door: there's no key", false));
    CHECK(finds(levelOf({"#####", "#@BX#", "#####"}), "Blue Key: there's no door", false));
    CHECK(finds(levelOf({"#####", "#@|X#", "#####"}), "Red gate: no switch or plate", false));
    CHECK(finds(levelOf({"#####", "#@sX#", "#####"}), "Red switch or plate: it works nothing", false));
    Level colors = levelOf({"######", "#@s|X#", "######"});
    CHECK(checkLevel(colors).empty());
    colors.setGround(3, 1, Ground::kGateShut, 1);
    CHECK(finds(colors, "Blue gate", false) && finds(colors, "Red switch", false));
    // What's behind a teleporter, a one-way door or a cracked wall is in reach only the right way.
    CHECK(checkLevel(levelOf({"#######", "#@t#tX#", "#######"})).empty());
    CHECK(checkLevel(levelOf({"######", "#@).X#", "######"})).empty());
    CHECK(finds(levelOf({"######", "#@(.X#", "######"}), "walled off", true));
    CHECK(checkLevel(levelOf({"#######", "#.@K+X#", "#######"})).empty());
    CHECK(finds(levelOf({"#####", "#@+X#", "#####"}), "walled off", true));
    CHECK(finds(levelOf({"#####", "#@+X#", "#####"}), "no powder keg", false));
    CHECK(finds(levelOf({"#####", "#@tX#", "#####"}), "Red teleporter", false));
    CHECK(finds(levelOf({"#####", "#@XM#", "#####"}), "Red golem: no switch", false));
    CHECK(finds(levelOf({"#####", "#@Xw#", "#####"}), "Red burrow: no switch", false));
    CHECK(checkLevel(levelOf({"#####", "#@Xm#", "#####"})).empty());
    CHECK(checkLevel(levelOf({"######", "#@XsM#", "######"})).empty());
    CHECK(finds(levelOf({"######", "#@mX##", "######"}), "walled off", true));
    Level sign = levelOf({"#####", "#@?X#", "#####"});
    CHECK(finds(sign, "no hint", false));
    sign.setMessage(2, 1, "Go on");
    CHECK(checkLevel(sign).empty());
    Level buried = levelOf({"#####", "#@.X#", "#####"});
    buried.setThing(0, 0, defaultThing(ThingKind::kGem));
    buried.gemsNeeded = 0;
    CHECK(finds(buried, "inside a wall", false));
    // Each says where.
    const auto cells = [](const Level &level) { return checkLevel(level).front().cells; };
    CHECK(cells(levelOf({"######", "#@|/X#", "######"})) == std::vector<Cell>({{2, 1}, {3, 1}}));
    CHECK(cells(levelOf({"#######", "#@X#*.#", "#######"})) == std::vector<Cell>({{4, 1}}));
    CHECK(cells(levelOf({"#####", "#@#X#", "#####"})) == std::vector<Cell>({{3, 1}}));
    CHECK(cells(levelOf({"#####", "#@*.#", "#####"})).empty());
    // The fatal ones come first.
    CHECK(checkLevel(levelOf({"#####", "#@r.#", "#####"})).front().fatal);
}

} // namespace

static const reluva::test::Suite kSuite("tilepuzzle.unit.editing",
                                        {
                                            {"painting", [](const auto &) { testPainting(); }},
                                            {"shapes", [](const auto &) { testShapes(); }},
                                            {"fill", [](const auto &) { testFill(); }},
                                            {"undo", [](const auto &) { testUndo(); }},
                                            {"resize", [](const auto &) { testResize(); }},
                                            {"copy and shift", [](const auto &) { testCopyAndShift(); }},
                                            {"links and signs", [](const auto &) { testLinksAndSigns(); }},
                                            {"checks", [](const auto &) { testChecks(); }},
                                        });
