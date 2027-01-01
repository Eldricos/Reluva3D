// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the level editor's editing, as its mouse and
// keys do it, on a new game's first level (docs/engines/platformer/systems/editor.md).

#include "common/stream.h"
#include "common/text.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/formats/stamp.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "engines/platformer/sample/sample_game.h"
#include "image/image.h"

#include "tests/engines/platformer/unit/editing.h"
#include "tests/support/test.h"

#include <algorithm>
#include <deque>
#include <set>
#include <tuple>

using namespace reluva;
using namespace reluva::platformer;
using namespace reluva::platformer::editing;

namespace {

// Where the editor's screen is clicked: a tile of the zoomed level is 32 of its pixels each way.
constexpr int kZoomedTile = 32;
// The panel's rows, at its left: the toolbar's buttons, and the rows of the Level, Game and tile panels.
constexpr int kPanelRowX = 520;
constexpr int kSelectButtonX = 283;
constexpr int kLevelButtonX = 416;
constexpr int kGameButtonX = 448;
constexpr int kOpenButtonX = 477;
constexpr int kCheckButtonX = 509;
constexpr int kToolbarY = 10;

// The tiles of a plane that differ between two levels of one size.
std::vector<std::pair<int, int>> changedTiles(const Level &a, const Level &b, Plane plane) {
    std::vector<std::pair<int, int>> tiles;
    for (int y = 0; y < a.height; ++y)
        for (int x = 0; x < a.width; ++x)
            if (a.tile(plane, x, y) != b.tile(plane, x, y))
                tiles.push_back({x, y});
    return tiles;
}

void testOpens(const std::filesystem::path &tmp) {
    Editing e(tmp);
    CHECK(e.ed().file() == "level1.lvl");
    CHECK(!e.ed().dirty());
    CHECK(e.sys.width() == kEditorW && e.sys.height() == kEditorH);
    CHECK(e.count("start") == 1);
    CHECK(e.ed().step());
    CHECK(e.sys.frames() == 1);
}

void testTiles(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    ed.setLayer(Editor::Layer::kFront);
    ed.setBrush(tile::kBrick);
    ed.paint(5, 5);
    CHECK(e.level().tile(kFrontPlane, 5, 5) == tile::kBrick);
    CHECK(ed.dirty());
    ed.undo();
    CHECK(e.level().tile(kFrontPlane, 5, 5) == 0);
    ed.redo();
    CHECK(e.level().tile(kFrontPlane, 5, 5) == tile::kBrick);
    ed.rectangle(1, 1, 3, 2);
    for (int y = 1; y <= 2; ++y)
        for (int x = 1; x <= 3; ++x)
            CHECK(e.level().tile(kFrontPlane, x, y) == tile::kBrick);
    ed.rectangle(1, 1, 3, 2, true);
    CHECK(e.level().tile(kFrontPlane, 2, 2) == 0);
    // A fill goes over what's alike and joined, and no further.
    ed.setLayer(Editor::Layer::kBack);
    ed.setBrush(tile::kStars);
    ed.fill(0, 0);
    CHECK(e.level().tile(kBackPlane, 0, 0) == tile::kStars);
    CHECK(e.level().tile(kBackPlane, e.level().width - 1, e.level().height - 1) == tile::kStars);
    CHECK(e.level().tile(kFrontPlane, 0, 0) == 0);
    ed.undo();
    CHECK(e.level().tile(kBackPlane, 0, 0) == 0);
    // Painting outside the level does nothing.
    ed.paint(-3, 500);
}

void testObjects(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    ed.setLayer(Editor::Layer::kObjects);
    const int walker = ed.placeObject("walker", 10, 13);
    CHECK(walker >= 0);
    ed.setProp(walker, "dir", "right");
    CHECK(e.level().objects[size_t(walker)].prop("dir") == "right");
    // The type's own value isn't written.
    ed.setProp(walker, "dir", "left");
    CHECK(e.level().objects[size_t(walker)].props.count("dir") == 0);
    // A map's object doesn't go in a level.
    CHECK(ed.placeObject("entrance", 4, 4) < 0);
    // There's one start: placing it again moves it.
    ed.placeObject("start", 20, 10);
    CHECK(e.count("start") == 1);
    // What can be linked to is named as it's placed.
    const int door = ed.placeObject("door", 15, 13);
    const int other = ed.placeObject("door", 17, 13);
    CHECK(e.level().objects[size_t(door)].prop("id") == "door1");
    CHECK(e.level().objects[size_t(other)].prop("id") == "door2");
    // Standing on the tile clicked: a door three high ends there.
    CHECK(e.level().objects[size_t(door)].y == 11 && e.level().objects[size_t(door)].h == 3);
    ed.deleteObject(other);
    CHECK(e.count("door") == 1);
    ed.undo();
    CHECK(e.count("door") == 2);
    // A platform and a zapper are set on or off at first, as a bridge is.
    for (const char *type : {"platform", "zapper", "bridge"}) {
        const PropSpec *on = findPropSpec(*findObjectSpec(type), "on");
        CHECK(on && std::string(on->label) == "At First");
    }
    const int platform = ed.placeObject("platform", 4, 6);
    ed.setProp(platform, "on", "off");
    CHECK(objectProp(e.level().objects[size_t(platform)], "on") == "off");
    // A darkness and a light are named as they're placed, for a switch to work; a platform's Lamp is a number.
    const int dark = ed.placeObject("darkness", 2, 2);
    const int light = ed.placeObject("light", 3, 2);
    CHECK(e.level().objects[size_t(dark)].prop("id") == "darkness1");
    CHECK(!e.level().objects[size_t(light)].prop("id").empty());
    ed.setProp(platform, "light", "64");
    CHECK(objectNumber(e.level().objects[size_t(platform)], "light") == 64);
    // A map's wanderer and blocker don't go in a level.
    CHECK(ed.placeObject("wanderer", 5, 5) < 0 && ed.placeObject("blocker", 6, 5) < 0);
}

void testResizeAndSave(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const int w = e.level().width;
    const int h = e.level().height;
    const int startY = e.level().objects[0].y;
    ed.resizeLevel(w + 10, h + 5, 0, 5);
    CHECK(e.level().width == w + 10 && e.level().height == h + 5);
    CHECK(e.level().objects[0].y == startY + 5);
    CHECK(ed.save());
    CHECK(!ed.dirty());
    Level saved;
    CHECK(!loadLevel(e.target.path / "levels" / "level1.lvl", saved));
    CHECK(writeLevel(saved) == writeLevel(e.level()));

    // A new map, saved at once, and back to the level.
    CHECK(ed.newLevel("map2", LevelKind::kMap));
    CHECK(ed.file() == "map2.lvl" && e.level().kind == LevelKind::kMap);
    CHECK(e.count("start") == 1);
    CHECK(!ed.newLevel("map2", LevelKind::kMap));
    CHECK(!ed.newLevel("../out", LevelKind::kLevel));
    const auto files = ed.levelFiles();
    CHECK(files.size() == 2 && files[0] == "level1.lvl" && files[1] == "map2.lvl");
    CHECK(ed.openLevel("level1.lvl"));
    CHECK(e.level().width == w + 10);
    CHECK(!ed.openLevel("gone.lvl"));
}

// F5 tries the level; Esc comes back to the editor, the level as it was.
void testPlaytest(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const std::string before = writeLevel(e.level());
    e.sys.key(key::kF1 + 4);
    CHECK(ed.step());
    CHECK(ed.testing());
    for (int i = 0; i < 30; ++i)
        ed.step();
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    CHECK(!ed.testing());
    CHECK(writeLevel(e.level()) == before);
}

// Tried with game.ini's abilities, or, as the Level panel's Try Abilities says, with every one a level's power-up
// gives too; a demo, which the title screen plays with game.ini's alone, isn't recorded then.
void testTryAbilities(const std::filesystem::path &tmp) {
    constexpr int kTryAbilitiesY = 248;
    { Editing made(tmp); }
    const std::filesystem::path dir = tmp / "game";
    Project project;
    std::string text;
    CHECK(readText(dir / kProjectFile, text) && !parseProject(text, project));
    project.abilities = kAbilityPogo;
    CHECK(!writeText(dir / kProjectFile, writeProject(project)));
    Level found;
    found.create(10, 5);
    found.objects.push_back({"ability", 2, 2, 1, 1, {{"ability", "swim"}}});
    CHECK(!saveLevel(dir / kLevelsFolder / "found.lvl", found));
    Editing e(tmp, true);
    Editor &ed = e.ed();
    const auto tried = [&](int ability) {
        e.sys.key(key::kF1 + 4);
        CHECK(ed.step());
        const bool can = ed.trial() && ed.trial()->can(ability);
        e.sys.key(key::kEscape);
        CHECK(ed.step());
        return can;
    };
    CHECK(tried(kAbilityPogo) && !tried(kAbilitySwim) && !tried(kAbilityShoot));
    e.sys.click(kLevelButtonX, kToolbarY);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, kTryAbilitiesY);
    CHECK(ed.step());
    CHECK(tried(kAbilityPogo) && tried(kAbilitySwim) && !tried(kAbilityShoot));
    e.sys.key(key::kF1 + 4);
    CHECK(ed.step());
    e.sys.key(key::kF1 + 8);
    CHECK(ed.step());
    CHECK(ed.testing() && !ed.recording());
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    // Back to game.ini's.
    e.sys.click(kPanelRowX, kTryAbilitiesY);
    CHECK(ed.step());
    CHECK(!tried(kAbilitySwim));
}

// Esc with nothing to save leaves for the game; with changes, it asks first.
void testLeave(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    e.sys.key(key::kEscape);
    CHECK(!ed.step());
    Editing changed(tmp / "two");
    changed.ed().setBrush(tile::kBrick);
    changed.ed().paint(1, 1);
    changed.sys.key(key::kEscape);
    CHECK(changed.ed().step());
    changed.sys.key('z', keymod::kCtrl);
    CHECK(changed.ed().step());
    CHECK(changed.ed().dirty()); // the question took the key, not undo
}

// A quick drag gives a move for only some of the tiles it passes: every one between is drawn, or erased.
void testQuickDrag(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    ed.setBrush(tile::kBrick);
    const Level before = e.level();
    const int x = 100;
    const int y = 100;
    e.sys.mouse(EventType::kMouseMove, x, y);
    e.sys.mouse(EventType::kMouseDown, x, y);
    e.sys.mouse(EventType::kMouseMove, x + 5 * kZoomedTile, y);
    e.sys.mouse(EventType::kMouseMove, x + 5 * kZoomedTile, y + 3 * kZoomedTile);
    e.sys.mouse(EventType::kMouseUp, x + 5 * kZoomedTile, y + 3 * kZoomedTile);
    CHECK(ed.step());
    const auto drawn = changedTiles(before, e.level(), kFrontPlane);
    CHECK(drawn.size() == 9);
    if (drawn.empty())
        return;
    const auto [x0, y0] = drawn.front();
    for (int i = 0; i <= 5; ++i)
        CHECK(e.level().tile(kFrontPlane, x0 + i, y0) == tile::kBrick);
    for (int j = 1; j <= 3; ++j)
        CHECK(e.level().tile(kFrontPlane, x0 + 5, y0 + j) == tile::kBrick);
    // One drag, one step to undo.
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(before));
    ed.redo();
    e.sys.key('e');
    e.sys.mouse(EventType::kMouseMove, x + 5 * kZoomedTile, y + 3 * kZoomedTile);
    e.sys.mouse(EventType::kMouseDown, x + 5 * kZoomedTile, y + 3 * kZoomedTile);
    e.sys.mouse(EventType::kMouseMove, x + 5 * kZoomedTile, y);
    e.sys.mouse(EventType::kMouseMove, x, y);
    e.sys.mouse(EventType::kMouseUp, x, y);
    CHECK(ed.step());
    CHECK(writeLevel(e.level()) == writeLevel(before));
}

