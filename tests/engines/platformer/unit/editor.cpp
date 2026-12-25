// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the level editor's editing, as its mouse and
// keys do it, on a new game's first level (docs/engines/platformer/systems/editor.md).

#include "common/headless_system.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/sample/sample_game.h"

#include "tests/support/test.h"

#include <algorithm>
#include <deque>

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
};

struct Editing {
    QueueSystem sys;
    GameTarget target;
    std::unique_ptr<Editor> editor;

    explicit Editing(const std::filesystem::path &tmp) {
        target.path = tmp / "game";
        target.savePath = tmp / "saves";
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
           });
