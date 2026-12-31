// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the editor's Open panel renaming, duplicating
// and deleting a game's levels, and an object's name changed, with what
// names them following (docs/engines/platformer/systems/editor.md).

#include "common/stream.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/editor/level_files.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"

#include "tests/engines/platformer/unit/editing.h"
#include "tests/support/test.h"

#include <set>

using namespace reluva;
using namespace reluva::platformer;
using namespace reluva::platformer::editing;

namespace {

constexpr int kOpenButtonX = 477;
constexpr int kToolbarY = 10;
constexpr int kPanelRowX = 520;
constexpr int kRenameX = 470;
constexpr int kDuplicateX = 540;
constexpr int kDeleteX = 600;

// Every name of a level file in the game, as Editor::levelReferences finds them, the levels read from their files.
size_t namesOf(const Editor &ed, const std::string &file) {
    return ed.levelReferences(file).size();
}

Level readLevel(const std::filesystem::path &game, const std::string &file) {
    Level level;
    CHECK(!loadLevel(game / kLevelsFolder / file, level));
    return level;
}

// The sample game, the editor in its world map.
struct Sample : Editing {
    explicit Sample(const std::filesystem::path &tmp) : Editing(tmp, writeSample(tmp)) {}
    static bool writeSample(const std::filesystem::path &tmp) {
        CHECK(!writeNewGame(tmp / "game", "Renamed", false));
        return true;
    }
};

// The names in a level, a game.ini and a saved game, each changed alone: Also Needs keeping its commas and spaces,
// a goal item its tile, a name in another case found as the game finds it.
void testRenameNames(const std::filesystem::path &) {
    Level level;
    level.create(4, 4);
    level.next = "Meadow.LVL";
    level.objects.push_back({"entrance", 0, 0, 1, 1, {{"level", "meadow.lvl"}}});
    level.objects.push_back({"gate", 1, 0, 1, 1, {{"level", "caves.lvl"}, {"needs", "caves.lvl, meadow.lvl secret"}}});
    level.objects.push_back({"exit", 2, 0, 1, 2, {{"to", "meadow.lvl"}, {"mark", "meadow.lvl"}}});
    level.objects.push_back({"sign", 3, 0, 1, 1, {{"text", "meadow.lvl"}}});
    level.objects.push_back({"wanderer", 0, 1, 1, 1, {{"level", "meadow.lvl"}}});
    level.objects.push_back({"blocker", 1, 1, 1, 1, {{"needs", "caves.lvl meadow.lvl"}}});
    CHECK(levelNamesIn(level, "meadow.lvl").size() == 6);
    CHECK(renameLevelIn(level, "meadow.lvl", "fields.lvl") == 6);
    CHECK(level.objects[4].prop("level") == "fields.lvl" && level.objects[5].prop("needs") == "caves.lvl fields.lvl");
    CHECK(level.next == "fields.lvl");
    CHECK(level.objects[0].prop("level") == "fields.lvl");
    CHECK(level.objects[1].prop("level") == "caves.lvl");
    CHECK(level.objects[1].prop("needs") == "caves.lvl, fields.lvl secret");
    CHECK(level.objects[2].prop("to") == "fields.lvl");
    // A mark and a sign's words aren't a level's name.
    CHECK(level.objects[2].prop("mark") == "meadow.lvl" && level.objects[3].prop("text") == "meadow.lvl");
    CHECK(levelNamesIn(level, "meadow.lvl").empty());

    Project project;
    project.start = "meadow.lvl";
    CHECK(renameLevelIn(project, "MEADOW.lvl", "fields.lvl") == 1 && project.start == "fields.lvl");
    CHECK(renameLevelIn(project, "caves.lvl", "x.lvl") == 0);

    Progress p;
    p.map = "world.lvl";
    p.level = "meadow.lvl";
    p.done = {"meadow.lvl", "caves.lvl", "secret"};
    p.taken = {"meadow.lvl#3,4", "caves.lvl#1,1"};
    CHECK(renameLevelIn(p, "meadow.lvl", "fields.lvl") == 3);
    CHECK(p.level == "fields.lvl" && p.map == "world.lvl");
    CHECK((p.done == std::set<std::string>{"fields.lvl", "caves.lvl", "secret"}));
    CHECK((p.taken == std::set<std::string>{"fields.lvl#3,4", "caves.lvl#1,1"}));
}

// Renamed, a level takes every name of it in the game along: the map's entrance and gate, game.ini, a saved game.
void testRename(const std::filesystem::path &tmp) {
    Sample e(tmp);
    Editor &ed = e.ed();
    const std::filesystem::path game = e.target.path;
    CHECK(ed.file() == "world.lvl");
    const size_t before = namesOf(ed, "caves.lvl");
    CHECK(before >= 2); // the map's entrance and gate
    Progress saved;
    saved.map = "world.lvl";
    saved.level = "caves.lvl";
    saved.done = {"meadow.lvl", "caves.lvl"};
    std::filesystem::create_directories(saveFile(e.target.savePath, 2).parent_path());
    CHECK(!writeText(saveFile(e.target.savePath, 2), writeProgress(saved)));

    // Not over a level there already, nor with changes not saved.
    CHECK(!ed.renameLevel("caves.lvl", "meadow"));
    CHECK(ed.status().find("already") != std::string::npos);
    ed.paint(1, 1);
    CHECK(!ed.renameLevel("caves.lvl", "grottoes"));
    ed.undo();
    CHECK(ed.save());

    CHECK(ed.renameLevel("caves.lvl", "grottoes"));
    CHECK(!std::filesystem::exists(game / kLevelsFolder / "caves.lvl"));
    CHECK(readLevel(game, "grottoes.lvl").name == "Crystal Caves");
    CHECK(namesOf(ed, "caves.lvl") == 0);
    CHECK(namesOf(ed, "grottoes.lvl") == before);
    // The open map, read again, names it too, and nothing is left to save or undo.
    CHECK(levelNamesIn(ed.level(), "grottoes.lvl").size() >= 2);
    CHECK(!ed.dirty() && ed.history().undoSteps() == 0);
    std::string text;
    Progress progress;
    CHECK(readText(saveFile(e.target.savePath, 2), text) && !parseProgress(text, progress));
    CHECK(progress.level == "grottoes.lvl" && progress.done.count("grottoes.lvl") && progress.done.count("meadow.lvl"));
    // The game still passes Check.
    CHECK(checkGameFolder(game, ed.project(), ed.tiles().count()).empty());

    // The open one, the first level: game.ini follows it, and the editor is in it under its new name.
    CHECK(ed.renameLevel("world.lvl", "valley"));
    CHECK(ed.file() == "valley.lvl" && ed.project().start == "valley.lvl");
    Project project;
    CHECK(!loadProject(game, project));
    CHECK(project.start == "valley.lvl");
    CHECK(readText(saveFile(e.target.savePath, 2), text) && !parseProgress(text, progress));
    CHECK(progress.map == "valley.lvl");
    CHECK(checkGameFolder(game, ed.project(), ed.tiles().count()).empty());
}

// Duplicated, a level is copied as saved, the editor staying where it was; deleted, it's gone, but not the first.
void testDuplicateAndDelete(const std::filesystem::path &tmp) {
    Sample e(tmp);
    Editor &ed = e.ed();
    const std::filesystem::path game = e.target.path;
    CHECK(ed.duplicateLevel("meadow.lvl", "meadow2"));
    CHECK(ed.file() == "world.lvl");
    std::string a;
    std::string b;
    CHECK(readText(game / kLevelsFolder / "meadow.lvl", a) && readText(game / kLevelsFolder / "meadow2.lvl", b));
    CHECK(a == b);
    CHECK(namesOf(ed, "meadow2.lvl") == 0);
    CHECK(!ed.duplicateLevel("meadow.lvl", "meadow2"));

    // The first level stays; another goes, what named it left for Check.
    CHECK(!ed.deleteLevel("world.lvl"));
    CHECK(std::filesystem::exists(game / kLevelsFolder / "world.lvl"));
    const std::vector<std::string> named = ed.levelReferences("meadow.lvl");
    CHECK(!named.empty() && named.front().find("world.lvl: Level Entrance") == 0);
    CHECK(ed.deleteLevel("meadow.lvl"));
    CHECK(!std::filesystem::exists(game / kLevelsFolder / "meadow.lvl"));
    CHECK(ed.status().find("still name") != std::string::npos);
    const std::vector<Problem> problems = checkGameFolder(game, ed.project(), ed.tiles().count());
    CHECK(std::any_of(problems.begin(), problems.end(),
                      [](const Problem &p) { return p.text.find("meadow.lvl") != std::string::npos; }));

    // The open level deleted, the first is opened in its place.
    CHECK(ed.openLevel("meadow2.lvl"));
    ed.paint(2, 2);
    CHECK(ed.deleteLevel("meadow2.lvl"));
    CHECK(ed.file() == "world.lvl" && !ed.dirty());
}

// The Open panel: a level right-clicked is the one its buttons are for; each asks first, and Cancel does nothing.
void testOpenPanel(const std::filesystem::path &tmp) {
    Sample e(tmp);
    Editor &ed = e.ed();
    const std::filesystem::path game = e.target.path;
    CHECK(ed.step());
    e.sys.click(kOpenButtonX, kToolbarY);
    CHECK(ed.step());
    CHECK(ed.fileChosen() == "world.lvl");
    // The list from y 84, a row of 11 each: base, caves, clouds, grotto, meadow, world.
    e.sys.click(kPanelRowX, 84 + 4 * 11 + 5, MouseButton::kRight);
    CHECK(ed.step());
    CHECK(ed.fileChosen() == "meadow.lvl" && ed.file() == "world.lvl");
    // Rename, Duplicate and Delete, a row at y 65.
    e.sys.click(kDeleteX, 70);
    CHECK(ed.step());
    CHECK(ed.question().find("Delete meadow.lvl for good?") == 0);
    CHECK(ed.question().find("world.lvl: Level Entrance at") != std::string::npos);
    CHECK(ed.answer("Cancel"));
    CHECK(ed.step());
    CHECK(std::filesystem::exists(game / kLevelsFolder / "meadow.lvl"));
    // Rename: the name typed, then asked.
    e.sys.click(kRenameX, 70);
    CHECK(ed.step());
    CHECK(ed.typing() && ed.typing()->text() == "meadow");
    e.sys.type("2");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.question().find("Rename meadow.lvl to meadow2.lvl?") == 0);
    CHECK(ed.answer("Rename"));
    CHECK(ed.step());
    CHECK(std::filesystem::exists(game / kLevelsFolder / "meadow2.lvl"));
    // Its entrance, and the gate that also needs it.
    CHECK(levelNamesIn(ed.level(), "meadow2.lvl").size() == 2);
    // With changes not saved, it asks to save them first.
    ed.paint(1, 1);
    e.sys.click(kDuplicateX, 70); // for the level open
    CHECK(ed.step());
    CHECK(ed.question().find("save the changes first") != std::string::npos);
    CHECK(ed.answer("Stay"));
    CHECK(ed.dirty());
}