// Undo or redo in a drag ends its step: the rest of the drag is one of its own, and an object is let go.
void testUndoInDrag(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    ed.setBrush(tile::kBrick);
    const Level before = e.level();
    const int x = 100;
    const int y = 100;
    e.sys.mouse(EventType::kMouseMove, x, y);
    e.sys.mouse(EventType::kMouseDown, x, y);
    e.sys.mouse(EventType::kMouseMove, x + 2 * kZoomedTile, y);
    CHECK(ed.step());
    const auto drawn = changedTiles(before, e.level(), kFrontPlane);
    CHECK(drawn.size() == 3);
    if (drawn.empty())
        return;
    const auto [tx, ty] = drawn.front();
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(writeLevel(e.level()) == writeLevel(before));
    e.sys.mouse(EventType::kMouseMove, x + 2 * kZoomedTile, y + 2 * kZoomedTile);
    e.sys.mouse(EventType::kMouseUp, x + 2 * kZoomedTile, y + 2 * kZoomedTile);
    CHECK(ed.step());
    const Level after = e.level();
    CHECK(after.tile(kFrontPlane, tx + 2, ty + 2) == tile::kBrick);
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(before));
    ed.redo();
    CHECK(writeLevel(e.level()) == writeLevel(after));
    ed.undo();

    // An object dragged, the drag undone: what's under the mouse stays put.
    ed.setLayer(Editor::Layer::kObjects);
    const int walker = ed.placeObject("walker", tx, ty);
    CHECK(walker >= 0);
    if (walker < 0)
        return;
    const LevelObject placed = e.level().objects[size_t(walker)];
    e.sys.mouse(EventType::kMouseMove, x, y);
    e.sys.mouse(EventType::kMouseDown, x, y);
    e.sys.mouse(EventType::kMouseMove, x + 2 * kZoomedTile, y);
    e.sys.key('z', keymod::kCtrl);
    e.sys.mouse(EventType::kMouseMove, x + 4 * kZoomedTile, y);
    e.sys.mouse(EventType::kMouseUp, x + 4 * kZoomedTile, y);
    CHECK(ed.step());
    CHECK(e.level().objects[size_t(walker)] == placed);
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(before));
}

// A tile's animation set in its panel, saved, and read back as the game reads it.
void testTileSettings(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    // The palette, 10 tiles a row of 17 pixels from (465, 24); the tile's rows below it.
    const int t = tile::kCrystal;
    const int turnsIntoY = 234;
    const int afterTicksY = 245;
    const auto setRowOf = [&](Editing &in, int rowY, const std::string &text) {
        in.sys.click(kPanelRowX, rowY);
        for (int i = 0; i < 6; ++i)
            in.sys.key(key::kBackspace);
        in.sys.type(text);
        in.sys.key(key::kReturn);
        CHECK(in.ed().step());
    };
    const auto setRow = [&](int rowY, const std::string &text) { setRowOf(e, rowY, text); };
    const auto showTile = [&](Editing &in) {
        CHECK(in.ed().step());
        in.sys.click(465 + (t % 10) * 17 + 8, 24 + (t / 10) * 17 + 8, MouseButton::kRight);
        CHECK(in.ed().step());
    };
    showTile(e);
    // Turns Into alone: After Ticks is given a time of its own.
    setRow(turnsIntoY, std::to_string(tile::kMushroom));
    // After Ticks takes 1 to 6000, as tiles.ini does.
    setRow(afterTicksY, "0");
    CHECK(ed.status().find("1 to 6000") != std::string::npos);
    e.sys.key('s', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(!ed.dirty());
    std::vector<TileInfo> expected = builtinTiles().info;
    expected[size_t(t)].animNext = tile::kMushroom;
    expected[size_t(t)].animTicks = 10;
    Art fresh;
    CHECK(fresh.load(e.target.path).empty());
    CHECK(fresh.tiles().info == expected);
    // Turns Into emptied: no animation, and no time for one.
    setRow(turnsIntoY, "");
    setRow(afterTicksY, "30");
    e.sys.key('s', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(!ed.dirty());
    CHECK(fresh.load(e.target.path).empty());
    CHECK(fresh.tiles().info == builtinTiles().info);

    // tiles.png made smaller by another program, its last row taken off: the tiles it still has keep their
    // settings, saved from the editor open as it changed and from one opened afresh.
    const image::Image &whole = builtinTiles().image;
    image::Image small;
    small.w = whole.w;
    small.h = whole.h - kTileSize;
    small.rgba.assign(whole.rgba.begin(), whole.rgba.begin() + std::ptrdiff_t(size_t(small.w) * size_t(small.h) * 4));
    CHECK(writeFile(e.target.path / "tiles.png", image::encodePng(small)));
    const size_t left = size_t(tilesInImage(small.w, small.h));
    CHECK(size_t(t) < left && left < builtinTiles().info.size());
    const auto kept = [&](int ticks) {
        CHECK(fresh.load(e.target.path).empty());
        const std::vector<TileInfo> &info = fresh.tiles().info;
        CHECK(info.size() == left);
        for (size_t i = 0; i < info.size(); ++i)
            if (i != size_t(t))
                CHECK(info[i] == builtinTiles().info[i]);
        CHECK(info[size_t(t)].animNext == tile::kMushroom && info[size_t(t)].animTicks == ticks);
    };
    setRow(turnsIntoY, std::to_string(tile::kMushroom));
    setRow(afterTicksY, "20");
    CHECK(ed.save());
    kept(20);
    Editing afresh(tmp, true);
    CHECK(afresh.ed().status().find("F1") != std::string::npos);
    showTile(afresh);
    setRowOf(afresh, afterTicksY, "25");
    afresh.sys.key('s', keymod::kCtrl);
    CHECK(afresh.ed().step());
    CHECK(!afresh.ed().dirty());
    kept(25);

    // A tiles.ini that can't be read isn't here to be saved again: saving asks before writing over it.
    std::string text;
    CHECK(readText(e.target.path / "tiles.ini", text));
    std::string broken = text;
    broken.insert(broken.find("[tiles]\n") + 8, "2=sollid\n");
    CHECK(!writeText(e.target.path / "tiles.ini", broken));
    Editing unread(tmp, true);
    Editor &u = unread.ed();
    CHECK(u.status().find("sollid") != std::string::npos);
    showTile(unread);
    setRowOf(unread, turnsIntoY, std::to_string(tile::kMushroom));
    setRowOf(unread, afterTicksY, "40");
    unread.sys.key('s', keymod::kCtrl);
    CHECK(u.step());
    const auto onDisk = [&] {
        std::string now;
        CHECK(readText(e.target.path / "tiles.ini", now));
        return now;
    };
    CHECK(u.dirty());
    CHECK(onDisk() == broken);
    // The dialog's two buttons, either side of the screen's middle.
    const int dontSaveX = kEditorW / 2 + 37;
    const int saveOverX = kEditorW / 2 - 37;
    const int buttonY = kEditorH / 2 + 9;
    unread.sys.click(dontSaveX, buttonY);
    CHECK(u.step());
    CHECK(u.dirty());
    CHECK(onDisk() == broken);
    CHECK(u.status() == "The tiles' settings aren't saved");
    unread.sys.key('s', keymod::kCtrl);
    CHECK(u.step());
    unread.sys.click(saveOverX, buttonY);
    CHECK(u.step());
    CHECK(!u.dirty());
    CHECK(onDisk() != broken);
    CHECK(fresh.load(e.target.path).empty());
    CHECK(fresh.tiles().info[size_t(t)].animTicks == 40);
}

// The Level panel's backdrop layers: the first added by choosing its picture, more added, set, moved and taken away,
// each a step, and saved as they were set.
void testBackdropLayers(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    for (const char *name : {"hills.png", "sky.png"})
        CHECK(!writeText(e.target.path / name, ""));
    // The panel's rows and buttons for the layer shown, under Par.
    constexpr int kBackdropY = 155;
    constexpr int kLayerButtonsY = 220;
    constexpr int kAddX = 485;
    constexpr int kRemoveX = 528;
    constexpr int kFartherX = 571;
    constexpr int kAcrossY = 230;
    constexpr int kAnchorY = 252;
    constexpr int kRepeatY = 274;
    CHECK(ed.step());
    e.sys.click(kLevelButtonX, kToolbarY);
    CHECK(ed.step());
    CHECK(e.level().backdrops.empty());
    e.sys.click(kPanelRowX, kBackdropY);
    CHECK(ed.step());
    CHECK(e.level().backdrops.size() == 1 && e.level().backdrops[0].file == "hills.png");
    // A copy in front of it, shown, its picture changed.
    e.sys.click(kAddX, kLayerButtonsY);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, kBackdropY);
    CHECK(ed.step());
    CHECK(e.level().backdrops.size() == 2 && e.level().backdrops[1].file == "sky.png");
    e.sys.click(kPanelRowX, kAcrossY);
    e.sys.key(key::kBackspace);
    e.sys.key(key::kBackspace);
    e.sys.type("25");
    e.sys.key(key::kReturn);
    e.sys.click(kPanelRowX, kAnchorY);
    e.sys.click(kPanelRowX, kRepeatY);
    CHECK(ed.step());
    Backdrop sky;
    sky.file = "sky.png";
    sky.speed = 25;
    sky.bottom = true;
    sky.repeat = BackdropRepeat::kAcross;
    CHECK(e.level().backdrops[1] == sky);
    // Moved behind the first; undone, in front again.
    e.sys.click(kFartherX, kLayerButtonsY);
    CHECK(ed.step());
    CHECK(e.level().backdrops[0] == sky && e.level().backdrops[1].file == "hills.png");
    ed.undo();
    CHECK(e.level().backdrops[1] == sky);
    ed.redo();
    CHECK(ed.save());
    Level saved;
    CHECK(!loadLevel(e.target.path / kLevelsFolder / ed.file(), saved));
    CHECK(saved.backdrops == e.level().backdrops);
    // Each taken away; with none, the panel has no layer to show.
    e.sys.click(kRemoveX, kLayerButtonsY);
    CHECK(ed.step());
    CHECK(e.level().backdrops.size() == 1 && e.level().backdrops[0].file == "hills.png");
    e.sys.click(kRemoveX, kLayerButtonsY);
    CHECK(ed.step());
    CHECK(e.level().backdrops.empty());
    e.sys.click(kRemoveX, kLayerButtonsY);
    CHECK(ed.step());
    CHECK(e.level().backdrops.empty());
}

// The pickers offer only the files the game can use; Open and Check name the others.
void testPickers(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const std::filesystem::path dir = e.target.path;
    std::filesystem::create_directories(dir / kMusicFolder);
    for (const char *name : {"Forest Theme.mid", "theme.mid"})
        CHECK(!writeText(dir / kMusicFolder / name, ""));
    for (const char *name : {"Sky Picture.png", "sky.png"})
        CHECK(!writeText(dir / name, ""));
    CHECK(!saveLevel(dir / kLevelsFolder / "Level 2.lvl", e.level()));
    CHECK(!saveLevel(dir / kLevelsFolder / "level3.lvl", e.level()));
    // Each picker clicked through all it has and more, the game saved and read back each time.
    std::set<std::string> music;
    std::set<std::string> pictures;
    std::set<std::string> next;
    CHECK(ed.step());
    e.sys.click(kLevelButtonX, kToolbarY);
    CHECK(ed.step());
    for (int i = 0; i < 4; ++i) {
        for (const int y : {133, 155, 166}) // Music, Backdrop, Next Level
            e.sys.click(kPanelRowX, y);
        CHECK(ed.step());
        music.insert(e.level().music);
        pictures.insert(e.level().backdrops.empty() ? "" : e.level().backdrops[0].file);
        next.insert(e.level().next);
        CHECK(ed.save());
        Level level;
        CHECK(!loadLevel(dir / kLevelsFolder / ed.file(), level));
    }
    CHECK((music == std::set<std::string>{"", "theme.mid"}));
    CHECK((pictures == std::set<std::string>{"", "sky.png"}));
    CHECK((next == std::set<std::string>{"", "level1.lvl", "level3.lvl"}));
    std::set<std::string> first;
    std::set<std::string> title;
    std::set<std::string> map;
    e.sys.click(kGameButtonX, kToolbarY);
    CHECK(ed.step());
    for (int i = 0; i < 4; ++i) {
        for (const int y : {64, 141, 152}) // First Level, Title Music, Map Music
            e.sys.click(kPanelRowX, y);
        CHECK(ed.step());
        CHECK(ed.save());
        Project project;
        CHECK(!loadProject(dir, project));
        first.insert(project.start);
        title.insert(project.titleMusic);
        map.insert(project.mapMusic);
    }
    CHECK((first == std::set<std::string>{"level1.lvl", "level3.lvl"}));
    CHECK((title == std::set<std::string>{"", "theme.mid"}));
    CHECK((map == std::set<std::string>{"", "theme.mid"}));

    // On a map, an entrance's level and a gate's.
    CHECK(ed.newLevel("map2", LevelKind::kMap));
    ed.setLayer(Editor::Layer::kFront);
    ed.setBrush(tile::kBrick);
    const Level plain = e.level();
    e.sys.click(100, 100);
    CHECK(ed.step());
    const auto drawn = changedTiles(plain, e.level(), kFrontPlane);
    CHECK(drawn.size() == 1);
    if (drawn.empty())
        return;
    ed.undo();
    const auto [tx, ty] = drawn.front();
    const int entrance = ed.placeObject("entrance", tx, ty);
    const int gate = ed.placeObject("gate", tx + 2, ty);
    CHECK(entrance >= 0 && gate >= 0);
    if (entrance < 0 || gate < 0)
        return;
    ed.setLayer(Editor::Layer::kObjects);
    // Below the map's object types, 9 a row of 25 pixels: the chosen object's name, then its rows.
    const auto onMap = std::count_if(objectSpecs().begin(), objectSpecs().end(),
                                     [](const ObjectSpec &spec) { return spec.where != Where::kLevel; });
    const int propsY = 69 + int((onMap + 8) / 9) * 25;
    for (const auto &[index, clickX, rowY] :
         {std::tuple{entrance, 100, propsY}, std::tuple{gate, 100 + 2 * kZoomedTile, propsY + 11}}) {
        CHECK(ed.step());
        e.sys.click(clickX, 100);
        CHECK(ed.step());
        std::set<std::string> levels;
        for (int i = 0; i < 5; ++i) {
            e.sys.click(kPanelRowX, rowY + 5);
            CHECK(ed.step());
            const std::string chosen = e.level().objects[size_t(index)].prop("level");
            CHECK(chosen.empty() ? index == gate : plainFileName(chosen));
            levels.insert(chosen);
        }
        // A gate can open on other things than a level, so its level can be none.
        std::set<std::string> offered = {"level1.lvl", "level3.lvl", "map2.lvl"};
        if (index == gate)
            offered.insert("");
        CHECK(levels == offered);
    }

    // Open lists the level whose name the game can't use, and says why when it's clicked.
    e.sys.click(kOpenButtonX, kToolbarY);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, 89);
    CHECK(ed.step());
    CHECK(ed.file() == "map2.lvl");
    CHECK(ed.status().find("Level 2.lvl can't be used") != std::string::npos);
    // The rule in full, as plainFileName has it, in what the status line has room for.
    CHECK(ed.status().find("-, _ and dots, no dot first or two together") != std::string::npos);
    CHECK(canvas::textWidth(ed.status()) <= kEditorW - canvas::textWidth(ed.file()) - 16);
    e.sys.click(kCheckButtonX, kToolbarY);
    CHECK(ed.step());
    const auto says = [&](const std::string &text) {
        return std::any_of(ed.problems().begin(), ed.problems().end(),
                           [&](const Problem &p) { return p.text.find(text) != std::string::npos; });
    };
    CHECK(says("levels/Level 2.lvl can't be used"));
    CHECK(says("music/Forest Theme.mid can't be used"));
    CHECK(says("Sky Picture.png can't be used"));
    CHECK(!says("theme.mid can't be used") && !says("sky.png can't") && !says("level3.lvl can't"));
}

