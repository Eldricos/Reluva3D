// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the level editor's editing, as its mouse and
// keys do it, on a new game's first level (docs/engines/platformer/systems/editor.md).

#include "common/headless_system.h"
#include "common/stream.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "engines/platformer/sample/sample_game.h"
#include "image/image.h"

#include "tests/support/test.h"

#include <algorithm>
#include <deque>
#include <set>
#include <tuple>

using namespace reluva;
using namespace reluva::platformer;

namespace {

// The headless System, with events to give.
class QueueSystem : public HeadlessSystem {
public:
    std::deque<Event> events;
    bool pollEvent(Event &ev) override {
        if (events.empty())
            return false;
        ev = events.front();
        events.pop_front();
        return true;
    }
    void key(uint32_t k, uint16_t mods = 0) {
        Event ev;
        ev.type = EventType::kKeyDown;
        ev.key = k;
        ev.mods = mods;
        events.push_back(ev);
        ev.type = EventType::kKeyUp;
        events.push_back(ev);
    }
    void mouse(EventType type, int x, int y, MouseButton button = MouseButton::kLeft) {
        Event ev;
        ev.type = type;
        ev.mouseX = x;
        ev.mouseY = y;
        ev.button = button;
        events.push_back(ev);
    }
    void click(int x, int y, MouseButton button = MouseButton::kLeft) {
        mouse(EventType::kMouseMove, x, y);
        mouse(EventType::kMouseDown, x, y, button);
        mouse(EventType::kMouseUp, x, y, button);
    }
    void type(const std::string &text) {
        Event ev;
        ev.type = EventType::kTextInput;
        text.copy(ev.text, sizeof(ev.text) - 1);
        events.push_back(ev);
    }
};

// Where the editor's screen is clicked: a tile of the zoomed level is 32 of its pixels each way.
constexpr int kZoomedTile = 32;
// The panel's rows, at its left: the toolbar's buttons, and the rows of the Level, Game and tile panels.
constexpr int kPanelRowX = 520;
constexpr int kLevelButtonX = 395;
constexpr int kGameButtonX = 431;
constexpr int kOpenButtonX = 465;
constexpr int kCheckButtonX = 498;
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

struct Editing {
    QueueSystem sys;
    GameTarget target;
    std::unique_ptr<Editor> editor;

    // A new game; with `made`, the one an Editing before it made, opened afresh.
    explicit Editing(const std::filesystem::path &tmp, bool made = false) {
        target.path = tmp / "game";
        target.savePath = tmp / "saves";
        if (!made)
            CHECK(!writeNewGame(target.path, "Edits", true));
        editor = std::make_unique<Editor>(sys, target, nullptr);
        CHECK(!editor->open());
    }
    Editor &ed() const { return *editor; }
    const Level &level() const { return editor->level(); }
    int count(const std::string &type) const {
        return int(std::count_if(level().objects.begin(), level().objects.end(),
                                 [&](const LevelObject &o) { return o.type == type; }));
    }
};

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
    const std::string broken = text + "2=sollid\n";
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
        pictures.insert(e.level().backdrop);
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
            CHECK(plainFileName(chosen));
            levels.insert(chosen);
        }
        CHECK((levels == std::set<std::string>{"level1.lvl", "level3.lvl", "map2.lvl"}));
    }

    // Open lists the level whose name the game can't use, and says why when it's clicked.
    e.sys.click(kOpenButtonX, kToolbarY);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, 61);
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
                           [&](const std::string &p) { return p.find(text) != std::string::npos; });
    };
    CHECK(says("levels/Level 2.lvl can't be used"));
    CHECK(says("music/Forest Theme.mid can't be used"));
    CHECK(says("Sky Picture.png can't be used"));
    CHECK(!says("theme.mid can't") && !says("sky.png can't") && !says("level3.lvl can't"));
}

// Saved, what the engine doesn't know in a level and in game.ini is still there.
void testKeepsUnused(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    CHECK(!writeNewGame(dir, "Kept", true));
    std::string text;
    CHECK(readText(dir / kLevelsFolder / "level1.lvl", text));
    text.insert(text.find("[background]"), "weather=rain\n");
    CHECK(!writeText(dir / kLevelsFolder / "level1.lvl", text + "\n[notes]\nA cave goes here\n"));
    CHECK(readText(dir / kProjectFile, text));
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
    CHECK(text.find("\nweather=rain\n") < text.find("[background]"));
    CHECK(text.find("\n[notes]\nA cave goes here\n") != std::string::npos);
    CHECK(readText(dir / kProjectFile, text));
    CHECK(text.find("editor=0") != std::string::npos);
    CHECK(text.find("\n[credits]\nmusic=Someone\n") != std::string::npos);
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
               {"leave", [](const std::filesystem::path &tmp) { testLeave(tmp); }},
               {"quick drag", [](const std::filesystem::path &tmp) { testQuickDrag(tmp); }},
               {"undo in a drag", [](const std::filesystem::path &tmp) { testUndoInDrag(tmp); }},
               {"tile settings", [](const std::filesystem::path &tmp) { testTileSettings(tmp); }},
               {"pickers", [](const std::filesystem::path &tmp) { testPickers(tmp); }},
               {"keeps unused", [](const std::filesystem::path &tmp) { testKeepsUnused(tmp); }},
           });
