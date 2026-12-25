// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Changing a level in the editor, apart from its screen (editor/level_edit.h),
// and what the editor finds wrong with one (game/check.h).

#include "engines/tilepuzzle/editor/level_edit.h"
#include "engines/tilepuzzle/editor/pieces.h"
#include "engines/tilepuzzle/game/check.h"
#include "tests/engines/tilepuzzle/pictures.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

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
    const Level clip = edit.copy({3, 2}, {1, 1}).value();
    CHECK(clip.width() == 3 && clip.height() == 2);
    LevelEdit other(Level(10, 10));
    other.paste(4, 4, clip);
    CHECK(other.level().thing(4, 4).kind == ThingKind::kPlayer && other.level().ground(4, 5) == Ground::kWater);
    CHECK(other.level().thing(5, 4) == defaultThing(ThingKind::kSpider));
    other.paste(8, 8, clip); // half of it outside
    CHECK(other.level().count(ThingKind::kPlayer) == 1 && other.level().thing(8, 8).kind == ThingKind::kPlayer);
    CHECK(!edit.copy({-3, -3}, {-1, -1}));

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
    const Level clip = edit.copy({2, 2}, {4, 2}).value();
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

// Every tile and creature there is, so that none is forgotten when a piece is turned.
Level everything() {
    Level piece(7, 9);
    for (int i = 0; i < 7 * 9; ++i) {
        piece.setGround(i % 7, i / 7, Ground(i % int(Ground::kCount)), i % kLinkColors);
        Thing thing = defaultThing(ThingKind(i % int(ThingKind::kCount)));
        for (int turns = i % 4; turns > 0; --turns)
            thing = turnedThing(thing);
        thing.linkColor = uint8_t(i % kLinkColors);
        piece.setThing(i % 7, i / 7, thing);
        piece.setMessage(i % 7, i / 7, "Sign " + std::to_string(i));
    }
    return piece;
}

void testArranging() {
    Level piece(3, 2);
    piece.setGround(0, 0, Ground::kRollerUp);
    piece.setGround(1, 0, Ground::kOneWayRight);
    piece.setGround(2, 0, Ground::kGateShut, 4);
    piece.setGround(0, 1, Ground::kSign);
    piece.setMessage(0, 1, "Hello");
    piece.setGround(1, 1, Ground::kFloor);
    piece.setThing(1, 1, {ThingKind::kSpider, Direction::kLeft});
    piece.setThing(2, 1, {ThingKind::kSnake, Direction::kRight});

    Placing placing;
    placing.turn();
    const Level turned = arranged(piece, placing);
    CHECK(turned.width() == 2 && turned.height() == 3);
    CHECK(turned.ground(1, 0) == Ground::kRollerRight && turned.ground(1, 1) == Ground::kOneWayDown);
    CHECK(turned.ground(1, 2) == Ground::kGateShut && turned.linkColor(1, 2) == 4);
    CHECK(turned.message(0, 0) == "Hello" && turned.thing(0, 1) == Thing({ThingKind::kSpider, Direction::kUp}));
    CHECK(turned.thing(0, 2) == Thing({ThingKind::kSnake, Direction::kRight}));

    placing = {};
    placing.mirror();
    const Level mirrored = arranged(piece, placing);
    CHECK(mirrored.ground(2, 0) == Ground::kRollerUp && mirrored.ground(1, 0) == Ground::kOneWayLeft);
    CHECK(mirrored.thing(1, 1) == Thing({ThingKind::kScorpion, Direction::kRight}));
    CHECK(mirrored.thing(0, 1) == Thing({ThingKind::kSnake, Direction::kLeft}) && mirrored.message(2, 1) == "Hello");

    // However it's put, going the rest of the way round brings it back, and mirroring is as it's seen.
    const Level all = everything();
    for (int quarters = 0; quarters < 4; ++quarters) {
        Placing there;
        Placing back;
        there.quarters = quarters;
        back.quarters = (4 - quarters) & 3;
        if (quarters % 2 == 0)
            CHECK(arranged(arranged(all, there), back) == all);
        const Level seen = arranged(all, there);
        there.mirror();
        const Level flipped = arranged(all, there);
        for (int y = 0; y < seen.height(); ++y)
            for (int x = 0; x < seen.width(); ++x)
                CHECK(flipped.message(seen.width() - 1 - x, y) == seen.message(x, y));
        there.mirror();
        CHECK(arranged(all, there) == seen);
    }

    placing = {};
    placing.colorsOn = 3;
    const Level recolored = arranged(piece, placing);
    CHECK(firstLinkColor(piece) == 4 && firstLinkColor(recolored) == 1 && recolored.linkColor(2, 0) == 1);
    CHECK(firstLinkColor(Level(2, 2)) == -1);
}

void testKeeping(const std::filesystem::path &folder) {
    std::filesystem::create_directories(folder);
    CHECK(pieceNames(folder).empty());
    const Level all = everything();
    CHECK(!savePiece(folder, "All of it", all));
    Level one(1, 1);
    one.setGround(0, 0, Ground::kWater);
    const std::string night = "\xd0\x9d\xd0\xbe\xd1\x87\xd1\x8c"; // in Cyrillic
    CHECK(!savePiece(folder, night, one));
    CHECK(pieceNames(folder) == std::vector<std::string>({"All of it", night}));
    CHECK(hasPiece(folder, "all OF it") && !hasPiece(folder, "All"));
    Level read;
    CHECK(!loadPiece(folder, "All of it", read) && read == all);
    CHECK(!loadPiece(folder, night, read) && read.width() == 1 && read.ground(0, 0) == Ground::kWater);
    CHECK(!deletePiece(folder, night) && pieceNames(folder).size() == 1);

    for (const char *bad : {"", "a/b", "..", "..\\x", ".x", " x", "x ", "a:b", "what?"})
        CHECK(!pieceNameProblem(bad).empty());
    CHECK(pieceNameProblem("Two gates, 3 x 4 (hard)").empty() && !pieceNameProblem(std::string(200, 'x')).empty());

    // A file that isn't one, and one with what only a level has.
    const std::string good = writePiece(one);
    CHECK(!parsePiece(good, read) && parsePiece(writeLevel(Level()), read) && parseLevel(good, read));
    CHECK(parsePiece(good + "title: No\n", read) && parsePiece(good + "solution: R5\n", read));
    CHECK(parsePiece("tilepuzzle piece 1\nsize: 0 1\n", read) && parsePiece("tilepuzzle piece 1\n", read));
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
                                            {"arranging", [](const auto &) { testArranging(); }},
                                            {"keeping", [](const auto &tmp) { testKeeping(tmp / "pieces"); }},
                                            {"checks", [](const auto &) { testChecks(); }},
                                        });