// Saved, what the engine doesn't know in a level and in game.ini is still there, and so are their comments.
void testKeepsUnused(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    CHECK(!writeNewGame(dir, "Kept", true));
    std::string text;
    CHECK(readText(dir / kLevelsFolder / "level1.lvl", text));
    text.insert(text.find("[background]"), "# not yet\nweather=rain\n");
    text.insert(text.find("[objects]"), "# who's where\n");
    CHECK(!writeText(dir / kLevelsFolder / "level1.lvl", text + "\n[notes]\nA cave goes here\n"));
    CHECK(readText(dir / kProjectFile, text));
    text.insert(text.find("editor="), "; shown while it's made\n");
    CHECK(!writeText(dir / kProjectFile, text + "\n[credits]\nmusic=Someone\n"));
    QueueSystem sys;
    GameTarget target;
    target.path = dir;
    target.savePath = tmp / "saves";
    Editor ed(sys, target, nullptr);
    CHECK(!ed.open());
    ed.setBrush(tile::kBrick);
    ed.paint(1, 1);
    CHECK(ed.step());
    sys.click(kGameButtonX, kToolbarY);
    CHECK(ed.step());
    sys.click(kPanelRowX, 163); // Editor Shown
    CHECK(ed.step());
    CHECK(ed.save());
    CHECK(readText(dir / kLevelsFolder / "level1.lvl", text));
    CHECK(text.find("\n# not yet\nweather=rain\n") < text.find("[background]"));
    CHECK(text.find("\n# who's where\n[objects]\n") != std::string::npos);
    CHECK(text.find("\n[notes]\nA cave goes here\n") != std::string::npos);
    CHECK(readText(dir / kProjectFile, text));
    CHECK(text.find("\n; shown while it's made\neditor=0\n") != std::string::npos);
    CHECK(text.find("\n[credits]\nmusic=Someone\n") != std::string::npos);
}

// The Game panel's Coyote Ticks and Jump Buffer, typed and saved to game.ini, each in its range.
void testJumpAllowances(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const int coyoteY = 231;
    const int bufferY = 242;
    CHECK(ed.step());
    e.sys.click(kGameButtonX, kToolbarY);
    CHECK(ed.step());
    const auto setRow = [&](int rowY, const std::string &text) {
        e.sys.click(kPanelRowX, rowY);
        for (int i = 0; i < 6; ++i)
            e.sys.key(key::kBackspace);
        e.sys.type(text);
        e.sys.key(key::kReturn);
        CHECK(ed.step());
    };
    setRow(coyoteY, "61");
    CHECK(ed.status().find("0 to 60") != std::string::npos);
    setRow(coyoteY, "0");
    setRow(bufferY, "12");
    CHECK(ed.save());
    Project project;
    CHECK(!loadProject(tmp / "game", project));
    CHECK(project.tuning.coyote == 0);
    CHECK(project.tuning.jumpBuffer == 12);
}

// The Game panel's Camera page, a page back from the first: its numbers typed and saved to game.ini's [view], each
// in its range.
void testViewSettings(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const int settingsY = 178;
    const auto rowY = [](int index) { return 187 + index * 11; };
    CHECK(ed.step());
    e.sys.click(kGameButtonX, kToolbarY);
    CHECK(ed.step());
    // Back past Objects, the last, Items, Boosts, Weapons, Health, Episodes, Abilities and Enemies, to Camera.
    for (int i = 0; i < 9; ++i) {
        e.sys.click(kPanelRowX, settingsY, MouseButton::kRight);
        CHECK(ed.step());
    }
    const auto setRow = [&](int y, const std::string &text) {
        e.sys.click(kPanelRowX, y);
        for (int i = 0; i < 6; ++i)
            e.sys.key(key::kBackspace);
        e.sys.type(text);
        e.sys.key(key::kReturn);
        CHECK(ed.step());
    };
    setRow(rowY(12), "201"); // Look Down
    CHECK(ed.status().find("0 to 200") != std::string::npos);
    setRow(rowY(12), "90");
    setRow(rowY(0), "0"); // Lead
    CHECK(ed.save());
    Project project;
    CHECK(!loadProject(tmp / "game", project));
    ViewTuning expected;
    expected.lookDown = 90;
    expected.lead = 0;
    CHECK(project.view == expected);
    CHECK(project.tuning == Tuning{});
    std::string text;
    CHECK(readText(tmp / "game" / kProjectFile, text));
    CHECK(text.find("\n[view]\nlead=0\nlook_down=90\n") != std::string::npos);
}

// The Game panel's Tiles page: Enemy Spring and Enemy Water turned off, saved to game.ini's [game], and on again.
void testEnemyTileSettings(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const auto rowY = [](int index) { return 187 + index * 11; };
    CHECK(ed.step());
    e.sys.click(kGameButtonX, kToolbarY);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, 178); // Settings: Tiles, after Player
    CHECK(ed.step());
    CHECK(ed.project().enemySprings && ed.project().enemyWater);
    e.sys.click(kPanelRowX, rowY(6)); // Enemy Spring, after the six numbers
    CHECK(ed.step());
    CHECK(!ed.project().enemySprings && ed.project().enemyWater && ed.dirty(Part::kGame));
    e.sys.click(kPanelRowX, rowY(7));
    CHECK(ed.step());
    CHECK(!ed.project().enemyWater);
    CHECK(ed.save());
    std::string text;
    CHECK(readText(tmp / "game" / kProjectFile, text));
    CHECK(text.find("enemy_springs=0\nenemy_water=0\n") != std::string::npos);
    ed.undo();
    CHECK(ed.project().enemySprings == false && ed.project().enemyWater);
}