// An object renamed takes the links to it along, in the same step; a name another has is refused. On a map, the
// exits in other levels arriving at it are changed too, when the maker says so.
void testRenameObject(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const int door = ed.placeObject("door", 10, 10);
    const int a = ed.placeObject("switch", 5, 12);
    const int b = ed.placeObject("switch", 7, 12);
    CHECK(door >= 0 && a >= 0 && b >= 0);
    const std::string was = ed.level().objects[size_t(door)].prop("id");
    ed.setProp(a, "target", was);
    ed.setProp(b, "target", was);
    CHECK(ed.step());
    const size_t steps = ed.history().undoSteps();
    ed.setProp(door, "id", "gate");
    CHECK(ed.step());
    CHECK(ed.history().undoSteps() == steps + 1);
    CHECK(ed.level().objects[size_t(a)].prop("target") == "gate" &&
          ed.level().objects[size_t(b)].prop("target") == "gate");
    CHECK(ed.status().find("2 links") != std::string::npos);
    ed.undo();
    CHECK(ed.level().objects[size_t(door)].prop("id") == was);
    CHECK(ed.level().objects[size_t(a)].prop("target") == was);
    ed.redo();
    // Two of one name would make a link work either.
    ed.setProp(a, "id", "gate");
    CHECK(ed.level().objects[size_t(a)].prop("id") != "gate");
    CHECK(ed.status().find("Another object") != std::string::npos);

    // A map whose entrance an exit elsewhere arrives at.
    CHECK(ed.newLevel("map", LevelKind::kMap));
    const int entrance = ed.placeObject("entrance", 6, 6);
    ed.setProp(entrance, "id", "home");
    CHECK(ed.save());
    Level other = readLevel(e.target.path, "level1.lvl");
    other.objects.push_back({"exit", 3, 3, 1, 2, {{"to", "map.lvl"}, {"arrive", "home"}}});
    other.objects.push_back({"exit", 6, 3, 1, 2, {{"to", "level1.lvl"}, {"arrive", "home"}}});
    CHECK(!saveLevel(e.target.path / kLevelsFolder / "level1.lvl", other));
    ed.setProp(entrance, "id", "house");
    CHECK(ed.question().find("An exit in 1 other level arrives at home") == 0);
    CHECK(ed.answer("Change Them"));
    other = readLevel(e.target.path, "level1.lvl");
    CHECK(other.objects[other.objects.size() - 2].prop("arrive") == "house");
    CHECK(other.objects.back().prop("arrive") == "home");
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.levelfiles",
           {
               {"names changed", [](const std::filesystem::path &tmp) { testRenameNames(tmp); }},
               {"rename", [](const std::filesystem::path &tmp) { testRename(tmp); }},
               {"duplicate and delete", [](const std::filesystem::path &tmp) { testDuplicateAndDelete(tmp); }},
               {"open panel", [](const std::filesystem::path &tmp) { testOpenPanel(tmp); }},
               {"rename an object", [](const std::filesystem::path &tmp) { testRenameObject(tmp); }},
           });