// Check looks at the whole game; its panel scrolls, and a problem with a place goes there, in another level opening
// it first, as Open does.
void testCheckPanel(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(ed.step());
    e.sys.click(kCheckButtonX, kToolbarY);
    CHECK(ed.step());
    // A new game has nothing to be told.
    CHECK(ed.problems().empty());
    // Doors that nothing opens, with no tiles to open, more than the panel has room for; and in another level, a
    // holder with no gem and no target.
    for (int x = 8; x <= 30; x += 2)
        CHECK(ed.placeObject("door", x, 7) >= 0);
    Level other = e.level();
    other.objects = {{"start", 2, 11, 1, 1, {}}, {"exit", 36, 10, 1, 2, {}}, {"holder", 20, 6, 1, 1, {}}};
    CHECK(!saveLevel(e.target.path / kLevelsFolder / "level2.lvl", other));
    e.sys.click(kCheckButtonX, kToolbarY); // the panel closed, and opened again: checked again
    e.sys.click(kCheckButtonX, kToolbarY);
    CHECK(ed.step());
    const std::vector<Problem> problems = ed.problems();
    CHECK(problems.size() == 26);
    if (problems.size() != 26)
        return;
    CHECK(problems.front().level == "level1.lvl" && problems.back().level == "level2.lvl");
    // The first problem's place, clicked: its door chosen, the view on it.
    const int firstX = kPanelRowX;
    const int firstY = 46;
    const auto clicked = [&](size_t index) {
        e.sys.click(firstX, firstY);
        CHECK(ed.step());
        const Problem &p = problems[index];
        const auto [mx, my] = ed.middleTile();
        return ed.status() == p.text && ed.layer() == Editor::Layer::kObjects && ed.selected() == p.object &&
               mx == p.x && my == p.y + 1;
    };
    CHECK(clicked(0));
    // The wheel over the panel goes down a problem; PgDn a page and PgUp back.
    e.sys.wheel(firstX, 200, -1);
    CHECK(ed.step());
    CHECK(clicked(1));
    e.sys.key(key::kPageDown);
    CHECK(ed.step());
    e.sys.click(firstX, firstY);
    CHECK(ed.step());
    const auto shown =
        std::find_if(problems.begin(), problems.end(), [&](const Problem &p) { return p.text == ed.status(); });
    CHECK(shown - problems.begin() > 2 && shown - problems.begin() < 20);
    e.sys.key(key::kPageUp);
    CHECK(ed.step());
    CHECK(clicked(1));
    // At the foot, the last: the other level's, which asks first about the changes here.
    for (int i = 0; i < 30; ++i)
        e.sys.wheel(firstX, 200, -1);
    CHECK(ed.step());
    e.sys.click(firstX, firstY);
    CHECK(ed.step());
    CHECK(ed.file() == "level1.lvl" && ed.dirty());
    e.sys.click(kEditorW / 2, kEditorH / 2 + 9); // Don't Save
    CHECK(ed.step());
    const Problem &last = problems.back();
    CHECK(ed.file() == "level2.lvl" && !ed.dirty());
    CHECK(ed.status() == last.text && ed.selected() == last.object && last.x == 20 && last.y == 6);
    CHECK(ed.middleTile() == std::pair(20, 6));
    // A problem without a place, in the level open, can't be clicked.
    ed.deleteObject(2);
    ed.deleteObject(1);
    e.sys.click(kCheckButtonX, kToolbarY);
    e.sys.click(kCheckButtonX, kToolbarY);
    CHECK(ed.step());
    CHECK(ed.problems().size() == 1 && ed.problems().front().line() == "level2.lvl: It has no Exit Door");
    e.sys.click(firstX, firstY);
    CHECK(ed.step());
    CHECK(ed.status() == last.text);

    // game.ini's start named in another case than its file: opened by the file's name, and checked once.
    Project project;
    CHECK(!loadProject(e.target.path, project));
    project.start = "Level1.lvl";
    CHECK(!writeText(e.target.path / "game.ini", writeProject(project)));
    Editing again(tmp, true);
    Editor &ae = again.ed();
    CHECK(ae.file() == "level1.lvl");
    CHECK(ae.placeObject("door", 8, 7) >= 0);
    CHECK(ae.step());
    again.sys.click(kCheckButtonX, kToolbarY);
    CHECK(ae.step());
    std::set<std::string> told;
    for (const Problem &p : ae.problems())
        CHECK(p.level != "Level1.lvl" && told.insert(p.line()).second);
    CHECK(told.count("level1.lvl: The Door at 8,5 has no front tiles in its area to open"));
}

// The level's tile under a pixel of the screen, found by drawing a brick there and undoing it.
std::pair<int, int> tileUnder(Editing &e, int x, int y) {
    Editor &ed = e.ed();
    ed.setLayer(Editor::Layer::kFront);
    ed.setTool(Editor::Tool::kDraw);
    ed.setBrush(tile::kBrick);
    const Level before = e.level();
    e.sys.click(x, y);
    CHECK(ed.step());
    const auto drawn = changedTiles(before, e.level(), kFrontPlane);
    CHECK(drawn.size() == 1);
    ed.undo();
    return drawn.empty() ? std::pair(-1, -1) : drawn.front();
}

// Whether the Select tool's region is the rectangle.
bool regionIs(const Editor &ed, int x, int y, int w, int h) {
    return ed.region() && *ed.region() == Editor::Region{x, y, w, h};
}

// The objects of a level that another doesn't have, by its place in it: what was pasted.
std::vector<LevelObject> addedObjects(const Level &before, const Level &after) {
    return {after.objects.begin() + std::ptrdiff_t(before.objects.size()), after.objects.end()};
}

// A set piece in the new game's level, for the region (3, 3) to (10, 11): stars behind and bricks in front, a switch
// working its door, and a plate working a bridge outside the region.
struct SetPiece {
    int sw;
    int door;
    int plate;
    int bridge;
};

SetPiece buildSetPiece(Editor &ed) {
    ed.setLayer(Editor::Layer::kBack);
    ed.setBrush(tile::kStars);
    ed.rectangle(4, 4, 9, 6);
    ed.setLayer(Editor::Layer::kFront);
    ed.setBrush(tile::kBrick);
    ed.rectangle(4, 8, 9, 8);
    ed.setLayer(Editor::Layer::kObjects);
    const SetPiece piece = {ed.placeObject("switch", 5, 11), ed.placeObject("door", 8, 11),
                            ed.placeObject("plate", 6, 11), ed.placeObject("bridge", 20, 7)};
    CHECK(piece.sw >= 0 && piece.door >= 0 && piece.plate >= 0 && piece.bridge >= 0);
    ed.setProp(piece.sw, "target", "door1");
    ed.setProp(piece.plate, "target", "bridge1");
    ed.setLayer(Editor::Layer::kFront);
    ed.setTool(Editor::Tool::kSelect);
    return piece;
}

// The first object of a type among some.
const LevelObject *firstOf(const std::vector<LevelObject> &objects, const std::string &type) {
    const auto found =
        std::find_if(objects.begin(), objects.end(), [&](const LevelObject &o) { return o.type == type; });
    return found == objects.end() ? nullptr : &*found;
}

// Stamps: a region saved under a name, its file read back the same, listed, taken and pasted with its links as a
// paste is, one step to undo; the clipboard saved by the keys; objects alone; renamed and deleted; bad ones refused,
// and named by Check.
void testStamps(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const std::filesystem::path stamps = e.target.path / kStampsFolder;
    const SetPiece piece = buildSetPiece(ed);
    ed.selectRegion(3, 3, 10, 11);
    CHECK(ed.stamps().empty());
    CHECK(!ed.saveAsStamp("a room") && !ed.saveAsStamp("") && ed.stamps().empty());
    CHECK(ed.saveAsStamp("room"));
    CHECK(ed.status() == "Saved the selection as the stamp room");
    CHECK(ed.stamps() == std::vector<std::string>{"room"});
    // Saving takes the selection without changing the clipboard.
    CHECK(ed.clipboard().width == 0);
    Stamp saved;
    CHECK(!loadStamp(e.target.path, "room", saved));
    CHECK(saved.tiles && saved.piece.width == 8 && saved.piece.height == 9 && saved.piece.objects.size() == 3);
    for (int p = 0; p < kPlanes; ++p)
        for (int y = 0; y < 9; ++y)
            for (int x = 0; x < 8; ++x)
                CHECK(saved.piece.tile(Plane(p), x, y) == e.level().tile(Plane(p), 3 + x, 3 + y));
    const LevelObject *savedDoor = firstOf(saved.piece.objects, "door");
    CHECK(savedDoor && savedDoor->x == 5 && savedDoor->y == 6 && savedDoor->prop("id") == "door1");
    Stamp again;
    CHECK(!parseStamp(writeStamp(saved), again) && again == saved && writeStamp(again) == writeStamp(saved));

    // Taken onto the clipboard and pasted: named afresh, the link among them following, the one outside kept.
    ed.dropSelection();
    CHECK(ed.takeStamp("room"));
    CHECK(ed.clipboardTiles() && ed.clipboard().width == 8 && ed.clipboard().objects.size() == 3);
    const Level before = e.level();
    CHECK(ed.step());
    const size_t steps = ed.history().undoSteps();
    CHECK(ed.paste(24, 2));
    CHECK(ed.step());
    CHECK(ed.history().undoSteps() == steps + 1);
    const std::vector<LevelObject> pasted = addedObjects(before, e.level());
    const LevelObject *sw = firstOf(pasted, "switch");
    const LevelObject *door = firstOf(pasted, "door");
    const LevelObject *plate = firstOf(pasted, "plate");
    CHECK(sw && door && plate);
    if (!sw || !door || !plate)
        return;
    CHECK(door->x == 29 && door->y == 8 && door->prop("id") == "door2" && sw->prop("target") == "door2");
    CHECK(plate->prop("target") == "bridge1");
    CHECK(e.level().tile(kBackPlane, 25, 3) == tile::kStars && e.level().tile(kFrontPlane, 25, 7) == tile::kBrick);
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(before));

    // With nothing chosen, Ctrl+Shift+C saves the clipboard, under the name typed.
    ed.dropSelection();
    e.sys.key('c', keymod::kCtrl | keymod::kShift);
    CHECK(ed.step());
    e.sys.key('a', keymod::kCtrl);
    e.sys.type("hall");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.status() == "Saved the clipboard as the stamp hall");
    CHECK(ed.stamps() == (std::vector<std::string>{"hall", "room"}));
    // Saved over only once asked.
    e.sys.key('c', keymod::kCtrl | keymod::kShift);
    e.sys.key('a', keymod::kCtrl);
    e.sys.type("room");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.answer("Cancel"));
    CHECK(ed.step());
    // A name in another case is that stamp's, as its file is found in any case: asked, and saved under its own.
    e.sys.key('c', keymod::kCtrl | keymod::kShift);
    e.sys.key('a', keymod::kCtrl);
    e.sys.type("ROOM");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.answer("Save Over"));
    CHECK(ed.step());
    CHECK(ed.status() == "Saved the clipboard as the stamp room");
    CHECK(ed.stamps() == (std::vector<std::string>{"hall", "room"}));

    // Objects alone, chosen on the Objects layer: no tiles in the file.
    ed.setLayer(Editor::Layer::kObjects);
    ed.chooseObject(piece.sw);
    ed.chooseObject(piece.door, true);
    CHECK(ed.saveAsStamp("pair"));
    std::string written;
    CHECK(readText(stamps / "pair.txt", written));
    CHECK(written.find("tiles=0") != std::string::npos && written.find("[foreground]") == std::string::npos);
    CHECK(ed.takeStamp("pair") && !ed.clipboardTiles() && ed.clipboard().objects.size() == 2);

    // Renamed, not to a name taken or one a stamp can't have; deleted.
    CHECK(!ed.renameStampTo("hall", "room") && !ed.renameStampTo("hall", "the hall"));
    CHECK(ed.renameStampTo("hall", "corridor"));
    CHECK(ed.stamps() == (std::vector<std::string>{"corridor", "pair", "room"}));
    CHECK(std::filesystem::exists(stamps / "corridor.txt") && !std::filesystem::exists(stamps / "hall.txt"));
    CHECK(ed.removeStamp("corridor") && !ed.removeStamp("corridor"));
    CHECK(ed.stamps() == (std::vector<std::string>{"pair", "room"}));

    // A stamp with a tile the tileset hasn't isn't taken; one that can't be read, one of an object no type has, and
    // a file named so it isn't listed are named by Check.
    const int tiles = ed.art().tiles().count();
    CHECK(!writeText(stamps / "past.txt", text::format("[stamp]\nwidth=2\nheight=1\n[background]\n0 0\n"
                                                       "[foreground]\n1 %d\n",
                                                       tiles + 3)));
    CHECK(!writeText(stamps / "junk.txt", "[stamp]\nwidth=two\n"));
    CHECK(!writeText(stamps / "gizmo.txt", "[stamp]\nwidth=1\nheight=1\ntiles=0\n[objects]\ngizmo 0 0\n"));
    CHECK(!writeText(stamps / "my stamp.txt", "[stamp]\nwidth=1\nheight=1\ntiles=0\n"));
    const Level clip = ed.clipboard();
    CHECK(!ed.takeStamp("past") && ed.clipboard() == clip);
    CHECK(ed.status().find("Not taken: the stamp past: line 7") == 0);
    CHECK(ed.takeStamp("gizmo"));
    e.sys.click(kCheckButtonX, kToolbarY);
    CHECK(ed.step());
    const auto says = [&](const std::string &said) {
        return std::any_of(ed.problems().begin(), ed.problems().end(),
                           [&](const Problem &p) { return p.text.find(said) != std::string::npos; });
    };
    CHECK(says(text::format("The stamp past has tiles past tiles.png's %d, up to tile %d", tiles, tiles + 3)));
    CHECK(says("The stamp junk: line 2"));
    CHECK(says("The stamp gizmo has an object of a type the engine doesn't know, gizmo"));
    CHECK(says("stamps/my stamp.txt isn't listed"));
    CHECK(!says("The stamp room") && !says("The stamp pair"));
    CHECK(ed.stamps() == (std::vector<std::string>{"gizmo", "junk", "pair", "past", "room"}));

    // Ctrl+Shift+V shows them, each with its size or why it can't be used.
    e.sys.key('v', keymod::kCtrl | keymod::kShift);
    CHECK(ed.step());
    CHECK(ed.stampsShown());
}

// Stamp files read and refused as the format says.
void testStampFiles(const std::filesystem::path &) {
    Stamp stamp;
    CHECK(!parseStamp("[stamp]\nwidth=3\nheight=1\n[background]\n0*3\n[foreground]\n1 2 1\n[objects]\n"
                      "sign 1 0 text=\"Hi there\"\n",
                      stamp));
    CHECK(stamp.tiles && stamp.piece.width == 3 && stamp.piece.tile(kFrontPlane, 1, 0) == 2);
    CHECK(stamp.piece.objects.size() == 1 && stamp.piece.objects[0].prop("text") == "Hi there");
    Stamp back;
    CHECK(!parseStamp(writeStamp(stamp), back) && back == stamp);
    // Objects alone: no planes, and none taken.
    CHECK(!parseStamp("[stamp]\nwidth=2\nheight=2\ntiles=0\n[objects]\npoints 1 1\n", stamp) && !stamp.tiles);
    CHECK(!parseStamp(writeStamp(stamp), back) && back == stamp);
    for (const char *bad : {
             "",                                                                           // no [stamp]
             "[stamp]\nwidth=2\n",                                                         // no height
             "[stamp]\nwidth=2\nheight=1\nname=x\n[background]\n0 0\n[foreground]\n0 0\n", // a key it hasn't
             "[stamp]\nwidth=2\nheight=1\n[background]\n0 0\n",                            // no front plane
             "[stamp]\nwidth=2\nheight=1\n[background]\n0 0\n[foreground]\n0 0 0\n",       // a row too long
             "[stamp]\nwidth=2\nheight=1\ntiles=0\n[foreground]\n0 0\n",                   // tiles, of objects alone
             "[stamp]\nwidth=2\nheight=1\ntiles=0\n[objects]\npoints 2 0\n",               // an object outside it
             "[stamp]\nwidth=2\nheight=1\ntiles=0\n[level]\nname=x\n",                     // a level's section
             "[stamp]\nwidth=2\nheight=1\ntiles=0\n[objects]\npoints 0 0\n[objects]\npoints 1 0\n", // twice
         }) {
        CHECK(parseStamp(bad, stamp));
        CHECK(stamp == Stamp{});
    }
    CHECK(stampName("Room_2-a") && !stampName("") && !stampName("a.b") && !stampName(std::string(33, 'a')));
}

// A region's two planes and its objects copied and pasted: the copies named afresh, their links to each other
// following them and a link outside kept; one step to undo.
void testCopyPaste(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    buildSetPiece(ed);
    // From corner to corner, either way.
    ed.selectRegion(10, 11, 3, 3);
    CHECK(regionIs(ed, 3, 3, 8, 9));
    CHECK(ed.status().find("8 x 9 tiles, 3 objects") == 0);
    CHECK(ed.copy());
    CHECK(ed.clipboardTiles() && ed.clipboard().width == 8 && ed.clipboard().height == 9);
    CHECK(ed.clipboard().objects.size() == 3);
    const Level before = e.level();
    CHECK(ed.step());
    const size_t steps = ed.history().undoSteps();
    CHECK(ed.paste(24, 2));
    CHECK(ed.step());
    CHECK(ed.history().undoSteps() == steps + 1);
    CHECK(ed.status() == "Pasted 8 x 9 tiles and 3 objects");
    for (int p = 0; p < kPlanes; ++p)
        for (int y = 0; y < 9; ++y)
            for (int x = 0; x < 8; ++x)
                CHECK(e.level().tile(Plane(p), 24 + x, 2 + y) == before.tile(Plane(p), 3 + x, 3 + y));
    CHECK(e.level().tile(kBackPlane, 25, 3) == tile::kStars && e.level().tile(kFrontPlane, 25, 7) == tile::kBrick);
    CHECK(std::equal(before.objects.begin(), before.objects.end(), e.level().objects.begin()));
    const std::vector<LevelObject> pasted = addedObjects(before, e.level());
    CHECK(pasted.size() == 3);
    const LevelObject *sw = firstOf(pasted, "switch");
    const LevelObject *door = firstOf(pasted, "door");
    const LevelObject *plate = firstOf(pasted, "plate");
    CHECK(sw && door && plate);
    if (!sw || !door || !plate)
        return;
    CHECK(sw->x == 26 && sw->y == 10 && door->x == 29 && door->y == 8 && plate->x == 27 && plate->y == 10);
    CHECK(door->prop("id") == "door2");
    CHECK(sw->prop("target") == "door2");
    CHECK(plate->prop("target") == "bridge1");
    // What was pasted is the region, to be dragged into place.
    CHECK(regionIs(ed, 24, 2, 8, 9));
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(before));
    ed.redo();
    CHECK(e.level().objects.size() == before.objects.size() + 3);

    // By the keys, with the Select tool's key: at the mouse.
    const auto [tx, ty] = tileUnder(e, 100, 100);
    e.sys.key('s');
    e.sys.drag(100, 100, 100 + kZoomedTile, 100 + kZoomedTile);
    e.sys.key('c', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.tool() == Editor::Tool::kSelect && regionIs(ed, tx, ty, 2, 2));
    CHECK(ed.clipboard().width == 2 && ed.clipboard().height == 2);
    const Level copied = e.level();
    e.sys.mouse(EventType::kMouseMove, 100 + 4 * kZoomedTile, 100);
    e.sys.key('v', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(regionIs(ed, tx + 4, ty, 2, 2));
    for (int p = 0; p < kPlanes; ++p)
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 2; ++x)
                CHECK(e.level().tile(Plane(p), tx + 4 + x, ty + y) == copied.tile(Plane(p), tx + x, ty + y));
    // Esc drops the region; the clipboard stays.
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    CHECK(!ed.region() && ed.clipboard().width == 2);

    // A paste dragged off where it landed leaves the tiles and the object there as they were before it, and takes
    // only what was pasted; dragged on again, it gives back the tiles it lay over on the way.
    ed.setBrush(tile::kCrystal);
    ed.paint(tx, ty + 3);
    ed.paint(tx + 1, ty + 4);
    ed.setLayer(Editor::Layer::kObjects);
    const int points = ed.placeObject("points", tx + 1, ty + 3);
    CHECK(points >= 0);
    ed.setLayer(Editor::Layer::kFront);
    ed.setBrush(tile::kStone);
    ed.paint(tx + 5, ty + 3);
    const Level under = e.level();
    CHECK(ed.step());
    ed.selectRegion(tx, ty, tx + 1, ty + 1);
    CHECK(ed.copy());
    e.sys.mouse(EventType::kMouseMove, 100, 100 + 3 * kZoomedTile);
    e.sys.key('v', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(regionIs(ed, tx, ty + 3, 2, 2) &&
          e.level().tile(kFrontPlane, tx, ty + 3) == copied.tile(kFrontPlane, tx, ty));
    const size_t pastedObjects = e.level().objects.size();
    e.sys.drag(100, 100 + 3 * kZoomedTile, 100 + 4 * kZoomedTile, 100 + 3 * kZoomedTile);
    CHECK(ed.step());
    CHECK(regionIs(ed, tx + 4, ty + 3, 2, 2));
    CHECK(e.level().tile(kFrontPlane, tx, ty + 3) == tile::kCrystal);
    CHECK(e.level().tile(kFrontPlane, tx + 1, ty + 4) == tile::kCrystal);
    CHECK(e.level().objects.size() == pastedObjects && points >= 0 && e.level().objects[size_t(points)].x == tx + 1 &&
          e.level().objects[size_t(points)].y == ty + 3);
    CHECK(e.level().tile(kFrontPlane, tx + 5, ty + 3) == copied.tile(kFrontPlane, tx + 1, ty));
    e.sys.drag(100 + 4 * kZoomedTile, 100 + 3 * kZoomedTile, 100 + 8 * kZoomedTile, 100 + 3 * kZoomedTile);
    CHECK(ed.step());
    CHECK(regionIs(ed, tx + 8, ty + 3, 2, 2));
    CHECK(e.level().tile(kFrontPlane, tx + 5, ty + 3) == tile::kStone);
    for (int p = 0; p < kPlanes; ++p)
        for (int y = ty + 3; y < ty + 5; ++y)
            for (int x = tx; x < tx + 8; ++x)
                CHECK(e.level().tile(Plane(p), x, y) == under.tile(Plane(p), x, y));
    // Each a step: the two drags and the paste undone, it's as it was.
    ed.undo();
    ed.undo();
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(under));
}

// A region dragged with the mouse, moved by another drag inside it, deleted and cut: each one step to undo. A drag
// held into a trial of the level is over once it's back.
void testMoveCutDelete(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const auto [tx, ty] = tileUnder(e, 100, 100);
    ed.setLayer(Editor::Layer::kBack);
    ed.setBrush(tile::kStars);
    ed.paint(tx + 2, ty);
    ed.setLayer(Editor::Layer::kFront);
    ed.setBrush(tile::kBrick);
    ed.paint(tx + 1, ty + 1);
    const int walker = ed.placeObject("walker", tx + 3, ty + 2);
    CHECK(walker >= 0);
    if (walker < 0)
        return;
    // The tile clicked on each, of the level's, 32 pixels of the screen.
    const auto px = [](int i) { return 100 + i * kZoomedTile; };
    // The Select button, from the Objects layer: the front plane's tool.
    ed.setLayer(Editor::Layer::kObjects);
    CHECK(ed.step());
    e.sys.click(kSelectButtonX, kToolbarY);
    e.sys.drag(px(0), px(0), px(3), px(2));
    CHECK(ed.step());
    CHECK(ed.layer() == Editor::Layer::kFront && ed.tool() == Editor::Tool::kSelect);
    CHECK(regionIs(ed, tx, ty, 4, 3));
    // Dragged from inside it: its tiles as a block, empty ones too, and its object, leaving empty tiles behind.
    const Level before = e.level();
    const size_t steps = ed.history().undoSteps();
    e.sys.drag(px(1), px(1), px(4), px(2));
    CHECK(ed.step());
    CHECK(ed.history().undoSteps() == steps + 1);
    CHECK(regionIs(ed, tx + 3, ty + 1, 4, 3));
    CHECK(e.level().tile(kFrontPlane, tx + 4, ty + 2) == tile::kBrick);
    CHECK(e.level().tile(kBackPlane, tx + 5, ty + 1) == tile::kStars);
    CHECK(e.level().tile(kFrontPlane, tx + 1, ty + 1) == 0 && e.level().tile(kBackPlane, tx + 2, ty) == 0);
    CHECK(e.level().objects[size_t(walker)].x == tx + 6 && e.level().objects[size_t(walker)].y == ty + 3);
    CHECK(ed.status() == "Moved by 3, 1 tiles");
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(before));
    ed.redo();
    const Level moved = e.level();
    // Undone, the region's dropped: marked again where it was moved to.
    ed.selectRegion(tx + 3, ty + 1, tx + 6, ty + 3);
    // Delete clears both planes and takes its objects.
    e.sys.key(key::kDelete);
    CHECK(ed.step());
    CHECK(ed.history().undoSteps() == steps + 2);
    CHECK(e.level().tile(kFrontPlane, tx + 4, ty + 2) == 0 && e.level().tile(kBackPlane, tx + 5, ty + 1) == 0);
    CHECK(e.count("walker") == 0);
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(moved));
    // Cut: the same, with what it took on the clipboard.
    ed.selectRegion(tx + 3, ty + 1, tx + 6, ty + 3);
    e.sys.key('x', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.history().undoSteps() == steps + 2);
    CHECK(ed.status() == "Cut 4 x 3 tiles and 1 object");
    CHECK(e.count("walker") == 0 && e.level().tile(kFrontPlane, tx + 4, ty + 2) == 0);
    CHECK(ed.clipboard().tile(kFrontPlane, 1, 1) == tile::kBrick && ed.clipboard().objects.size() == 1);
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(moved));
    // The right button drops the region.
    ed.selectRegion(tx, ty, tx + 1, ty + 1);
    e.sys.click(px(8), px(0), MouseButton::kRight);
    CHECK(ed.step());
    CHECK(!ed.region() && writeLevel(e.level()) == writeLevel(moved));

    // Tried with the button held in the region, and let go in the trial: back, the drag is over, and a region marked
    // next moves nothing.
    ed.selectRegion(tx + 3, ty + 1, tx + 6, ty + 3);
    e.sys.mouse(EventType::kMouseMove, px(4), px(2));
    e.sys.mouse(EventType::kMouseDown, px(4), px(2));
    e.sys.key(key::kF1 + 4);
    CHECK(ed.step());
    CHECK(ed.testing());
    e.sys.mouse(EventType::kMouseUp, px(4), px(2));
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    CHECK(!ed.testing());
    e.sys.drag(px(4), px(5), px(5), px(6));
    CHECK(ed.step());
    CHECK(regionIs(ed, tx + 4, ty + 5, 2, 2));
    CHECK(writeLevel(e.level()) == writeLevel(moved));
}

// The clipboard kept when another level is opened, or made: a room carried from one to another, named afresh there.
void testClipboardAcrossLevels(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    buildSetPiece(ed);
    ed.selectRegion(3, 3, 10, 11);
    CHECK(ed.copy());
    CHECK(ed.save());
    CHECK(ed.newLevel("level2", LevelKind::kLevel));
    CHECK(ed.file() == "level2.lvl" && !ed.region());
    CHECK(ed.clipboard().objects.size() == 3);
    const Level before = e.level();
    CHECK(ed.paste(20, 5));
    CHECK(e.level().tile(kBackPlane, 21, 6) == tile::kStars && e.level().tile(kFrontPlane, 21, 10) == tile::kBrick);
    const std::vector<LevelObject> pasted = addedObjects(before, e.level());
    const LevelObject *sw = firstOf(pasted, "switch");
    const LevelObject *door = firstOf(pasted, "door");
    CHECK(sw && door && door->prop("id") == "door1" && sw->prop("target") == "door1");
    CHECK(ed.save());
    // Back to the first, opened afresh: the same clipboard, to paste there too.
    CHECK(ed.openLevel("level1.lvl"));
    CHECK(ed.clipboard().objects.size() == 3 && ed.clipboard().width == 8);
    CHECK(ed.paste(24, 2));
    Level saved;
    CHECK(!loadLevel(e.target.path / kLevelsFolder / "level2.lvl", saved));
    CHECK(firstOf(saved.objects, "door") && firstOf(saved.objects, "door")->prop("id") == "door1");

    // A switch pasted without the door it works keeps its link, and the door pasted with it doesn't take that
    // name, though the other level has nothing by it: the link isn't quietly to the copy.
    Editing kept(tmp / "kept");
    Editor &ke = kept.ed();
    ke.setLayer(Editor::Layer::kObjects);
    const int left = ke.placeObject("door", 10, 9);
    const int right = ke.placeObject("door", 14, 9);
    const int lever = ke.placeObject("switch", 12, 11);
    CHECK(left >= 0 && right >= 0 && lever >= 0);
    if (left < 0 || right < 0 || lever < 0)
        return;
    const std::string outside = kept.level().objects[size_t(left)].prop("id");
    CHECK(!outside.empty());
    ke.setProp(lever, "target", outside);
    ke.chooseObject(right);
    ke.chooseObject(lever, true);
    CHECK(ke.copy() && ke.save());
    CHECK(ke.newLevel("level2", LevelKind::kLevel));
    const Level bare = kept.level();
    CHECK(ke.paste(5, 5));
    const std::vector<LevelObject> copies = addedObjects(bare, kept.level());
    const LevelObject *copiedDoor = firstOf(copies, "door");
    const LevelObject *copiedSwitch = firstOf(copies, "switch");
    CHECK(copiedDoor && copiedSwitch && copiedSwitch->prop("target") == outside);
    CHECK(copiedDoor && !copiedDoor->prop("id").empty() && copiedDoor->prop("id") != outside);
}

// Pasted past the level's edge, what's outside is left out and said; all outside, it's refused. A second start,
// and a map's objects in a level, are left out too.
void testPasteAtEdge(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    buildSetPiece(ed);
    ed.selectRegion(3, 3, 10, 11);
    CHECK(ed.copy());
    // Over the right edge of the 40 x 15 level: 4 of the 8 columns, and the door past it.
    Level before = e.level();
    CHECK(ed.paste(36, 4));
    CHECK(ed.status() == "Pasted 4 x 9 tiles and 2 objects: the rest was past the level's edge");
    CHECK(regionIs(ed, 36, 4, 4, 9));
    CHECK(e.level().tile(kBackPlane, 37, 5) == tile::kStars);
    CHECK(e.level().width == 40);
    const std::vector<LevelObject> pasted = addedObjects(before, e.level());
    CHECK(pasted.size() == 2 && !firstOf(pasted, "door"));
    // Over the top and the left: the clipboard's last columns and rows.
    before = e.level();
    CHECK(ed.paste(-2, -1));
    CHECK(ed.status() == "Pasted 6 x 8 tiles and 3 objects: the rest was past the level's edge");
    CHECK(regionIs(ed, 0, 0, 6, 8));
    CHECK(e.level().tile(kBackPlane, 2, 0) == tile::kStars);
    // All of it outside: nothing changed, and said.
    before = e.level();
    CHECK(!ed.paste(40, 0));
    CHECK(!ed.paste(-8, 3));
    CHECK(ed.status() == "Nothing pasted: it would all be past the level's edge");
    CHECK(writeLevel(e.level()) == writeLevel(before));

    // Objects alone: the start among them is left out, as the level has one.
    ed.setLayer(Editor::Layer::kObjects);
    ed.chooseObject(0);
    const int walker = ed.placeObject("walker", 12, 11);
    ed.chooseObject(walker, true);
    CHECK(e.level().objects[0].type == "start" && ed.chosen().size() == 2);
    CHECK(ed.copy() && !ed.clipboardTiles());
    before = e.level();
    CHECK(ed.paste(14, 5));
    CHECK(ed.status() == "Pasted 1 object; left out: a second Player Start");
    CHECK(e.count("start") == 1 && e.count("walker") == 2);
    CHECK(ed.chosen() == std::vector<int>{int(before.objects.size())});
    // A map's entrance doesn't go in a level.
    CHECK(ed.save());
    CHECK(ed.newLevel("map2", LevelKind::kMap));
    const int entrance = ed.placeObject("entrance", 10, 10);
    ed.chooseObject(entrance);
    CHECK(ed.copy());
    CHECK(ed.save());
    CHECK(ed.openLevel("level1.lvl"));
    before = e.level();
    CHECK(!ed.paste(14, 5));
    CHECK(ed.status() == "Nothing pasted; left out: objects that go on maps");
    CHECK(writeLevel(e.level()) == writeLevel(before));
}

// On the Objects layer: Shift+click chooses several, Shift and a drag boxes them; moved, set, linked and deleted
// all together, each one step to undo; copied and pasted as objects alone.
void testChooseObjects(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const auto [tx, ty] = tileUnder(e, 100, 100);
    const auto px = [](int i) { return 100 + i * kZoomedTile; };
    ed.setLayer(Editor::Layer::kObjects);
    const std::vector<int> walkers = {ed.placeObject("walker", tx, ty), ed.placeObject("walker", tx + 2, ty),
                                      ed.placeObject("walker", tx + 4, ty)};
    const int points = ed.placeObject("points", tx + 6, ty);
    CHECK(ed.step());
    e.sys.click(px(0), px(0));
    CHECK(ed.step());
    CHECK(ed.chosen() == std::vector<int>{walkers[0]} && ed.selected() == walkers[0]);
    e.sys.click(px(2), px(0), MouseButton::kLeft, keymod::kShift);
    e.sys.click(px(4), px(0), MouseButton::kLeft, keymod::kShift);
    CHECK(ed.step());
    CHECK(ed.chosen() == walkers && ed.selected() == -1);
    e.sys.click(px(2), px(0), MouseButton::kLeft, keymod::kShift);
    CHECK(ed.step());
    CHECK((ed.chosen() == std::vector<int>{walkers[0], walkers[2]}));
    // A box from where there's no object adds those whose tile is in it.
    e.sys.drag(px(-1), px(-1), px(7), px(1), keymod::kShift);
    CHECK(ed.step());
    CHECK((ed.chosen() == std::vector<int>{walkers[0], walkers[1], walkers[2], points}));
    CHECK(e.count("walker") == 3 && e.count("points") == 1); // nothing placed by the box

    // A property they all take, set on all at once.
    const Level before = e.level();
    ed.setChosenProp("skill", "hard");
    for (const int i : ed.chosen())
        CHECK(e.level().objects[size_t(i)].prop("skill") == "hard");
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(before));
    // In the panel, the rows the walkers share; their Facing clicked, set on each, and mixed set alike.
    for (size_t i = 0; i < walkers.size(); ++i)
        ed.chooseObject(walkers[i], i > 0);
    const auto inLevel = std::count_if(objectSpecs().begin(), objectSpecs().end(), [&](const ObjectSpec &spec) {
        // A game's enemy is placed by its type, from buttons of their own.
        return spec.where != Where::kMap && spec.type != std::string_view("enemy") &&
               objectOffered(spec.type, ed.project());
    });
    // Below the level's object types, 9 a row of 25 pixels: the heading, then the first row.
    const int firstRowY = 69 + int((inLevel + 8) / 9) * 25 + 5;
    CHECK(ed.step());
    e.sys.click(kPanelRowX, firstRowY);
    CHECK(ed.step());
    for (const int i : walkers)
        CHECK(objectProp(e.level().objects[size_t(i)], "dir") == "right");
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(before));
    for (size_t i = 0; i < walkers.size(); ++i)
        ed.chooseObject(walkers[i], i > 0);
    ed.setProp(walkers[1], "dir", "right");
    CHECK(ed.step());
    e.sys.click(kPanelRowX, firstRowY); // Mixed: the first choice for all
    CHECK(ed.step());
    for (const int i : walkers)
        CHECK(objectProp(e.level().objects[size_t(i)], "dir") == "left");
    ed.undo();

    // Dragged together by one of them.
    const Level placed = e.level();
    for (size_t i = 0; i < walkers.size(); ++i)
        ed.chooseObject(walkers[i], i > 0);
    e.sys.drag(px(2), px(0), px(3), px(-2));
    CHECK(ed.step());
    for (const int i : walkers) {
        CHECK(e.level().objects[size_t(i)].x == placed.objects[size_t(i)].x + 1);
        CHECK(e.level().objects[size_t(i)].y == placed.objects[size_t(i)].y - 2);
    }
    CHECK(e.level().objects[size_t(points)] == placed.objects[size_t(points)]);
    CHECK(ed.chosen() == walkers);
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(placed));
    // One of them clicked, not dragged: that one alone.
    for (size_t i = 0; i < walkers.size(); ++i)
        ed.chooseObject(walkers[i], i > 0);
    e.sys.click(px(2), px(0));
    CHECK(ed.step());
    CHECK(ed.chosen() == std::vector<int>{walkers[1]});

    // Copied as objects alone, pasted: the copies chosen, no tile changed.
    for (size_t i = 0; i < walkers.size(); ++i)
        ed.chooseObject(walkers[i], i > 0);
    CHECK(ed.copy() && !ed.clipboardTiles() && ed.clipboard().objects.size() == 3);
    CHECK(ed.clipboard().width == 5 && ed.clipboard().height == 1);
    CHECK(ed.paste(tx, ty - 3));
    CHECK(e.count("walker") == 6 && e.level().planes == placed.planes);
    CHECK((ed.chosen() == std::vector<int>{int(placed.objects.size()), int(placed.objects.size()) + 1,
                                           int(placed.objects.size()) + 2}));
    // Deleted together by Delete; one undo brings them all back.
    e.sys.key(key::kDelete);
    CHECK(ed.step());
    CHECK(e.count("walker") == 3 && ed.chosen().empty());
    ed.undo();
    CHECK(e.count("walker") == 6);
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(placed));

    // Two switches linked to one door at once: the Target row, then the door clicked.
    const int door = ed.placeObject("door", tx + 9, ty);
    const int sw0 = ed.placeObject("switch", tx + 7, ty - 3);
    const int sw1 = ed.placeObject("switch", tx + 8, ty - 3);
    ed.setProp(door, "id", "");
    const Level unlinked = e.level();
    ed.chooseObject(sw0);
    ed.chooseObject(sw1, true);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, firstRowY); // Target
    e.sys.click(px(9), px(0));
    CHECK(ed.step());
    CHECK(e.level().objects[size_t(door)].prop("id") == "door1");
    CHECK(e.level().objects[size_t(sw0)].prop("target") == "door1");
    CHECK(e.level().objects[size_t(sw1)].prop("target") == "door1");
    ed.undo();
    CHECK(writeLevel(e.level()) == writeLevel(unlinked));
}

// What the history keeps, in bytes, once a frame has taken the change under way.
size_t keptBytes(Editing &e) {
    CHECK(e.ed().step());
    return e.ed().history().bytes();
}

// The steps there are to undo, once a frame has taken the change under way.
size_t stepsKept(Editing &e) {
    CHECK(e.ed().step());
    return e.ed().history().undoSteps();
}

// A tile's settings shown in the panel, by a right click in the palette: 10 tiles a row of 17 pixels from (465, 24).
void showTile(Editing &e, int t) {
    CHECK(e.ed().step());
    e.sys.click(465 + (t % 10) * 17 + 8, 24 + (t / 10) * 17 + 8, MouseButton::kRight);
    CHECK(e.ed().step());
}

// Each kind of change one step, undone and redone, keeping only what it changed: a fill over a plane of the largest
// level a few runs of tiles, an object placed among many that object alone.
void testUndoSteps(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const std::string opened = writeLevel(e.level());
    CHECK(keptBytes(e) == 0);
    // Made as large as a level can be: its planes in full, as they were and as they are.
    ed.resizeLevel(kMaxLevelSize, kMaxLevelSize, 0, 0);
    const size_t tileBytes = size_t(kMaxLevelSize) * size_t(kMaxLevelSize) * kPlanes * sizeof(uint16_t);
    const size_t resized = keptBytes(e);
    CHECK(resized > tileBytes && resized < tileBytes + 64 * 1024);
    const std::string large = writeLevel(e.level());
    ed.undo();
    CHECK(writeLevel(e.level()) == opened);
    ed.redo();
    CHECK(writeLevel(e.level()) == large);

    // The back plane filled, the new game's few tiles there aside: a thousandth of its tiles kept, or less.
    ed.setLayer(Editor::Layer::kBack);
    ed.setBrush(tile::kStars);
    ed.fill(kMaxLevelSize - 1, kMaxLevelSize - 1);
    const size_t filled = keptBytes(e) - resized;
    CHECK(e.level().tile(kBackPlane, 0, kMaxLevelSize - 1) == tile::kStars);
    CHECK(e.level().tile(kBackPlane, kMaxLevelSize - 1, 0) == tile::kStars);
    CHECK(filled > 0 && filled * 1000 < tileBytes);
    CHECK(ed.history().undoSteps() == 2);
    ed.undo();
    CHECK(writeLevel(e.level()) == large);
    ed.redo();
    CHECK(e.level().tile(kBackPlane, kMaxLevelSize / 2, kMaxLevelSize / 2) == tile::kStars);
    // Filled again with a brush of two tiles, dragged across the palette: every tile unlike the next, kept as the
    // planes in full, which take less room than so many runs.
    e.sys.drag(465 + 2 * 17 + 8, 24 + 17 + 8, 465 + 3 * 17 + 8, 24 + 17 + 8);
    const size_t stars = keptBytes(e);
    ed.fill(0, kMaxLevelSize - 1);
    const size_t patterned = keptBytes(e) - stars;
    const auto bottomLeft = [&](int x) { return e.level().tile(kBackPlane, x, kMaxLevelSize - 1); };
    CHECK(bottomLeft(0) != tile::kStars && bottomLeft(1) != tile::kStars && bottomLeft(0) != bottomLeft(1));
    CHECK(patterned > tileBytes && patterned < 2 * tileBytes + 64 * 1024);
    ed.undo();
    CHECK(bottomLeft(0) == tile::kStars && bottomLeft(1) == tile::kStars);
    ed.redo();
    CHECK(bottomLeft(0) != tile::kStars && bottomLeft(0) != bottomLeft(1));

    // An object placed among many: that one kept, not the others.
    ed.setLayer(Editor::Layer::kObjects);
    for (int i = 0; i < 300; ++i)
        CHECK(ed.placeObject("points", 100 + i, 100) >= 0);
    const size_t many = keptBytes(e);
    const size_t objectBytes = e.level().objects.size() * sizeof(LevelObject);
    const int walker = ed.placeObject("walker", 50, 50);
    CHECK(walker >= 0);
    const size_t placed = keptBytes(e) - many;
    CHECK(placed > 0 && placed * 8 < objectBytes);
    const std::string withWalker = writeLevel(e.level());
    ed.undo();
    CHECK(e.count("walker") == 0 && e.count("points") == 300);
    ed.redo();
    CHECK(writeLevel(e.level()) == withWalker);
    // A tile drawn keeps no objects.
    ed.setLayer(Editor::Layer::kFront);
    ed.setBrush(tile::kBrick);
    const size_t before = keptBytes(e);
    ed.paint(60, 60);
    const size_t painted = keptBytes(e) - before;
    CHECK(painted > 0 && painted < placed);

    // Made smaller, past its exit and its objects: undone, they're all back where they were.
    ed.resizeLevel(10, 10, 0, 0);
    CHECK(e.level().width == 10 && e.count("exit") == 0 && e.count("walker") == 0);
    ed.undo();
    CHECK(e.level().width == kMaxLevelSize && e.count("exit") == 1 && e.count("walker") == 1);
    CHECK(e.level().tile(kFrontPlane, 60, 60) == tile::kBrick);
    ed.redo();
    CHECK(e.level().width == 10 && e.count("exit") == 0);
    ed.undo();

    // The level's own settings, from its panel: Wins Game.
    CHECK(ed.step());
    e.sys.click(kLevelButtonX, kToolbarY);
    CHECK(ed.step());
    const bool final = e.level().final;
    e.sys.click(kPanelRowX, 177);
    CHECK(ed.step());
    CHECK(e.level().final != final);
    ed.undo();
    CHECK(e.level().final == final && e.level().width == kMaxLevelSize);
    ed.redo();
    CHECK(e.level().final != final);
    e.sys.click(kLevelButtonX, kToolbarY); // the palette again

    // A tile's setting, and a value of game.ini's: each a step, undone and redone.
    const int t = tile::kCrystal;
    const bool front = ed.tiles().info[size_t(t)].front;
    showTile(e, t);
    e.sys.click(kPanelRowX, 223); // In Front
    CHECK(ed.step());
    CHECK(ed.tiles().info[size_t(t)].front != front);
    ed.undo();
    CHECK(ed.tiles().info[size_t(t)].front == front && e.level().final != final);
    ed.redo();
    CHECK(ed.tiles().info[size_t(t)].front != front);
    e.sys.click(kGameButtonX, kToolbarY);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, 75); // Lives
    e.sys.key(key::kBackspace);
    e.sys.type("7");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.project().lives == 7);
    ed.undo();
    CHECK(ed.project().lives == 3 && ed.tiles().info[size_t(t)].front != front);
    ed.redo();
    CHECK(ed.project().lives == 7);
}

// Undone and redone, what's changed is marked so, or not when it's back as saved; saved, what's there is written.
void testUndoDirty(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const auto onlyDirty = [&](Part part) {
        return ed.dirty(part) && ed.dirty(Part::kLevel) + ed.dirty(Part::kTiles) + ed.dirty(Part::kGame) == 1;
    };
    // The level.
    ed.setBrush(tile::kBrick);
    ed.paint(5, 5);
    CHECK(onlyDirty(Part::kLevel));
    CHECK(ed.save());
    CHECK(!ed.dirty());
    ed.undo(); // as it was opened, not as it was saved
    CHECK(onlyDirty(Part::kLevel));
    ed.redo(); // as it was saved
    CHECK(!ed.dirty());
    ed.undo();
    CHECK(ed.save());
    Level saved;
    CHECK(!loadLevel(e.target.path / kLevelsFolder / "level1.lvl", saved));
    CHECK(saved.tile(kFrontPlane, 5, 5) == 0);
    ed.redo();
    CHECK(onlyDirty(Part::kLevel));
    CHECK(ed.save());

    // A tile's setting: undo takes it back, not the brick drawn before it.
    const int t = tile::kCrystal;
    const bool front = ed.tiles().info[size_t(t)].front;
    showTile(e, t);
    e.sys.click(kPanelRowX, 223); // In Front
    CHECK(ed.step());
    CHECK(onlyDirty(Part::kTiles));
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.tiles().info[size_t(t)].front == front && e.level().tile(kFrontPlane, 5, 5) == tile::kBrick);
    CHECK(!ed.dirty());
    e.sys.key('y', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(onlyDirty(Part::kTiles));
    CHECK(ed.save());
    CHECK(!ed.dirty());
    Art fresh;
    CHECK(fresh.load(e.target.path).empty());
    CHECK(fresh.tiles().info[size_t(t)].front != front);
    ed.undo();
    CHECK(onlyDirty(Part::kTiles));
    CHECK(ed.save());
    CHECK(fresh.load(e.target.path).empty());
    CHECK(fresh.tiles().info == builtinTiles().info);

    // A value of game.ini's: Editor Shown.
    e.sys.click(kGameButtonX, kToolbarY);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, 163);
    CHECK(ed.step());
    CHECK(!ed.project().editor && onlyDirty(Part::kGame));
    ed.undo();
    CHECK(ed.project().editor && !ed.dirty());
    ed.redo();
    CHECK(onlyDirty(Part::kGame));
    CHECK(ed.save());
    Project project;
    CHECK(!loadProject(e.target.path, project));
    CHECK(!project.editor);
    ed.undo();
    CHECK(onlyDirty(Part::kGame));
    CHECK(ed.save());
    CHECK(!loadProject(e.target.path, project));
    CHECK(project.editor);
}

// Past the most steps, or the most bytes, the oldest steps go; the newest stays.
void testUndoCap(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const size_t most = EditHistory::kMaxSteps;
    ed.setBrush(tile::kCrate);
    ed.paint(1, 1);
    for (size_t i = 0; i < most + 5; ++i) {
        ed.setBrush(i % 2 == 0 ? tile::kBrick : tile::kStone);
        ed.paint(1, 1);
    }
    CHECK(stepsKept(e) == most);
    // game.ini, which the steps let go didn't change, is still as saved: changed and undone, it's not to be saved.
    e.sys.click(kGameButtonX, kToolbarY);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, 163); // Editor Shown
    CHECK(stepsKept(e) == most);
    CHECK(ed.dirty(Part::kGame));
    ed.undo();
    CHECK(!ed.dirty(Part::kGame) && ed.project().editor);
    for (size_t i = 1; i < most; ++i)
        ed.undo();
    CHECK(ed.history().undoSteps() == 0 && ed.history().redoSteps() == most);
    // As the seventh step left it: the crate, then six more.
    CHECK(e.level().tile(kFrontPlane, 1, 1) == tile::kStone);
    ed.undo();
    CHECK(ed.status() == "Nothing to undo");

    // Each step the largest level's planes in full, twice: a few kept, the bytes within the most.
    Editing big(tmp / "big");
    Editor &large = big.ed();
    large.resizeLevel(kMaxLevelSize, kMaxLevelSize, 0, 0);
    for (int i = 0; i < 7; ++i)
        large.resizeLevel(kMaxLevelSize - 1 + i % 2, kMaxLevelSize, 0, 0);
    const size_t kept = stepsKept(big);
    CHECK(kept >= 3 && kept < 8);
    CHECK(large.history().bytes() <= EditHistory::kMaxBytes);
    for (size_t i = 0; i < kept; ++i)
        large.undo();
    CHECK(large.history().undoSteps() == 0);
    CHECK(big.level().width >= kMaxLevelSize - 1);
}

// A new level is a history of its own: nothing to undo at first, and back to the level as made. The tiles' settings
// not saved stay, to be saved with it.
void testUndoNewLevel(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    ed.setBrush(tile::kBrick);
    ed.paint(1, 1);
    CHECK(ed.save());
    const int t = tile::kCrystal;
    const bool front = ed.tiles().info[size_t(t)].front;
    showTile(e, t);
    e.sys.click(kPanelRowX, 223); // In Front
    CHECK(ed.step());
    CHECK(ed.newLevel("level2", LevelKind::kLevel));
    const std::string made = writeLevel(e.level());
    CHECK(ed.history().undoSteps() == 0 && ed.history().redoSteps() == 0);
    ed.undo();
    CHECK(ed.status() == "Nothing to undo" && writeLevel(e.level()) == made);
    CHECK(ed.tiles().info[size_t(t)].front != front && ed.dirty(Part::kTiles) && !ed.dirty(Part::kLevel));
    ed.paint(2, 2);
    ed.fill(10, 3);
    ed.undo();
    ed.undo();
    CHECK(writeLevel(e.level()) == made && !ed.dirty(Part::kLevel));
    CHECK(ed.save());
    Art fresh;
    CHECK(fresh.load(e.target.path).empty());
    CHECK(fresh.tiles().info[size_t(t)].front != front);
}

// The new settings each from their panel: a tile's kind among them all, the level's par, and game.ini's difficulty,
// bonus and title pages, saved.
void testNewSettings(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const int t = tile::kCrystal;
    const auto setRow = [&](int rowY, const std::string &text) {
        e.sys.click(kPanelRowX, rowY);
        for (int i = 0; i < 6; ++i)
            e.sys.key(key::kBackspace);
        e.sys.type(text);
        e.sys.key(key::kReturn);
        CHECK(ed.step());
    };
    const auto click = [&](int y, MouseButton button = MouseButton::kLeft) {
        e.sys.click(kPanelRowX, y, button);
        CHECK(ed.step());
    };
    CHECK(ed.step());
    e.sys.click(465 + (t % 10) * 17 + 8, 24 + (t / 10) * 17 + 8, MouseButton::kRight);
    CHECK(ed.step());
    const int kindY = 212;
    for (int i = 0; i < 6; ++i)
        click(kindY);
    click(kindY, MouseButton::kRight);
    CHECK(ed.tiles().info[size_t(t)].kind == TileKind::kConveyorRight);

    e.sys.click(kLevelButtonX, kToolbarY);
    CHECK(ed.step());
    setRow(188, "75"); // Par
    CHECK(e.level().par == 75);

    e.sys.click(kGameButtonX, kToolbarY);
    CHECK(ed.step());
    const int settingsY = 178;
    const int firstY = 186;
    click(settingsY);
    click(settingsY); // Easy
    setRow(firstY, "4");
    for (int i = 0; i < 3; ++i)
        click(settingsY); // Bonuses
    setRow(firstY, "20");
    click(settingsY); // Title
    setRow(firstY, "45");
    click(firstY + 11); // Cheats Allowed, No
    CHECK(!ed.sounds().speaker());
    click(firstY + 22);                      // Sound Effects, PC Speaker
    click(firstY + 22);                      // Sound Card Only
    click(firstY + 22, MouseButton::kRight); // and back
    // The level tried plays the game's choice.
    e.sys.key(key::kF1 + 4); // F5
    CHECK(ed.step() && ed.testing() && ed.sounds().speaker());
    e.sys.key(key::kEscape);
    CHECK(ed.step() && !ed.testing());
    for (int i = 0; i < 11; ++i)
        click(
            settingsY); // Camera, Enemies, Abilities, Episodes, Health, Weapons, Boosts, Items, Objects, Player, Tiles
    setRow(firstY, "30");
    CHECK(ed.save());
    Project project;
    CHECK(!loadProject(e.target.path, project));
    CHECK(project.skills[kEasy].extraLives == 4 && project.skills[kNormal] == SkillTuning{});
    CHECK(project.timeBonus == 20 && project.tuning.conveyor == 30 && project.demoWait == 45 && !project.cheats);
    CHECK(project.speaker && project.soundChoice);
    Level saved;
    CHECK(!loadLevel(e.target.path / kLevelsFolder / "level1.lvl", saved));
    CHECK(saved.par == 75);
    Art fresh;
    CHECK(fresh.load(e.target.path).empty());
    CHECK(fresh.tiles().info[size_t(t)].kind == TileKind::kConveyorRight);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.editor",
           {
               {"opens", [](const std::filesystem::path &tmp) { testOpens(tmp); }},
               {"tiles", [](const std::filesystem::path &tmp) { testTiles(tmp); }},
               {"objects", [](const std::filesystem::path &tmp) { testObjects(tmp); }},
               {"resize and save", [](const std::filesystem::path &tmp) { testResizeAndSave(tmp); }},
               {"playtest", [](const std::filesystem::path &tmp) { testPlaytest(tmp); }},
               {"try abilities", [](const std::filesystem::path &tmp) { testTryAbilities(tmp); }},
               {"leave", [](const std::filesystem::path &tmp) { testLeave(tmp); }},
               {"quick drag", [](const std::filesystem::path &tmp) { testQuickDrag(tmp); }},
               {"undo in a drag", [](const std::filesystem::path &tmp) { testUndoInDrag(tmp); }},
               {"tile settings", [](const std::filesystem::path &tmp) { testTileSettings(tmp); }},
               {"pickers", [](const std::filesystem::path &tmp) { testPickers(tmp); }},
               {"backdrop layers", [](const std::filesystem::path &tmp) { testBackdropLayers(tmp); }},
               {"keeps unused", [](const std::filesystem::path &tmp) { testKeepsUnused(tmp); }},
               {"jump allowances", [](const std::filesystem::path &tmp) { testJumpAllowances(tmp); }},
               {"view settings", [](const std::filesystem::path &tmp) { testViewSettings(tmp); }},
               {"enemy tile settings", [](const std::filesystem::path &tmp) { testEnemyTileSettings(tmp); }},
               {"new settings", [](const std::filesystem::path &tmp) { testNewSettings(tmp); }},
               {"check panel", [](const std::filesystem::path &tmp) { testCheckPanel(tmp); }},
               {"copy and paste", [](const std::filesystem::path &tmp) { testCopyPaste(tmp); }},
               {"stamps", [](const std::filesystem::path &tmp) { testStamps(tmp); }},
               {"stamp files", [](const std::filesystem::path &tmp) { testStampFiles(tmp); }},
               {"move, cut and delete", [](const std::filesystem::path &tmp) { testMoveCutDelete(tmp); }},
               {"clipboard across levels", [](const std::filesystem::path &tmp) { testClipboardAcrossLevels(tmp); }},
               {"paste at the edge", [](const std::filesystem::path &tmp) { testPasteAtEdge(tmp); }},
               {"choose objects", [](const std::filesystem::path &tmp) { testChooseObjects(tmp); }},
               {"undo steps", [](const std::filesystem::path &tmp) { testUndoSteps(tmp); }},
               {"undo and saving", [](const std::filesystem::path &tmp) { testUndoDirty(tmp); }},
               {"undo's most", [](const std::filesystem::path &tmp) { testUndoCap(tmp); }},
               {"undo in a new level", [](const std::filesystem::path &tmp) { testUndoNewLevel(tmp); }},
           });
