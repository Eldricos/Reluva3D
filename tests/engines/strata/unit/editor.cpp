// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's level editor driven by events, as the mouse and keys drive it:
// a drag that keys can't change under it, Escape putting it back, and the
// 3D view's picks once the map they name has changed; pasting settings,
// and lining up, replacing and finding textures; and the renderer's picks,
// which the 3D view edits by.

#include "common/config.h"
#include "common/headless_system.h"
#include "engines/strata/app/canvas.h"
#include "engines/strata/app/content.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/editor/editor.h"
#include "engines/strata/editor/project_ops.h"
#include "engines/strata/editor/shape_ops.h"
#include "engines/strata/editor/texture_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/project.h"
#include "engines/strata/render/renderer.h"
#include "engines/strata/starter/demo.h"

#include "image/image.h"
#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::strata;

namespace {

// The editor on the demo's map01, drawn after every event as a frame would be.
struct Kit {
    HeadlessSystem sys;
    Content content;
    Canvas canvas;
    Surface screen;
    std::unique_ptr<Editor> editor;

    explicit Kit(const std::filesystem::path &tmp) {
        const auto dir = tmp / "game";
        CHECK(!writeStarterProject(dir, false));
        Project p;
        CHECK(!Project::load(dir, p));
        content.load(p);
        CHECK(!canvas.init());
        screen.create(1280, 800, PixelFormat::kRGBA32);
        editor = std::make_unique<Editor>(sys, content, canvas);
        editor->open("map01");
        frame();
    }

    void frame() {
        editor->update(sys.getMillis());
        editor->draw(screen);
    }

    void send(const Event &e) {
        editor->event(e);
        frame();
    }

    void key(uint32_t k, uint16_t mods = 0) {
        Event e;
        e.type = EventType::kKeyDown;
        e.key = k;
        e.mods = mods;
        send(e);
        e.type = EventType::kKeyUp;
        send(e);
    }

    // The mouse at a point of the map, in the 2D view.
    void mouse(EventType type, Vec2 at) {
        const Vec2 s = editor->toScreen(at);
        Event e;
        e.type = type;
        e.button = MouseButton::kLeft;
        e.mouseX = int(s.x + 0.5f);
        e.mouseY = int(s.y + 0.5f);
        e.clicks = 1;
        send(e);
    }

    // The mouse at a pixel of the screen.
    void click(int x, int y) {
        Event e;
        e.button = MouseButton::kLeft;
        e.mouseX = x;
        e.mouseY = y;
        e.clicks = 1;
        e.type = EventType::kMouseMove;
        send(e);
        e.type = EventType::kMouseDown;
        send(e);
        e.type = EventType::kMouseUp;
        send(e);
    }

    bool hasVertex(Vec2 p) const {
        const auto &v = editor->level().vertices;
        return std::find(v.begin(), v.end(), p) != v.end();
    }
};

// With Only its things, the things on no other skill are neither drawn nor picked: Ctrl+A and Delete in Things mode
// take only those on the skill, a click on a hidden one takes nothing, and turned off, every thing is taken.
void testSkillFilter(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const std::vector<Thing> &things = k.editor->level().things;
    const size_t all = things.size();
    const auto onEasy = [&] {
        return size_t(std::count_if(things.begin(), things.end(),
                                    [](const Thing &t) { return (t.flags & thingflag::kEasy) != 0; }));
    };
    const size_t easy = onEasy();
    CHECK(easy > 0 && easy < all);
    k.key('4');
    k.editor->setSkill(kTrainee, true);
    CHECK(k.editor->testSkill() == kTrainee);
    k.key('a', keymod::kCtrl);
    k.key(key::kDelete);
    CHECK(things.size() == all - easy && onEasy() == 0);
    k.key('z', keymod::kCtrl);
    CHECK(things.size() == all);
    Vec2 hidden;
    bool found = false;
    for (const Thing &t : things)
        if (!(t.flags & thingflag::kEasy)) {
            hidden = t.pos;
            found = true;
        }
    CHECK(found);
    k.key(key::kEscape);
    k.mouse(EventType::kMouseMove, hidden);
    k.mouse(EventType::kMouseDown, hidden);
    k.mouse(EventType::kMouseUp, hidden);
    k.key(key::kDelete);
    CHECK(things.size() == all);
    k.editor->setSkill(kRelentless, false);
    k.key('a', keymod::kCtrl);
    k.key(key::kDelete);
    CHECK(things.empty());
    CHECK(k.editor->testSkill() == kRelentless);
}

// A vertex dragged a few units at a time, the grid off, goes with the mouse at every step, to within the map units
// of a pixel of the screen: it isn't caught by itself, under the mouse, as the vertex to snap to. The Measure tool,
// dragged across the map, changes nothing.
void testSmoothDrag(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const auto &vs = k.editor->level().vertices;
    const size_t corner = size_t(std::find(vs.begin(), vs.end(), Vec2{0, 0}) - vs.begin());
    CHECK(corner < vs.size());
    k.key('1');
    k.key('g');
    k.mouse(EventType::kMouseMove, {0, 0});
    k.mouse(EventType::kMouseDown, {0, 0});
    Vec2 last{0, 0};
    for (int step = 1; step <= 10; ++step) {
        const Vec2 at{-3.0f * float(step), -2.0f * float(step)};
        k.mouse(EventType::kMouseMove, at);
        const Vec2 now = vs[corner];
        CHECK(length(now - at) < 1.5f && now != last);
        last = now;
    }
    k.mouse(EventType::kMouseUp, {-30, -20});
    CHECK(k.hasVertex({-30, -20}) && !k.hasVertex({0, 0}));

    const std::vector<Vec2> vertices = k.editor->level().vertices;
    const bool unsaved = k.editor->unsaved();
    k.key('m');
    k.mouse(EventType::kMouseMove, {-30, -20});
    k.mouse(EventType::kMouseDown, {-30, -20});
    k.mouse(EventType::kMouseMove, {200, 100});
    k.mouse(EventType::kMouseUp, {200, 100});
    CHECK(k.editor->level().vertices == vertices && k.editor->unsaved() == unsaved);
    k.key(key::kEscape);
    k.key('z', keymod::kCtrl); // the drag is the last change: measuring made none
    CHECK(k.hasVertex({0, 0}));
}

// The Project and Prefabs popups' changes, each read back from the folder: episodes added and removed, but never
// the last; a map renamed with what names it (an episode's start, another map's next, the open map's own copy, and
// the editor's name for the open map), but not onto another map or to a name no map can have; a map deleted, but
// not one an episode starts at; a prefab deleted.
void testProjectOps(const std::filesystem::path &tmp) {
    Kit k(tmp);
    Project &p = k.content.project;
    const auto reloaded = [&] {
        Project again;
        CHECK(!Project::load(p.dir, again));
        return again;
    };
    const auto next = [&](const std::string &map) {
        Level level;
        CHECK(!loadMap(p.mapFile(map), k.content.textures, level));
        return level.info.next;
    };
    CHECK(p.episodes.size() == 1 && p.episodes[0].start == "map01");
    CHECK(edit::removeEpisode(p, 0)); // the only one
    CHECK(!edit::addEpisode(p, "map02"));
    CHECK(reloaded().episodes.size() == 2 && reloaded().episodes[1].start == "map02");
    CHECK(edit::addEpisode(p, "no good"));
    CHECK(!edit::removeEpisode(p, 0));
    CHECK(reloaded().episodes.size() == 1 && reloaded().episodes[0].start == "map02");
    CHECK(!edit::addEpisode(p, "map01"));

    CHECK(edit::mapsNaming(p, k.content.textures, "map02") == std::vector<std::string>({"map01"}));
    // map01 is open: its file isn't written, but the editor's copy changes, and with no changes of its own is saved.
    CHECK(k.editor->mapName() == "map01" && !k.editor->unsaved());
    CHECK(edit::renameMap(p, k.content.textures, "map02", "map03"));     // taken
    CHECK(edit::renameMap(p, k.content.textures, "map02", "two words")); // no map's name
    CHECK(edit::renameMap(p, k.content.textures, "nothing", "map09"));
    std::vector<std::string> rewritten;
    CHECK(!edit::renameMap(p, k.content.textures, "map03", "finale", "map01", &rewritten));
    CHECK(rewritten == std::vector<std::string>({"map02"}) && next("map02") == "finale");
    CHECK(p.maps() == std::vector<std::string>({"finale", "map01", "map02"}));
    k.editor->renameMap("map02", "hub");
    CHECK(reloaded().episodes[0].start == "hub" && next("map01") == "hub");
    CHECK(k.editor->level().info.next == "hub" && !k.editor->unsaved());
    k.editor->renameMap("map01", "entry");
    CHECK(k.editor->mapName() == "entry" && reloaded().episodes[1].start == "entry");
    CHECK(p.maps() == std::vector<std::string>({"entry", "finale", "hub"}));

    CHECK(edit::deleteMap(p, "hub")); // episode 1 starts there
    CHECK(!edit::deleteMap(p, "finale"));
    CHECK(p.maps() == std::vector<std::string>({"entry", "hub"}));
    CHECK(edit::deleteMap(p, "finale"));

    std::filesystem::create_directories(p.folder(kPrefabsFolder));
    std::ofstream(p.prefabFile("crate")) << "x";
    CHECK(p.prefabs() == std::vector<std::string>({"crate"}));
    CHECK(!edit::deletePrefab(p, "crate"));
    CHECK(p.prefabs().empty() && edit::deletePrefab(p, "crate"));
}

// The hall dragged 128 to the right, with Delete and Ctrl+Z pressed on the way: they do nothing mid-drag.
void testKeysMidDrag(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const size_t sectors = k.editor->level().sectors.size();
    CHECK(k.hasVertex({0, 0}));
    k.mouse(EventType::kMouseMove, {100, 100});
    k.mouse(EventType::kMouseDown, {100, 100});
    k.mouse(EventType::kMouseMove, {164, 100});
    const std::vector<Vec2> moved = k.editor->level().vertices;
    k.key(key::kDelete);
    CHECK(k.editor->level().sectors.size() == sectors);
    CHECK(k.editor->level().vertices == moved);
    k.mouse(EventType::kMouseMove, {196, 100});
    k.key('z', keymod::kCtrl);
    CHECK(k.editor->level().sectors.size() == sectors);
    k.mouse(EventType::kMouseMove, {228, 100});
    k.mouse(EventType::kMouseUp, {228, 100});
    CHECK(k.editor->level().sectors.size() == sectors);
    CHECK(!k.hasVertex({0, 0}));
    CHECK(k.hasVertex({128, 0}));
    // Undone, it's back.
    k.key('z', keymod::kCtrl);
    CHECK(k.hasVertex({0, 0}));
    CHECK(k.editor->level().sectors.size() == sectors);
}

// Escape mid-drag puts everything back, with nothing left to undo for it.
void testEscapeCancelsDrag(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const std::vector<Vec2> before = k.editor->level().vertices;
    k.mouse(EventType::kMouseMove, {100, 100});
    k.mouse(EventType::kMouseDown, {100, 100});
    k.mouse(EventType::kMouseMove, {228, 100});
    CHECK(k.editor->level().vertices != before);
    k.key(key::kEscape);
    CHECK(k.editor->level().vertices == before);
    k.mouse(EventType::kMouseMove, {300, 100});
    k.mouse(EventType::kMouseUp, {300, 100});
    CHECK(k.editor->level().vertices == before);
    CHECK(!k.editor->unsaved());
}

// What the 3D view picked, then the map changed under it: by undo, and by opening a new, empty map.
void testPicksAfterChange(const std::filesystem::path &tmp) {
    Kit k(tmp);
    // A platform drawn in front of the player's start, its floor then picked in 3D.
    k.key('r');
    k.mouse(EventType::kMouseMove, {144, 32});
    k.mouse(EventType::kMouseDown, {144, 32});
    k.mouse(EventType::kMouseMove, {336, 208});
    k.mouse(EventType::kMouseUp, {336, 208});
    const size_t sectors = k.editor->level().sectors.size();
    k.key(key::kTab);
    k.click(470, 760);
    k.key('c', keymod::kCtrl);
    // Undone in 3D, the platform is gone, and what was picked with it: pasting onto it, and drawing what's
    // picked, reach for nothing past the map's sectors.
    k.key('z', keymod::kCtrl);
    CHECK(k.editor->level().sectors.size() == sectors - 1);
    k.key('v', keymod::kCtrl);
    k.key(key::kPageUp);
    CHECK(k.editor->level().sectors.size() == sectors - 1);
    k.key(key::kTab);
    // A new map, with nothing in it to have picked.
    k.editor->open("newmap");
    CHECK(k.editor->level().walls.empty());
    k.key(key::kTab);
    k.key('v', keymod::kCtrl);
    k.key(key::kPageUp);
    CHECK(k.editor->level().sectors.empty());
}

// In 3D, the arrows move a floor's or ceiling's texture under the mouse as on the map: right east, up north, 8
// texels a press, 1 with Shift. A run of presses is one undo.
void testFlatOffsets3d(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level &level = k.editor->level();
    const auto moved = [&](Vec2 Sector::*which) {
        std::vector<Vec2> out;
        for (const Sector &s : level.sectors)
            if (s.*which != Vec2{})
                out.push_back(s.*which);
        return out;
    };
    k.key(key::kTab);
    k.click(470, 760);
    k.key(key::kRight);
    k.key(key::kRight);
    for (int i = 0; i < 3; ++i)
        k.key(key::kUp, keymod::kShift);
    k.key(key::kLeft, keymod::kShift);
    CHECK((moved(&Sector::floorOffset) == std::vector<Vec2>{Vec2{15, 3}}));
    CHECK(moved(&Sector::ceilOffset).empty());
    k.key('z', keymod::kCtrl);
    CHECK(moved(&Sector::floorOffset).empty());
    k.click(470, 100);
    k.key(key::kDown);
    CHECK((moved(&Sector::ceilOffset) == std::vector<Vec2>{Vec2{0, -8}}));
    CHECK(moved(&Sector::floorOffset).empty());
}

int countTwoSided(const Level &level) {
    return int(std::count_if(level.walls.begin(), level.walls.end(), [](const Wall &w) { return w.twoSided(); }));
}

// A room drawn south of the hall, dragged up against it, opens onto it where they meet; one undo takes the drag
// and the join back. A triangle's corner dropped on another's takes the triangle away.
void testJoinOnDrop(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level &level = k.editor->level();
    const int hall = level.sectorAt({64, 64});
    const int openings = countTwoSided(level);
    k.key('r');
    k.mouse(EventType::kMouseMove, {32, -160});
    k.mouse(EventType::kMouseDown, {32, -160});
    k.mouse(EventType::kMouseMove, {160, -64});
    k.mouse(EventType::kMouseUp, {160, -64});
    const int room = level.sectorAt({96, -112});
    CHECK(room != kNone && room != hall);
    const size_t walls = level.walls.size();

    k.key('3'); // the Select tool again
    k.mouse(EventType::kMouseMove, {96, -128});
    k.mouse(EventType::kMouseDown, {96, -128});
    k.mouse(EventType::kMouseMove, {96, -96});
    k.mouse(EventType::kMouseMove, {96, -64});
    k.mouse(EventType::kMouseUp, {96, -64});
    CHECK(level.sectorAt({96, -32}) == room);
    CHECK(countTwoSided(level) == openings + 1);
    // The hall's south wall split at the room's corners, and one of its halves and the room's wall made one.
    CHECK(level.walls.size() == walls + 1);
    bool found = false;
    for (const Wall &w : level.walls)
        if (w.twoSided() && ((w.front == hall && w.back == room) || (w.front == room && w.back == hall))) {
            found = true;
            CHECK(level.start(w).y == 0 && level.end(w).y == 0);
            CHECK(std::min(level.start(w).x, level.end(w).x) == 32 &&
                  std::max(level.start(w).x, level.end(w).x) == 160);
            // The hall's ceiling is higher: its wall's texture shows above the opening.
            CHECK(w.sideFacing(hall).upper == k.content.textures.find("LAB_STRIPE"));
            CHECK(w.sideFacing(room).middle == kNone);
        }
    CHECK(found);

    k.key('z', keymod::kCtrl);
    CHECK(k.hasVertex({32, -160}) && !k.hasVertex({32, 0}));
    CHECK(countTwoSided(level) == openings && level.walls.size() == walls);

    // A triangle west of the hall, its top corner dropped on its bottom left one.
    const size_t sectors = level.sectors.size();
    k.key('d');
    for (Vec2 p : {Vec2{-96, 32}, Vec2{-32, 32}, Vec2{-64, 96}, Vec2{-96, 32}}) {
        k.mouse(EventType::kMouseMove, p);
        k.mouse(EventType::kMouseDown, p);
        k.mouse(EventType::kMouseUp, p);
    }
    CHECK(level.sectors.size() == sectors + 1);
    k.key('1');
    k.mouse(EventType::kMouseMove, {-64, 96});
    k.mouse(EventType::kMouseDown, {-64, 96});
    k.mouse(EventType::kMouseMove, {-80, 64});
    k.mouse(EventType::kMouseMove, {-96, 32});
    k.mouse(EventType::kMouseUp, {-96, 32});
    CHECK(level.sectors.size() == sectors);
    CHECK(!k.hasVertex({-32, 32}) && !k.hasVertex({-96, 32}));
}

// In Things mode a thing is dragged, and one undo puts it back; dropped outside every sector, which Insert
// refuses too, the drag is put back at once, leaving what there was to redo. A sector dragged takes what stands in it.
void testDragThings(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level &level = k.editor->level();
    const auto clipAt = [&](Vec2 p) {
        for (const Thing &t : level.things)
            if (t.type == "clip" && t.pos == p)
                return true;
        return false;
    };
    const auto drag = [&](Vec2 from, Vec2 to) {
        k.mouse(EventType::kMouseMove, from);
        k.mouse(EventType::kMouseDown, from);
        k.mouse(EventType::kMouseMove, (from + to) * 0.5f);
        k.mouse(EventType::kMouseMove, to);
        k.mouse(EventType::kMouseUp, to);
    };
    CHECK(clipAt({300, 300}));
    k.key('4');
    drag({300, 300}, {300, 236});
    CHECK(clipAt({300, 236}) && !clipAt({300, 300}));
    k.key('z', keymod::kCtrl);
    CHECK(clipAt({300, 300}));

    CHECK(level.sectorAt({-196, 300}) == kNone);
    drag({300, 300}, {-196, 300});
    CHECK(clipAt({300, 300}));
    for (const Thing &t : level.things)
        CHECK(level.sectorAt(t.pos) != kNone);
    // It left the undone drag to redo.
    k.key('y', keymod::kCtrl);
    CHECK(clipAt({300, 236}));
    k.key('z', keymod::kCtrl);

    // The hall, with the player's start in it, dragged 128 to the right.
    const Vec2 start = level.things[0].pos;
    const int hall = level.sectorAt(start);
    k.key('3');
    drag({100, 100}, {228, 100});
    CHECK((level.things[0].pos == start + Vec2{128, 0}));
    CHECK(level.sectorAt(level.things[0].pos) == hall);
}

// Ctrl+Shift+C copies the room drawn south of the hall, and Ctrl+Shift+V pastes it at the mouse, west of it,
// opening onto it, selected; one undo takes it away. The settings Ctrl+C and Ctrl+V copy are another matter.
void testCopyPasteKeys(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level &level = k.editor->level();
    const uint16_t both = keymod::kCtrl | keymod::kShift;
    const size_t sectors = level.sectors.size();
    k.key('v', both); // nothing copied yet
    CHECK(level.sectors.size() == sectors);
    k.key('r');
    k.mouse(EventType::kMouseMove, {32, -160});
    k.mouse(EventType::kMouseDown, {32, -160});
    k.mouse(EventType::kMouseMove, {160, -64});
    k.mouse(EventType::kMouseUp, {160, -64});
    k.key('3');
    const int room = level.sectorAt({96, -112});
    CHECK(room == int(sectors));
    k.key('c', both);
    const int openings = countTwoSided(level);
    // Ctrl+V pastes settings, of which none were copied.
    const std::string before = writeMap(level, k.content.textures);
    k.key('v', keymod::kCtrl);
    CHECK(writeMap(level, k.content.textures) == before);

    k.mouse(EventType::kMouseMove, {-32, -128});
    k.key('v', both);
    CHECK(level.sectors.size() == sectors + 2);
    const int pasted = level.sectorAt({-32, -112});
    CHECK(pasted == int(sectors) + 1);
    CHECK(k.hasVertex({-96, -160}) && k.hasVertex({-96, -64}));
    CHECK(countTwoSided(level) == openings + 1);
    bool found = false;
    for (const Wall &w : level.walls)
        found |= (w.front == room && w.back == pasted) || (w.front == pasted && w.back == room);
    CHECK(found);
    // Selected alone: PageUp raises its floor, not the room's.
    k.key(key::kPageUp);
    CHECK(level.sectors[size_t(pasted)].floorZ == 8 && level.sectors[size_t(room)].floorZ == 0);
    // A paste refused, over the room itself, leaves what's to redo.
    k.key('z', keymod::kCtrl);
    k.mouse(EventType::kMouseMove, {96, -112});
    k.key('v', both);
    CHECK(level.sectors.size() == sectors + 2);
    k.key('y', keymod::kCtrl);
    CHECK(level.sectors[size_t(pasted)].floorZ == 8);
    k.key('z', keymod::kCtrl);
    k.key('z', keymod::kCtrl);
    CHECK(level.sectors.size() == sectors + 1 && countTwoSided(level) == openings);
}

// The Prefabs popup at 1280 by 800: its row to save what's copied, and its list's rows.
constexpr int kPrefabX = 400;
constexpr int kSaveRowY = 139;
int prefabRowY(int n) {
    return 233 + 26 * n;
}

// The room drawn south of the hall, copied, saved as a prefab from the Prefabs popup, and again over it once
// asked; then inserted at the middle of the view: refused there, as it would cross the courtyard's wall, but
// copied to paste at the mouse, and inserted once the view is over open ground. A damaged prefab, and one
// gone since the list was drawn, are refused with a message, the map left as it was.
void testPrefabPopup(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level &level = k.editor->level();
    const uint16_t both = keymod::kCtrl | keymod::kShift;
    k.key('r');
    k.mouse(EventType::kMouseMove, {32, -160});
    k.mouse(EventType::kMouseDown, {32, -160});
    k.mouse(EventType::kMouseMove, {160, -64});
    k.mouse(EventType::kMouseUp, {160, -64});
    k.key('3');
    k.key('c', both);
    const auto folder = tmp / "game" / "prefabs";
    const auto typeName = [&k](const char *name) {
        k.click(kPrefabX, kSaveRowY);
        Event e;
        e.type = EventType::kTextInput;
        std::snprintf(e.text, sizeof e.text, "%s", name);
        k.send(e);
        k.key(key::kReturn);
    };
    k.key('p', both);
    typeName("bad name");
    CHECK(!std::filesystem::exists(folder));
    typeName("crate");
    CHECK(std::filesystem::is_regular_file(folder / "crate.smap"));
    CHECK(k.editor->statusText() == "Saved the prefab crate.");
    std::filesystem::remove(folder / "crate.smap");
    std::ofstream(folder / "crate.smap") << "mine";
    typeName("crate");
    k.click(560, 417); // Yes, replace it
    CHECK(k.editor->statusText() == "Saved the prefab crate.");
    Level back;
    CHECK(!loadPrefab(folder / "crate.smap", k.content.textures, back) && back.sectors.size() == 1);
    k.key(key::kEscape);

    const size_t sectors = level.sectors.size();
    const std::string before = writeMap(level, k.content.textures);
    k.key('p', both);
    k.click(kPrefabX, prefabRowY(0));
    CHECK(k.editor->statusText().find("Can't paste there") != std::string::npos);
    CHECK(k.editor->statusText().find("Ctrl+Shift+V") != std::string::npos);
    CHECK(writeMap(level, k.content.textures) == before);
    k.mouse(EventType::kMouseMove, {-32, -128});
    k.key('v', both);
    CHECK(level.sectors.size() == sectors + 1 && level.sectorAt({-32, -112}) == int(sectors));
    for (int i = 0; i < 8; ++i)
        k.key(key::kLeft);
    k.key('p', both);
    k.click(kPrefabX, prefabRowY(0));
    CHECK(level.sectors.size() == sectors + 2 && level.sectorAt({-192, 368}) == int(sectors) + 1);

    // Listed first, a broken one; then one deleted once the list is drawn.
    std::ofstream(folder / "broken.smap") << "strata-map 1\nwall 0 1\n";
    const std::string now = writeMap(level, k.content.textures);
    k.key('p', both);
    k.click(kPrefabX, prefabRowY(0));
    CHECK(k.editor->statusText().find("Can't insert broken: broken.smap, line 2") != std::string::npos);
    Event e;
    e.button = MouseButton::kLeft;
    e.mouseX = kPrefabX;
    e.mouseY = prefabRowY(1);
    e.clicks = 1;
    e.type = EventType::kMouseMove;
    k.send(e);
    std::filesystem::remove(folder / "crate.smap");
    e.type = EventType::kMouseDown;
    k.editor->event(e);
    CHECK(k.editor->statusText().find("Can't insert crate: crate.smap: can't be opened") != std::string::npos);
    CHECK(writeMap(level, k.content.textures) == now);

    // One that reads but has no area is refused as it is clicked, not offered to paste elsewhere.
    std::ofstream(folder / "flat.smap") << "strata-map 1\nvertex 0 0\nvertex 64 0\n"
                                           "sector floor=0 ceiling=128 floortex=- ceiltex=- light=1\n"
                                           "wall 0 1 front=0 fm=TECH\nwall 1 0 front=0 fm=TECH\n";
    k.key(key::kEscape);
    k.key('p', both);
    k.click(kPrefabX, prefabRowY(1));
    CHECK(k.editor->statusText() ==
          "Can't insert flat, which can't be pasted anywhere: The pasted sectors have no area.");
    CHECK(writeMap(level, k.content.textures) == now);
}

// A prefab clicked while a name is being typed for one is inserted, and the name dropped: the next click on the
// map saves nothing by it.
void testPrefabNaming(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level &level = k.editor->level();
    const uint16_t both = keymod::kCtrl | keymod::kShift;
    k.key('r');
    k.mouse(EventType::kMouseMove, {32, -160});
    k.mouse(EventType::kMouseDown, {32, -160});
    k.mouse(EventType::kMouseMove, {160, -64});
    k.mouse(EventType::kMouseUp, {160, -64});
    k.key('3');
    k.key('c', both);
    const auto folder = tmp / "game" / "prefabs";
    const auto typeIn = [&k](const char *name) {
        k.click(kPrefabX, kSaveRowY);
        Event e;
        e.type = EventType::kTextInput;
        std::snprintf(e.text, sizeof e.text, "%s", name);
        k.send(e);
    };
    k.key('p', both);
    typeIn("crate");
    k.key(key::kReturn);
    CHECK(std::filesystem::is_regular_file(folder / "crate.smap"));
    k.key(key::kEscape);
    // Over open ground, where the crate can go.
    for (int i = 0; i < 8; ++i)
        k.key(key::kLeft);
    const size_t sectors = level.sectors.size();
    k.key('p', both);
    typeIn("door");
    k.click(kPrefabX, prefabRowY(0));
    CHECK(level.sectors.size() == sectors + 1);
    k.mouse(EventType::kMouseMove, {-600, -600});
    k.mouse(EventType::kMouseDown, {-600, -600});
    k.mouse(EventType::kMouseUp, {-600, -600});
    CHECK(!std::filesystem::exists(folder / "door.smap"));
    CHECK(k.editor->statusText().find("door") == std::string::npos);
}

// A wall the renderer shows says which sector it's seen from, as floors and ceilings do.
void testWallPick(const std::filesystem::path &) {
    Palette palette;
    TextureSet textures(palette);
    Level level;
    for (auto &[name, l] : Demo::build(textures).maps)
        if (name == "map01")
            level = std::move(l);
    Renderer r(palette, textures);
    r.picking = true;
    Camera cam;
    cam.pos = {100, 100};
    cam.angle = kPi; // west, at the hall's west wall
    cam.sector = level.sectorAt(cam.pos);
    Frame frame;
    frame.create(320, 200);
    r.render(level, cam, {}, 0, frame);
    const Pick p = r.pick(160, 100);
    CHECK(p.kind == Pick::kMiddle || p.kind == Pick::kUpper || p.kind == Pick::kLower);
    CHECK(p.sector == cam.sector);
    const Pick floor = r.pick(160, 199);
    CHECK(floor.kind == Pick::kFloor && floor.sector == floor.index);
}

// A wall's middle, in Walls mode, clicked (with Shift, added to what's selected).
void clickWall(Kit &k, int wall, bool add = false) {
    const Level &level = k.editor->level();
    const Wall &w = level.walls[size_t(wall)];
    const Vec2 s = k.editor->toScreen((level.start(w) + level.end(w)) * 0.5f);
    Event e;
    e.button = MouseButton::kLeft;
    e.mouseX = int(s.x + 0.5f);
    e.mouseY = int(s.y + 0.5f);
    e.mods = add ? keymod::kShift : 0;
    e.clicks = 1;
    for (EventType type : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
        e.type = type;
        k.send(e);
    }
}

// Walls at least 48 long whose middles no other wall comes within 8 of, so a click there picks them.
std::vector<int> clearWalls(const Level &level) {
    std::vector<int> clear;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        const Vec2 mid = (level.start(w) + level.end(w)) * 0.5f;
        bool alone = length(level.end(w) - level.start(w)) >= 48;
        for (size_t j = 0; j < level.walls.size() && alone; ++j)
            alone = j == i || distanceToSegment(mid, level.start(level.walls[j]), level.end(level.walls[j])) > 8;
        if (alone)
            clear.push_back(int(i));
    }
    return clear;
}

// A texture chosen from the popup: its name typed to narrow the list to it, then its picture, the first after
// "(none)", clicked.
void chooseTexture(Kit &k, const char *name) {
    Event e;
    e.type = EventType::kTextInput;
    std::strncpy(e.text, name, sizeof e.text - 1);
    k.send(e);
    k.click(334, 182);
}

std::string mapText(Kit &k) {
    return writeMap(k.editor->level(), k.content.textures);
}

// Ctrl+V pastes the look and Ctrl+E everything: an opening's onto a solid wall leaves it a texture, a solid
// wall's onto an opening keeps its back and puts no grate in it; a sector's look is its floor and ceiling.
void testSettingsPaste(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level &level = k.editor->level();
    int opening = kNone;
    int solid = kNone;
    for (int i : clearWalls(level)) {
        const Wall &w = level.walls[size_t(i)];
        if (w.twoSided() && w.front != w.back && w.frontSide.middle == kNone &&
            (w.frontSide.upper != kNone || w.frontSide.lower != kNone) && opening == kNone)
            opening = i;
        if (!w.twoSided() && w.frontSide.middle != kNone && solid == kNone)
            solid = i;
    }
    CHECK(opening != kNone && solid != kNone);
    if (opening == kNone || solid == kNone)
        return;
    const Wall o = level.walls[size_t(opening)];
    const Wall s = level.walls[size_t(solid)];
    k.key('2');
    clickWall(k, opening);
    k.key('c', keymod::kCtrl);
    clickWall(k, solid);
    k.key('v', keymod::kCtrl);
    const int look = o.frontSide.upper != kNone ? o.frontSide.upper : o.frontSide.lower;
    CHECK(level.walls[size_t(solid)].frontSide.middle == look);
    k.key('e', keymod::kCtrl);
    CHECK(level.walls[size_t(solid)].frontSide.middle == look);
    CHECK(level.walls[size_t(solid)].special == o.special && level.walls[size_t(solid)].tag == o.tag);
    k.key('z', keymod::kCtrl);
    k.key('z', keymod::kCtrl);
    CHECK(level.walls[size_t(solid)].frontSide.middle == s.frontSide.middle);

    clickWall(k, solid);
    k.key('c', keymod::kCtrl);
    clickWall(k, opening);
    k.key('v', keymod::kCtrl);
    const Wall &pasted = level.walls[size_t(opening)];
    CHECK(pasted.frontSide.middle == kNone);
    CHECK(pasted.backSide.upper == s.frontSide.middle && pasted.backSide.lower == s.frontSide.middle);

    // Two sectors of different floors: the look takes the floor's texture, not its height.
    int from = kNone;
    int to = kNone;
    std::vector<Vec2> inside(level.sectors.size());
    for (size_t i = 0; i < level.sectors.size(); ++i) {
        const Box &b = level.sectors[i].bounds;
        inside[i] = (b.min + b.max) * 0.5f;
        if (level.sectorAt(inside[i]) != int(i))
            continue;
        for (size_t j = 0; j < i && from == kNone; ++j)
            if (level.sectorAt(inside[j]) == int(j) && level.sectors[j].floorZ != level.sectors[i].floorZ &&
                level.sectors[j].floorTex != level.sectors[i].floorTex) {
                from = int(j);
                to = int(i);
            }
    }
    CHECK(from != kNone);
    if (from == kNone)
        return;
    const float toFloor = level.sectors[size_t(to)].floorZ;
    k.key('3');
    for (int sector : {from, to}) {
        k.mouse(EventType::kMouseMove, inside[size_t(sector)]);
        k.mouse(EventType::kMouseDown, inside[size_t(sector)]);
        k.mouse(EventType::kMouseUp, inside[size_t(sector)]);
        k.key(sector == from ? 'c' : 'v', keymod::kCtrl);
    }
    CHECK(level.sectors[size_t(to)].floorTex == level.sectors[size_t(from)].floorTex);
    CHECK(level.sectors[size_t(to)].floorZ == toFloor);
    k.key('e', keymod::kCtrl);
    CHECK(level.sectors[size_t(to)].floorZ == level.sectors[size_t(from)].floorZ);
}

// In 3D, L lines the texture under the mouse up across the walls it goes on to, Shift+L its heights too, each
// as edit::alignAcross() does from that side, in one step undone.
void testAlign3D(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const std::string before = mapText(k);
    const Level original = k.editor->level();
    k.key(key::kTab);
    Event e;
    e.type = EventType::kMouseMove;
    e.mouseX = 470;
    e.mouseY = 400;
    k.send(e);
    for (const bool matchY : {false, true}) {
        k.key('l', matchY ? keymod::kShift : 0);
        const std::string after = mapText(k);
        CHECK(after != before);
        bool found = false;
        for (size_t w = 0; w < original.walls.size() && !found; ++w)
            for (const bool back : {false, true})
                for (edit::Part part : {edit::Part::kUpper, edit::Part::kMiddle, edit::Part::kLower}) {
                    Level aligned = original;
                    if (edit::alignAcross(aligned, {int(w), back}, part, k.content.textures, matchY).size() > 1)
                        found = found || writeMap(aligned, k.content.textures) == after;
                }
        CHECK(found);
        k.key('z', keymod::kCtrl);
        CHECK(mapText(k) == before);
    }
}

// The panel's Align across, from the wall selected, as far as its texture goes, or only across the walls
// selected. The button is where the panel puts it at 1280 by 800.
void testAlignPanel(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level original = k.editor->level();
    const std::string before = mapText(k);
    const std::vector<int> clear = clearWalls(original);
    // Two solid walls of the same texture, one going on from the other, the second's offset not yet carried on
    // from the first's; lined up from the first, the texture goes on past the second.
    int first = kNone;
    int second = kNone;
    for (int i : clear)
        for (int j : clear) {
            const Wall &a = original.walls[size_t(i)];
            const Wall &b = original.walls[size_t(j)];
            if (first != kNone || a.twoSided() || b.twoSided() || a.v2 != b.v1 ||
                a.frontSide.middle != b.frontSide.middle)
                continue;
            Level two = original;
            Level all = original;
            edit::alignAcross(two, {i, false}, edit::Part::kMiddle, k.content.textures, false, {i, j});
            edit::alignAcross(all, {i, false}, edit::Part::kMiddle, k.content.textures, false);
            if (two.walls[size_t(j)].frontSide.offsetX != b.frontSide.offsetX &&
                writeMap(two, k.content.textures) != writeMap(all, k.content.textures)) {
                first = i;
                second = j;
            }
        }
    CHECK(first != kNone);
    if (first == kNone)
        return;
    k.key('2');
    clickWall(k, first);
    k.click(1028, 253);
    Level aligned = original;
    edit::alignAcross(aligned, {first, false}, edit::Part::kMiddle, k.content.textures, false);
    CHECK(mapText(k) == writeMap(aligned, k.content.textures));
    k.key('z', keymod::kCtrl);
    clickWall(k, first);
    clickWall(k, second, true);
    k.click(1028, 253);
    aligned = original;
    // From the lower numbered, whose settings the panel shows.
    edit::alignAcross(aligned, {std::min(first, second), false}, edit::Part::kMiddle, k.content.textures, false,
                      {first, second});
    CHECK(mapText(k) == writeMap(aligned, k.content.textures));
    k.key('z', keymod::kCtrl);
    CHECK(mapText(k) == before);
}

// R in 3D replaces the texture under the mouse across the map with one chosen, in one step undone.
void testReplace3D(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const std::string before = mapText(k);
    const Level original = k.editor->level();
    std::set<int> used;
    for (const Wall &w : original.walls)
        for (const Side &side : {w.frontSide, w.backSide})
            used.insert({side.upper, side.middle, side.lower});
    const int marble = k.content.textures.find("MARBLE");
    CHECK(edit::wallsUsing(original, marble).empty());
    k.key(key::kTab);
    Event e;
    e.type = EventType::kMouseMove;
    e.mouseX = 470;
    e.mouseY = 400;
    k.send(e);
    k.key('r');
    chooseTexture(k, "MARBLE");
    const Level &now = k.editor->level();
    int gone = kNone;
    for (int t : used)
        if (t != kNone && edit::wallsUsing(now, t).empty() && edit::sectorsUsing(now, t).empty())
            gone = t;
    CHECK(gone != kNone);
    CHECK(edit::wallsUsing(now, marble) == edit::wallsUsing(original, gone));
    k.key('z', keymod::kCtrl);
    CHECK(mapText(k) == before);
}

// The panel, with nothing selected: Replace a texture, choosing the one and then the other; Select walls with a
// texture chosen, seen by what a paste then changes. The buttons are where the panel puts them at 1280 by 800.
void testReplacePanel(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level original = k.editor->level();
    const std::vector<int> clear = clearWalls(original);
    int one = kNone;
    int other = kNone;
    for (int i : clear)
        if (!original.walls[size_t(i)].twoSided()) {
            if (one == kNone)
                one = i;
            else if (original.walls[size_t(i)].frontSide.middle != original.walls[size_t(one)].frontSide.middle)
                other = i;
        }
    CHECK(one != kNone && other != kNone);
    if (one == kNone || other == kNone)
        return;
    const int texture = original.walls[size_t(one)].frontSide.middle;
    const std::string name = k.content.textures.name(texture);
    const std::vector<int> withTexture = edit::wallsUsing(original, texture);

    k.click(1100, 227);
    chooseTexture(k, name.c_str());
    chooseTexture(k, "MARBLE");
    CHECK(edit::wallsUsing(k.editor->level(), texture).empty());
    CHECK(edit::wallsUsing(k.editor->level(), k.content.textures.find("MARBLE")) == withTexture);
    k.key('z', keymod::kCtrl);

    k.key('2');
    clickWall(k, other);
    k.key('c', keymod::kCtrl);
    k.key(key::kEscape);
    k.click(1028, 259);
    chooseTexture(k, name.c_str());
    k.key('v', keymod::kCtrl);
    std::vector<int> changed;
    for (size_t i = 0; i < original.walls.size(); ++i) {
        const Wall &was = original.walls[i];
        const Wall &is = k.editor->level().walls[i];
        if (was.frontSide.middle != is.frontSide.middle || was.frontSide.upper != is.frontSide.upper ||
            was.frontSide.lower != is.frontSide.lower || was.frontSide.offsetX != is.frontSide.offsetX ||
            was.backSide.upper != is.backSide.upper || was.backSide.lower != is.backSide.lower)
            changed.push_back(int(i));
    }
    CHECK(!changed.empty());
    CHECK(std::includes(withTexture.begin(), withTexture.end(), changed.begin(), changed.end()));
    CHECK(edit::wallsUsing(k.editor->level(), texture).size() < withTexture.size());
}

// A value typed into the panel's field at a pixel of the screen, over what the field had.
void typeInto(Kit &k, int x, int y, const char *text) {
    k.click(x, y);
    for (int i = 0; i < 30; ++i)
        k.key(key::kBackspace);
    Event e;
    e.type = EventType::kTextInput;
    std::snprintf(e.text, sizeof e.text, "%s", text);
    k.send(e);
    k.key(key::kReturn);
}

// The panel shows the first selected wall's special, a door's, but its Speed, Wait, Set off by and Key change
// the others only where their own actions take them: not a wall with no special, an exit (no speed or wait)
// or a scroll (no wait, trigger, key or monsters). The rows are where the panel puts them at 1280 by 800, for map01's
// two-sided wall 12 and its solid wall 17.
void testSpecialFields(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level &level = k.editor->level();
    const int door = 12;
    const int plain = 13;
    const int scroll = 17;
    const int exit = 67;
    CHECK(level.walls[size_t(door)].special.action == Action::kDoor && level.walls[size_t(door)].twoSided());
    CHECK(!level.walls[size_t(plain)].special && !level.walls[size_t(scroll)].special);
    CHECK(level.walls[size_t(exit)].special.action == Action::kExit);
    k.key('2');
    // Wall 17 made a scroll: the wheel down on its Does, from nothing back through the actions after it.
    clickWall(k, scroll);
    Event e;
    e.type = EventType::kMouseWheel;
    e.mouseX = 1100;
    e.mouseY = 372;
    e.wheelY = -1;
    for (int i = int(Action::kScroll); i < int(Action::kCount); ++i)
        k.send(e);
    CHECK(level.walls[size_t(scroll)].special.action == Action::kScroll);

    clickWall(k, door);
    for (int wall : {plain, scroll, exit})
        clickWall(k, wall, true);
    typeInto(k, 1100, 696, "240"); // Speed
    typeInto(k, 1100, 722, "7");   // Wait
    k.click(1100, 644);            // Set off by: on from use_repeat
    k.click(1100, 670);            // Key: on from none
    k.click(1100, 748);            // Monsters set it off
    e.mouseY = 748;                // the panel scrolled two rows, by the wheel over that toggle
    k.send(e);
    typeInto(k, 1100, 722, "3"); // Tag, which every wall takes: they were all selected
    for (int wall : {door, plain, scroll, exit})
        CHECK(level.walls[size_t(wall)].tag == 3);
    const Special &d = level.walls[size_t(door)].special;
    CHECK(d.speed == 240 && d.wait == 7 && d.trigger == Trigger::kShoot && d.key == KeyColor::kRed && d.monsters);
    CHECK(level.walls[size_t(plain)].special == Special{});
    CHECK((level.walls[size_t(scroll)].special == Special{Trigger::kNone, Action::kScroll, KeyColor::kNone, 240}));
    Special exitWas{Trigger::kShoot, Action::kExit, KeyColor::kRed};
    exitWas.monsters = true;
    CHECK(level.walls[size_t(exit)].special == exitWas);
}

// Lining up and replacing that change nothing leave the undo and redo steps as they were: no MARBLE to replace,
// and a wall alone with its texture lined up from, on the panel and in 3D (wall 1, which the camera shows at
// (470, 400)).
void testRefusedKeepsRedo(const std::filesystem::path &tmp) {
    Kit k(tmp);
    Level map;
    CHECK(!loadMap(k.content.project.mapFile("map01"), k.content.textures, map));
    int lone = kNone;
    for (int i : clearWalls(map))
        if (i != 1 && !map.walls[size_t(i)].twoSided() && lone == kNone)
            lone = i;
    CHECK(lone != kNone && !map.walls[1].twoSided());
    if (lone == kNone)
        return;
    map.walls[1].frontSide.middle = k.content.textures.find("SANDSTONE");
    map.walls[size_t(lone)].frontSide.middle = k.content.textures.find("HAZARD");
    CHECK(!saveMap(k.content.project.mapFile("map01"), map, k.content.textures));
    k.editor->open("map01");
    k.frame();
    CHECK(edit::wallsUsing(k.editor->level(), k.content.textures.find("MARBLE")).empty());

    // Something to redo.
    k.click(1100, 227);
    chooseTexture(k, "LAB_STRIPE");
    chooseTexture(k, "MARBLE");
    const std::string replaced = mapText(k);
    k.key('z', keymod::kCtrl);
    const std::string before = mapText(k);
    CHECK(replaced != before);
    const auto redoes = [&](const char *refused) {
        CHECK(k.editor->statusText().find(refused) != std::string::npos);
        CHECK(mapText(k) == before);
        k.key('y', keymod::kCtrl);
        CHECK(mapText(k) == replaced);
        k.key('z', keymod::kCtrl);
    };

    k.click(1100, 227);
    chooseTexture(k, "MARBLE");
    chooseTexture(k, "LAB_STRIPE");
    redoes("No MARBLE to replace.");

    // Selected by its texture, as a click would start a drag, which is a step of its own.
    k.click(1028, 259);
    chooseTexture(k, "HAZARD");
    CHECK(k.editor->statusText() == "1 wall has HAZARD.");
    k.click(1028, 253);
    redoes("No wall joins these with its texture.");

    k.key(key::kTab);
    Event e;
    e.type = EventType::kMouseMove;
    e.mouseX = 470;
    e.mouseY = 400;
    k.send(e);
    k.key('l');
    redoes("No wall joins this one with its texture.");
}

// A sector's light colour and fog, set on the panel: a click goes on to the next, the wheel either way, and an undo
// puts them back. Pasting a sector's settings carries them.
void testSectorColour(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level &level = k.editor->level();
    const int sector = level.sectorAt(level.things[0].pos);
    const std::string before = mapText(k);
    k.key('3');
    const Vec2 s = k.editor->toScreen(level.things[0].pos);
    Event e;
    e.button = MouseButton::kLeft;
    e.mouseX = int(s.x + 0.5f);
    e.mouseY = int(s.y + 0.5f);
    e.clicks = 1;
    for (EventType type : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
        e.type = type;
        k.send(e);
    }
    k.frame();
    // The panel scrolled, by the wheel at its right edge, past any field, until the lines are on the screen.
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.mouseX = 1279;
    wheel.mouseY = 400;
    wheel.wheelY = -1;
    for (int i = 0; i < 40 && (!k.editor->fieldAt("Fog") || k.editor->fieldAt("Fog")->second > 760); ++i) {
        k.send(wheel);
        k.frame();
    }
    const auto colour = k.editor->fieldAt("Light colour");
    const auto fog = k.editor->fieldAt("Fog");
    CHECK(colour && fog && fog->second < 780);
    if (!colour || !fog)
        return;
    k.click(colour->first, colour->second);
    k.click(colour->first, colour->second);
    CHECK(level.sectors[size_t(sector)].tint == tintNamed("orange"));
    wheel.mouseX = fog->first;
    wheel.mouseY = fog->second;
    k.send(wheel);
    CHECK(level.sectors[size_t(sector)].fog == kFogs - 1);
    CHECK(mapText(k).find("tint=orange fog=" + std::string(fogName(kFogs - 1))) != std::string::npos);
    for (int i = 0; i < 3; ++i)
        k.key('z', keymod::kCtrl);
    CHECK(mapText(k) == before);
    // Pasting every setting carries them; pasting only the textures doesn't.
    Sector from;
    from.tint = tintNamed("blue");
    from.fog = fogNamed("white");
    Sector to;
    edit::pasteSector(to, from, false);
    CHECK(to.tint == 0 && to.fog == 0);
    edit::pasteSector(to, from, true);
    CHECK(to.tint == from.tint && to.fog == from.fog);
}

// What changes nothing after an undo leaves it to redo: a click that selects without moving, a drag put back
// with Escape, and light already as high as it goes, in 2D and in 3D. Nor does it lose the oldest step when
// all of them are in use.
void testStepsKeepRedo(const std::filesystem::path &tmp) {
    Kit k(tmp);
    // A click inside the player's sector, at its start.
    const auto clickSector = [&k] {
        const Vec2 s = k.editor->toScreen(k.editor->level().things[0].pos);
        Event e;
        e.button = MouseButton::kLeft;
        e.mouseX = int(s.x + 0.5f);
        e.mouseY = int(s.y + 0.5f);
        e.clicks = 1;
        for (EventType type : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
            e.type = type;
            k.send(e);
        }
    };
    const Level &level = k.editor->level();
    const int sector = level.sectorAt(level.things[0].pos);
    CHECK(sector != kNone);
    k.key('3');
    clickSector();
    for (int i = 0; i < 20; ++i)
        k.key('=');
    CHECK(level.sectors[size_t(sector)].light == 255);
    k.key(key::kPageUp);
    const std::string raised = mapText(k);
    k.key('z', keymod::kCtrl);
    const std::string before = mapText(k);
    CHECK(raised != before);
    const auto redoes = [&](const char *what) {
        if (mapText(k) != before)
            test::fail(std::string(what) + " changed the map");
        k.key('y', keymod::kCtrl);
        if (mapText(k) != raised)
            test::fail(std::string(what) + " lost the redo");
        k.key('z', keymod::kCtrl);
    };
    clickSector();
    redoes("a click");
    k.key('=');
    redoes("light at the top");

    const Vec2 at = k.editor->toScreen(level.things[0].pos);
    Event e;
    e.button = MouseButton::kLeft;
    e.mouseX = int(at.x + 0.5f);
    e.mouseY = int(at.y + 0.5f);
    e.type = EventType::kMouseDown;
    k.send(e);
    e.type = EventType::kMouseMove;
    e.mouseX += 40;
    k.send(e);
    k.key(key::kEscape);
    e.type = EventType::kMouseUp;
    k.send(e);
    redoes("an Escaped drag");

    k.key(key::kTab);
    e = {};
    e.type = EventType::kMouseMove;
    e.mouseX = 640;
    e.mouseY = 700;
    k.send(e);
    k.key('=');
    redoes("light at the top in 3D");
    k.key(key::kTab);

    // All the steps in use: one that changes nothing keeps the first. The floor and the ceiling in turn, as a nudge
    // of the same straight after joins the step before.
    clickSector();
    for (int i = 0; i < 300; ++i)
        k.key(key::kPageUp, i % 2 ? keymod::kAlt : 0);
    const std::string last = mapText(k);
    clickSector();
    int undone = 0;
    while (true) {
        k.key('z', keymod::kCtrl);
        if (k.editor->statusText() == "Nothing to undo.")
            break;
        ++undone;
    }
    CHECK(undone == 200);
    for (int i = 0; i < undone; ++i)
        k.key('y', keymod::kCtrl);
    CHECK(mapText(k) == last);
}

// Nudges of the same thing to the same selection, one straight after another, are one step: the wheel on a field,
// PageUp, the light. Another change between, a pause, or an undo starts a new one. Undo and redo bring back the mode
// and selection of the map they go back to.
void testJoinedNudges(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Vec2 at = k.editor->toScreen(k.editor->level().things[0].pos);
    const auto clickSector = [&] {
        Event e;
        e.button = MouseButton::kLeft;
        e.mouseX = int(at.x + 0.5f);
        e.mouseY = int(at.y + 0.5f);
        e.clicks = 1;
        for (EventType type : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
            e.type = type;
            k.send(e);
        }
    };
    const auto undoes = [&] {
        int n = 0;
        for (;; ++n) {
            k.key('z', keymod::kCtrl);
            if (k.editor->statusText() == "Nothing to undo.")
                return n;
        }
    };
    const auto redoAll = [&] {
        for (;;) {
            k.key('y', keymod::kCtrl);
            if (k.editor->statusText() == "Nothing to redo.")
                return;
        }
    };
    k.key('3');
    clickSector();
    CHECK(k.editor->selection().size() == 1);
    const int sector = *k.editor->selection().begin();
    const float floor = k.editor->level().sectors[size_t(sector)].floorZ;
    const auto floorNow = [&] { return k.editor->level().sectors[size_t(sector)].floorZ; };

    for (int i = 0; i < 5; ++i)
        k.key(key::kPageUp);
    CHECK(floorNow() == floor + 40);
    CHECK(undoes() == 1 && floorNow() == floor);
    redoAll();
    CHECK(floorNow() == floor + 40);
    CHECK(undoes() == 1);

    // The wheel on Floor height, ten turns: one step.
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.mouseX = 1100;
    wheel.mouseY = 89;
    wheel.wheelY = 1;
    for (int i = 0; i < 10; ++i)
        k.send(wheel);
    CHECK(floorNow() == floor + 80);
    CHECK(undoes() == 1 && floorNow() == floor);

    // Something else between, or a pause: a step each.
    k.key(key::kPageUp);
    k.key('=');
    k.key(key::kPageUp);
    k.sys.delayMillis(2500);
    k.frame();
    k.key(key::kPageUp);
    CHECK(floorNow() == floor + 24);
    CHECK(undoes() == 4 && floorNow() == floor);
    // An undo between: the nudge after it doesn't join what was undone.
    k.key(key::kPageUp);
    k.key(key::kPageUp);
    k.key('z', keymod::kCtrl);
    k.key(key::kPageUp);
    CHECK(floorNow() == floor + 8);
    CHECK(undoes() == 1 && floorNow() == floor);

    // The mode and the selection come back with the map: undone in things mode with nothing selected, it's sectors
    // and the sector again; redone, things and nothing, as when it was undone.
    k.key(key::kPageUp);
    k.key('4');
    CHECK(k.editor->modeIndex() == 3 && k.editor->selection().empty());
    k.key('z', keymod::kCtrl);
    CHECK(k.editor->modeIndex() == 2);
    CHECK(k.editor->selection() == std::set<int>{sector});
    k.key('y', keymod::kCtrl);
    CHECK(k.editor->modeIndex() == 3 && k.editor->selection().empty());
    CHECK(floorNow() == floor + 8);
}

// The sector panel's Stairs up and Join, with more than one sector selected.
struct Button {
    int x;
    int y;
};
constexpr Button kStairsUp{1028, 516};
constexpr Button kJoin{1110, 548};

// In the editor: sectors chosen in any order with the first the bottom, Stairs up from the panel, then Join, then
// the Cut tool's cut; each one step of undo.
void testStairsJoinSplit(const std::filesystem::path &tmp) {
    Kit k(tmp);
    k.editor->open("flight");
    const Level &level = k.editor->level();
    const auto drag = [&](Vec2 a, Vec2 b) {
        k.mouse(EventType::kMouseMove, a);
        k.mouse(EventType::kMouseDown, a);
        k.mouse(EventType::kMouseMove, b);
        k.mouse(EventType::kMouseUp, b);
    };
    for (int i = 0; i < 4; ++i) {
        k.key('r');
        drag({float(i) * 64, 0}, {float(i + 1) * 64, 128});
    }
    CHECK(level.sectors.size() == 4);
    k.key('3');
    const auto pick = [&](int sector, bool add) {
        const Vec2 s = k.editor->toScreen({float(sector) * 64 + 32, 64});
        Event e;
        e.button = MouseButton::kLeft;
        e.mouseX = int(s.x + 0.5f);
        e.mouseY = int(s.y + 0.5f);
        e.mods = add ? keymod::kShift : 0;
        e.clicks = 1;
        for (EventType type : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
            e.type = type;
            k.send(e);
        }
    };
    pick(3, false);
    pick(1, true);
    pick(0, true);
    pick(2, true);
    CHECK(k.editor->selection().size() == 4);
    k.click(kStairsUp.x, kStairsUp.y);
    for (int i = 0; i < 4; ++i)
        CHECK(level.sectors[size_t(i)].floorZ == float(16 * (3 - i)));
    k.key('z', keymod::kCtrl);
    CHECK(level.sectors[0].floorZ == 0 && level.sectors[3].floorZ == 0);
    CHECK(k.editor->selection().size() == 4);
    k.click(kJoin.x, kJoin.y);
    CHECK(level.sectors.size() == 1);
    CHECK(k.editor->selection() == std::set<int>{0});
    k.key('k');
    drag({128, 0}, {128, 128});
    CHECK(level.sectors.size() == 2);
    CHECK(level.sectorAt({32, 64}) == 1 && level.sectorAt({200, 64}) == 0);
    CHECK(k.editor->selection() == std::set<int>{1});
    k.key('z', keymod::kCtrl);
    CHECK(level.sectors.size() == 1);
    // Off the walls: refused, saying why.
    drag({100, 30}, {128, 128});
    CHECK(level.sectors.size() == 1);
    CHECK(k.editor->statusText().find("walls") != std::string::npos);
}

// A texture the map names but no file provides, which the checks say is there, is listed to replace and to
// select by, though never to put on a surface.
void testMissingTexture(const std::filesystem::path &tmp) {
    Kit k(tmp);
    Level map;
    CHECK(!loadMap(k.content.project.mapFile("map01"), k.content.textures, map));
    const int foo = k.content.textures.findOrAdd("FOO");
    CHECK(k.content.textures[foo].missing);
    int one = kNone;
    for (int i : clearWalls(map))
        if (!map.walls[size_t(i)].twoSided() && one == kNone)
            one = i;
    CHECK(one != kNone);
    if (one == kNone)
        return;
    map.walls[size_t(one)].frontSide.middle = foo;
    CHECK(!saveMap(k.content.project.mapFile("map01"), map, k.content.textures));
    k.editor->open("map01");
    k.frame();
    CHECK(edit::wallsUsing(k.editor->level(), foo) == std::vector<int>{one});

    k.click(1028, 259);
    chooseTexture(k, "FOO");
    CHECK(k.editor->statusText() == "1 wall has FOO.");
    k.key(key::kEscape);

    k.click(1100, 227);
    chooseTexture(k, "FOO");
    chooseTexture(k, "FOO");
    CHECK(k.editor->statusText() != "That's the same texture.");
    k.key(key::kEscape);
    k.click(1100, 227);
    chooseTexture(k, "FOO");
    chooseTexture(k, "MARBLE");
    CHECK(edit::wallsUsing(k.editor->level(), foo).empty());
    CHECK(k.editor->level().walls[size_t(one)].frontSide.middle == k.content.textures.find("MARBLE"));
}

// In 3D, Ctrl+Shift+C copies the sectors selected, as in the map view, and Ctrl+Shift+V and Ctrl+Shift+P, which
// paste where the mouse is on the map, say to go back to it: none copies or pastes settings.
void testCopyPaste3D(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const uint16_t both = keymod::kCtrl | keymod::kShift;
    const std::string before = mapText(k);
    k.key(key::kTab);
    // A wall clicked, then a floor, which selects its sector in Sectors mode.
    k.click(470, 400);
    k.key('c', both);
    CHECK(k.editor->statusText().rfind("Select sectors, in Sectors mode", 0) == 0);
    k.click(470, 650);
    k.key('c', both);
    CHECK(k.editor->statusText().rfind("Copied 1 sector and ", 0) == 0);
    k.click(470, 400);
    for (const uint32_t letter : {'v', 'p'}) {
        k.key(letter, both);
        CHECK(k.editor->statusText() ==
              "Sectors and prefabs are pasted in the map view, at the mouse: Tab back to it.");
    }
    CHECK(mapText(k) == before);
    // Ctrl+Shift+Z is still redo.
    k.key('z', keymod::kCtrl);
    CHECK(k.editor->statusText() == "Nothing to undo.");
    k.key('z', both);
    CHECK(k.editor->statusText() == "Nothing to redo.");
}

// The editor's pointer is free to leave the window, but for the right button held to look around in 3D.
void testMouseHeld(const std::filesystem::path &tmp) {
    Kit k(tmp);
    k.editor->resume();
    CHECK(!k.sys.mouseConfinementAllowed());
    k.key(key::kTab);
    Event e;
    e.button = MouseButton::kRight;
    e.mouseX = 640;
    e.mouseY = 400;
    e.type = EventType::kMouseDown;
    k.send(e);
    CHECK(k.sys.mouseConfinementAllowed());
    e.type = EventType::kMouseUp;
    k.send(e);
    if (k.sys.mouseConfinementAllowed())
        test::fail("the 3D view kept the pointer after looking around");
    k.send({.type = EventType::kMouseDown, .button = MouseButton::kRight});
    k.key(key::kEscape);
    CHECK(!k.sys.mouseConfinementAllowed());
}

} // namespace

// Where the panel draws the field or button `label`, scrolled down to it if it's below the panel's bottom.
std::optional<std::pair<int, int>> scrollTo(Kit &k, const std::string &label) {
    for (int i = 0; i < 60 && !k.editor->fieldAt(label); ++i) {
        Event e;
        e.type = EventType::kMouseWheel;
        // The panel's right margin, which no field reaches: over one that takes the wheel, it would change it.
        e.mouseX = 1278;
        e.mouseY = 400;
        e.wheelY = -1;
        k.send(e);
    }
    return k.editor->fieldAt(label);
}

// A panel button clicked by its label, where the last frame drew it.
void press(Kit &k, const std::string &label) {
    const auto at = scrollTo(k, label);
    CHECK(at.has_value());
    if (at)
        k.click(at->first, at->second);
}

// The whole map turned from the panel: turned left, then undone, the map as it was; turned left four times, or
// mirrored east-west twice, or turned 90 degrees typed and back, as it was too. Turned once, the things go round
// with it. With nothing selected, there's nothing to turn.
void testReshapePanel(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const std::string start = mapText(k);
    k.key('3');
    k.key('a', keymod::kCtrl);
    const Vec2 thing = k.editor->level().things[0].pos;
    press(k, "Turn left");
    CHECK(mapText(k) != start && k.editor->level().things[0].pos != thing);
    CHECK(k.editor->statusText().starts_with("Reshaped "));
    k.key('z', keymod::kCtrl);
    CHECK(mapText(k) == start);
    for (int i = 0; i < 4; ++i)
        press(k, "Turn left");
    CHECK(mapText(k) == start);
    press(k, "Mirror east-west");
    CHECK(mapText(k) != start);
    press(k, "Mirror east-west");
    CHECK(mapText(k) == start);
    const auto by = scrollTo(k, "Turn by (degrees)");
    CHECK(by.has_value());
    if (by)
        typeInto(k, by->first, by->second, "90");
    CHECK(mapText(k) != start);
    press(k, "Turn right");
    CHECK(mapText(k) == start);
    k.key(key::kEscape);
    CHECK(!k.editor->fieldAt("Turn left"));
}

// Every sector selected, lowest numbered first: Light gradient spreads their light from the first's to the last's,
// as edit::gradient() does, in one step undone; Same textures selects those with the first's floor and ceiling.
void testGradientAndSame(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level before = k.editor->level();
    k.key('3');
    k.key('a', keymod::kCtrl);
    std::vector<int> order;
    for (size_t i = 0; i < before.sectors.size(); ++i)
        order.push_back(int(i));
    Level expected = before;
    std::string error;
    CHECK(edit::gradient(expected, order, edit::Graded::kLight, error));
    press(k, "Light gradient");
    bool spread = false;
    for (size_t i = 0; i < before.sectors.size(); ++i) {
        CHECK(k.editor->level().sectors[i].light == expected.sectors[i].light);
        spread |= expected.sectors[i].light != before.sectors[i].light;
    }
    CHECK(spread);
    k.key('z', keymod::kCtrl);
    CHECK(k.editor->level().sectors[1].light == before.sectors[1].light);
    press(k, "Same textures");
    const std::vector<int> like = edit::sectorsLike(before, 0, edit::Same::kLook);
    CHECK(k.editor->selection() == std::set<int>(like.begin(), like.end()) && like.size() < before.sectors.size());
}

// Ctrl+F, a tag typed and Enter: what has it selected, in the mode in use; a tag nothing has said so.
void testFindTag(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const Level &level = k.editor->level();
    int tag = 0;
    for (const Sector &s : level.sectors)
        tag = tag ? tag : s.tag;
    CHECK(tag > 0);
    const auto find = [&](const std::string &text) {
        k.key('f', keymod::kCtrl);
        Event e;
        e.type = EventType::kTextInput;
        std::snprintf(e.text, sizeof e.text, "%s", text.c_str());
        k.send(e);
        k.key(key::kReturn);
    };
    k.key('3');
    find(std::to_string(tag));
    const std::vector<int> tagged = edit::withTag(level, tag).sectors;
    CHECK(k.editor->modeIndex() == 2 && k.editor->selection() == std::set<int>(tagged.begin(), tagged.end()));
    find("999");
    CHECK(k.editor->statusText() == "Nothing has tag 999.");
}

std::string fileText(const std::filesystem::path &f) {
    std::ifstream in(f, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Changes left unsaved three minutes are backed up; the map opened again offers them, and Yes opens them, unsaved.
// Each save keeps the file it replaces, the last three, and takes the backup away; a backup older than the map
// isn't offered.
void testBackups(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const auto backups = k.content.project.folder(kBackupsFolder);
    const auto file = k.content.project.mapFile("map01");
    const float floor = k.editor->level().sectors[0].floorZ;
    k.key('3');
    k.key('a', keymod::kCtrl);
    k.key(key::kPageUp);
    k.sys.delayMillis(2 * 60 * 1000);
    k.frame();
    CHECK(!std::filesystem::exists(backups / "map01-auto.smap"));
    k.sys.delayMillis(60 * 1000);
    k.frame();
    CHECK(std::filesystem::exists(backups / "map01-auto.smap"));

    k.editor->open("map01");
    k.frame();
    CHECK(k.editor->level().sectors[0].floorZ == floor && !k.editor->unsaved());
    press(k, "Yes");
    CHECK(k.editor->level().sectors[0].floorZ == floor + 8 && k.editor->unsaved());

    std::vector<std::string> saved;
    for (int i = 0; i < 4; ++i) {
        saved.push_back(fileText(file));
        k.key('3');
        k.key('a', keymod::kCtrl);
        k.key(key::kPageUp);
        k.key('s', keymod::kCtrl);
    }
    CHECK(!std::filesystem::exists(backups / "map01-auto.smap") && !k.editor->unsaved());
    CHECK(fileText(backups / "map01-1.smap") == saved[3] && fileText(backups / "map01-2.smap") == saved[2]);
    CHECK(fileText(backups / "map01-3.smap") == saved[1] && !std::filesystem::exists(backups / "map01-4.smap"));

    std::ofstream(backups / "map01-auto.smap") << fileText(backups / "map01-3.smap");
    std::filesystem::last_write_time(backups / "map01-auto.smap",
                                     std::filesystem::last_write_time(file) - std::chrono::hours(1));
    k.editor->open("map01");
    k.frame();
    CHECK(!k.editor->fieldAt("Yes"));
}

// F1's list has every key, the new ones among them; it scrolls to its last line, and opens again at its first.
void testKeyList(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const auto &keys = editorKeys();
    for (const char *needed : {"Ctrl+F", "Ctrl+A, Escape", "3D: Ctrl+C, Ctrl+V", "M", "K"})
        CHECK(std::any_of(keys.begin(), keys.end(), [&](const auto &l) { return l.first == needed; }));
    k.key(key::kF1);
    CHECK(k.editor->helpShown().first == 0 && k.editor->helpShown().second > 10);
    CHECK(k.editor->helpShown().second < int(keys.size()));
    for (int i = 0; i < 60; ++i)
        k.key(key::kDown);
    CHECK(k.editor->helpShown().second == int(keys.size()));
    k.key(key::kEscape);
    k.key(key::kF1);
    CHECK(k.editor->helpShown().first == 0);
}

// N, six sides typed, and a drag from the middle out: a sector of six walls, selected. On a new map, a room's
// south wall clicked in Walls mode and curved from the panel into 4 pieces bulging 32: its middle 32 south, one
// step undone. The toolbar, with the Shape button, still fits the window.
void testShapeAndCurve(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const auto game = k.editor->fieldAt("Game");
    CHECK(game.has_value() && game->first < 1280);
    k.editor->open("fresh");
    k.frame();
    k.key(key::kEscape);
    const auto sides = scrollTo(k, "Sides of shapes");
    CHECK(sides.has_value());
    if (sides)
        typeInto(k, sides->first, sides->second, "6");
    k.key('n');
    k.mouse(EventType::kMouseMove, {0, 0});
    k.mouse(EventType::kMouseDown, {0, 0});
    k.mouse(EventType::kMouseMove, {128, 0});
    k.mouse(EventType::kMouseUp, {128, 0});
    const Level &level = k.editor->level();
    CHECK(level.sectors.size() == 1 && level.walls.size() == 6 && k.editor->selection() == std::set<int>{0});
    CHECK(k.hasVertex({128, 0}) && k.hasVertex({-64, 111}));

    k.key('z', keymod::kCtrl);
    k.key('r');
    k.mouse(EventType::kMouseMove, {0, 0});
    k.mouse(EventType::kMouseDown, {0, 0});
    k.mouse(EventType::kMouseMove, {256, 128});
    k.mouse(EventType::kMouseUp, {256, 128});
    CHECK(level.walls.size() == 4);
    const std::string square = mapText(k);
    k.key('2');
    k.mouse(EventType::kMouseMove, {128, 0});
    k.mouse(EventType::kMouseDown, {128, 0});
    k.mouse(EventType::kMouseUp, {128, 0});
    CHECK(k.editor->selection().size() == 1);
    for (const auto &[label, text] : {std::pair{"Pieces", "4"}, std::pair{"Bulge (out, or - in)", "32"}}) {
        const auto at = scrollTo(k, label);
        CHECK(at.has_value());
        if (at)
            typeInto(k, at->first, at->second, text);
    }
    press(k, "Curve");
    CHECK(level.walls.size() == 7 && k.hasVertex({128, -32}) && k.editor->selection().size() == 4);
    CHECK(k.editor->statusText() == "Curved into 4 walls.");
    k.key('z', keymod::kCtrl);
    CHECK(mapText(k) == square);
}

// How many pixels of the map's view are red, as the tracing picture is, half see-through over the dark background.
int redPixels(Kit &k) {
    int n = 0;
    for (int y = 40; y < 770; y += 2) {
        const uint8_t *row = k.screen.row(y);
        for (int x = 0; x < 900; x += 2)
            n += row[x * 4] > 100 && row[x * 4 + 1] < 60 && row[x * 4 + 2] < 60;
    }
    return n;
}

// A red picture in the project's tracing folder, named on the panel: drawn under the map, a unit a pixel from the
// map's 0, 0 to start with, and a map unit scaled up to 8; I hiding and showing it; kept in tracing.ini for the map,
// read again as it opens, and no change to the map. A path, or a picture that isn't there or can't be read, refused,
// the picture as it was; Remove taking it away.
void testTracing(const std::filesystem::path &tmp) {
    Kit k(tmp);
    const auto folder = k.content.project.folder(kTracingFolder);
    std::filesystem::create_directories(folder);
    image::Image red;
    red.w = 32;
    red.h = 32;
    red.rgba.assign(size_t(32 * 32 * 4), 255);
    for (size_t i = 0; i < red.rgba.size(); i += 4)
        red.rgba[i + 1] = red.rgba[i + 2] = 0;
    const std::vector<uint8_t> png = image::encodePng(red);
    std::ofstream(folder / "plan.png", std::ios::binary)
        .write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    std::ofstream(folder / "broken.png") << "not a picture";
    const std::string before = mapText(k);
    const int none = redPixels(k);
    const auto name = [&](const char *text) {
        const auto at = scrollTo(k, "Picture (in tracing/)");
        CHECK(at.has_value());
        if (at)
            typeInto(k, at->first, at->second, text);
    };
    name("plan.png");
    CHECK(k.editor->tracing().file == "plan.png" && k.editor->tracing().top == 32);
    const int small = redPixels(k);
    CHECK(small > none);
    const auto scale = scrollTo(k, "Units a pixel");
    CHECK(scale.has_value());
    if (scale)
        typeInto(k, scale->first, scale->second, "8");
    CHECK(redPixels(k) > small * 10);
    k.key('i');
    CHECK(redPixels(k) == none && !k.editor->tracing().shown);
    k.key('i');
    CHECK(redPixels(k) > small * 10);
    CHECK(mapText(k) == before && !k.editor->unsaved());

    Config ini;
    CHECK(!ini.load(folder / "tracing.ini"));
    CHECK(ini.get("map01", "image") == "plan.png" && ini.get("map01", "scale") == "8");
    k.editor->open("map01");
    k.frame();
    CHECK(k.editor->tracing().file == "plan.png" && k.editor->tracing().scale == 8 && redPixels(k) > small);

    for (const char *bad : {"../plan.png", "gone.png", "broken.png"}) {
        name(bad);
        CHECK(k.editor->tracing().file == "plan.png" && redPixels(k) > small);
    }
    press(k, "Remove picture");
    CHECK(k.editor->tracing().file.empty() && redPixels(k) == none);
    Config after;
    CHECK(!after.load(folder / "tracing.ini") && !after.hasSection("map01"));
}

// Text typed, as the system sends it while the script page takes typing.
void typeText(Kit &k, const std::string &text) {
    for (const char c : text) {
        if (c == '\n') {
            k.key(key::kReturn);
            continue;
        }
        Event e;
        e.type = EventType::kTextInput;
        e.text[0] = c;
        e.text[1] = '\0';
        k.send(e);
    }
}

// F4 and a script typed, the page indenting it: no problems, saved with the map to map01.script by Ctrl+S; a
// mistake typed shown on its line, and checked (F5) and played as it stands, unsaved; Ctrl+Z taking back the
// script's typing, not the map's; F4 back to the map, and again to the script as it was left. The toolbar, with
// Script, still fits.
void testScriptPage(const std::filesystem::path &tmp) {
    Kit k(tmp);
    // The last button, half of it 27 wide, in the screen.
    const auto game = k.editor->fieldAt("Game");
    CHECK(game.has_value() && game->first + 27 < 1280);
    const std::string map = mapText(k);
    k.key(key::kF1 + 3);
    CHECK(k.editor->scripting() && k.editor->scriptText().text().empty());
    typeText(k, "on start\nmessage \"Hi\"\nend");
    CHECK(k.editor->scriptText().text() == "on start\n  message \"Hi\"\nend\n");
    CHECK(k.editor->scriptProblems().empty() && k.editor->unsaved());
    k.key('s', keymod::kCtrl);
    const auto file = k.content.project.folder(kMapsFolder) / "map01.script";
    CHECK(fileText(file) == "on start\n  message \"Hi\"\nend\n" && !k.editor->unsaved() && mapText(k) == map);

    k.key(key::kUp);
    k.key(key::kEnd);
    typeText(k, "\nfrob");
    CHECK(k.editor->scriptProblems().size() == 1 && k.editor->scriptProblems()[0].error);
    CHECK(k.editor->scriptProblems()[0].line == 3 && k.editor->scriptProblems()[0].text == "\"frob\" isn't a command");
    k.key(key::kF1 + 4);
    const auto &problems = k.editor->problems();
    CHECK(std::any_of(problems.begin(), problems.end(),
                      [](const Problem &p) { return p.text.starts_with("The script's line 3: \"frob\""); }));
    k.key(key::kEscape);
    CHECK(k.editor->scripting() && fileText(file) == "on start\n  message \"Hi\"\nend\n");
    k.key('z', keymod::kCtrl);
    k.key('z', keymod::kCtrl);
    CHECK(k.editor->scriptText().text() == "on start\n  message \"Hi\"\nend\n" && mapText(k) == map);
    CHECK(!k.editor->unsaved());

    k.key(key::kF1 + 3);
    CHECK(!k.editor->scripting());
    k.key('3');
    k.key(key::kF1 + 3);
    CHECK(k.editor->scripting() && k.editor->scriptText().cursor().line == 1);
    // A script with nothing in it is none: saved, its file goes.
    k.key('a', keymod::kCtrl);
    k.key(key::kBackspace);
    k.key('s', keymod::kCtrl);
    CHECK(!std::filesystem::exists(file));
}

// Typing offers what a word could be: "sp" in a block, special and spawn, Down and Tab taking spawn; Ctrl+Space on
// an empty line in a block, the commands; a choice clicked taken; a sector's tag offered from the map after the
// action; Escape closing what's offered, then the page.
void testScriptCompletion(const std::filesystem::path &tmp) {
    Kit k(tmp);
    int tag = 0;
    for (const Sector &s : k.editor->level().sectors)
        tag = tag ? tag : s.tag;
    k.key(key::kF1 + 3);
    typeText(k, "on start\nsp");
    CHECK(k.editor->completions() == std::vector<std::string>({"special", "spawn"}));
    k.key(key::kDown);
    k.key(key::kTab);
    CHECK(k.editor->scriptText().lines()[1] == "  spawn" && k.editor->completions().empty());
    k.key(key::kReturn);
    k.key(key::kSpace, keymod::kCtrl);
    // Its text, if the system sends any, isn't typed.
    typeText(k, " ");
    const std::vector<std::string> offered = k.editor->completions();
    CHECK(offered.size() == 15 && offered[0] == "if" && offered[3] == "message");
    const auto choice = k.editor->fieldAt("Choice special");
    CHECK(choice.has_value());
    if (choice)
        k.click(choice->first, choice->second);
    CHECK(k.editor->scriptText().lines()[2] == "  special");
    typeText(k, " door ");
    k.key(key::kSpace, keymod::kCtrl);
    const std::vector<std::string> tags = k.editor->completions();
    CHECK(std::find(tags.begin(), tags.end(), std::to_string(tag)) != tags.end());
    k.key(key::kEscape);
    CHECK(k.editor->completions().empty() && k.editor->scripting());
    k.key(key::kEscape);
    CHECK(!k.editor->scripting());
}

// Ctrl+click on a tag in the script: back to the map, with the sectors that have it selected. Copy and paste go by
// the system's clipboard; a problem clicked puts the cursor on its line.
void testScriptLinks(const std::filesystem::path &tmp) {
    Kit k(tmp);
    int tag = 0;
    for (const Sector &s : k.editor->level().sectors)
        tag = tag ? tag : s.tag;
    k.key(key::kF1 + 3);
    typeText(k, "on start\nlight " + std::to_string(tag) + " 200\nend\non trigger 999\nstop\nend");
    CHECK(k.editor->scriptProblems().size() == 1 && !k.editor->scriptProblems()[0].error);
    CHECK(k.editor->scriptProblems()[0].line == 4);
    const auto problem = k.editor->fieldAt("Problem 1");
    CHECK(problem.has_value());
    if (problem)
        k.click(problem->first, problem->second);
    CHECK(k.editor->scriptText().cursor() == edit::TextPlace({3, 0}));

    k.key('a', keymod::kCtrl);
    k.key('c', keymod::kCtrl);
    CHECK(k.sys.clipboardText() == k.editor->scriptText().text().substr(0, k.editor->scriptText().text().size() - 1));
    k.sys.setClipboardText("# pasted\n");
    k.key(key::kEnd, keymod::kCtrl);
    k.key('v', keymod::kCtrl);
    CHECK(k.editor->scriptText().lines().back() == "" && k.editor->scriptText().lines()[5] == "end# pasted");

    // The tag on line 2, after "light ": a click on it, with Ctrl, a few pixels into it.
    const std::string &line = k.editor->scriptText().lines()[1];
    const auto at = k.editor->scriptScreenPlace({1, int(line.find(std::to_string(tag))) + 1});
    Event e;
    e.type = EventType::kMouseDown;
    e.button = MouseButton::kLeft;
    e.mouseX = at.first;
    e.mouseY = at.second;
    e.clicks = 1;
    e.mods = keymod::kCtrl;
    k.send(e);
    std::vector<int> tagged;
    for (size_t i = 0; i < k.editor->level().sectors.size(); ++i)
        if (k.editor->level().sectors[i].tag == tag)
            tagged.push_back(int(i));
    CHECK(!k.editor->scripting() && k.editor->selection() == std::set<int>(tagged.begin(), tagged.end()));
    CHECK(k.editor->unsaved());
}

// E in 3D sets off what moves the floor looked at, as play would, in a copy of the map: a platform made a lift goes
// down and comes back up by itself, the map's own floor where it was and nothing to save. Shift+E puts it back, and
// so do a change, undo and leaving 3D; a ceiling nothing moves says so.
void testMoving3D(const std::filesystem::path &tmp) {
    Kit k(tmp);
    k.key('r');
    k.mouse(EventType::kMouseMove, {144, 32});
    k.mouse(EventType::kMouseDown, {144, 32});
    k.mouse(EventType::kMouseMove, {336, 208});
    k.mouse(EventType::kMouseUp, {336, 208});
    const int platform = int(k.editor->level().sectors.size()) - 1;
    k.key(key::kTab);
    k.click(470, 760);
    for (int i = 0; i < 4; ++i)
        k.key(key::kPageUp);
    const float top = k.editor->level().sectors[size_t(platform)].floorZ;
    k.key(key::kTab);
    k.key('3');
    k.mouse(EventType::kMouseDown, {240, 120});
    k.mouse(EventType::kMouseUp, {240, 120});
    CHECK(k.editor->selection() == std::set<int>({platform}));
    k.key('j');
    k.key('s', keymod::kCtrl);
    CHECK(!k.editor->unsaved());

    k.key(key::kTab);
    k.click(470, 760);
    k.key('e');
    CHECK(k.editor->movingLevel() != nullptr);
    CHECK(k.editor->statusText().starts_with("Set off the "));
    const auto floor = [&] { return k.editor->movingLevel()->sectors[size_t(platform)].floorZ; };
    k.sys.delayMillis(400);
    k.frame();
    CHECK(floor() < top && k.editor->level().sectors[size_t(platform)].floorZ == top && !k.editor->unsaved());
    for (int i = 0; i < 16; ++i) {
        k.sys.delayMillis(500);
        k.frame();
    }
    CHECK(floor() == top);
    k.key('e', keymod::kShift);
    CHECK(k.editor->movingLevel() == nullptr && k.editor->statusText() == "The map is back as it is.");

    // Dropped by a change, by undo and by leaving 3D.
    k.key('e');
    CHECK(k.editor->movingLevel() != nullptr);
    k.key(key::kPageUp);
    CHECK(k.editor->movingLevel() == nullptr && k.editor->level().sectors[size_t(platform)].floorZ == top + 8);
    k.key('e');
    CHECK(k.editor->movingLevel() != nullptr);
    k.key('z', keymod::kCtrl);
    CHECK(k.editor->movingLevel() == nullptr && k.editor->level().sectors[size_t(platform)].floorZ == top);
    k.key('e');
    CHECK(k.editor->movingLevel() != nullptr);
    k.key(key::kTab);
    CHECK(k.editor->movingLevel() == nullptr);

    // A wall of the room, which nothing moves, though a door beside the room has a special.
    k.key(key::kTab);
    Event move;
    move.type = EventType::kMouseMove;
    move.mouseX = 470;
    move.mouseY = 300;
    k.send(move);
    k.key('e');
    CHECK(k.editor->movingLevel() == nullptr && k.editor->statusText() == "No special moves sector 0.");
    // The door's face, to the right: that door, and no other, opens in the copy.
    move.mouseX = 900;
    k.send(move);
    k.key('e');
    CHECK(k.editor->movingLevel() != nullptr && k.editor->statusText().starts_with("Set off the Door (Use) of wall "));
    k.sys.delayMillis(1000);
    k.frame();
    int opened = 0;
    for (size_t i = 0; i < k.editor->level().sectors.size(); ++i) {
        const Sector &s = k.editor->level().sectors[i];
        opened += s.ceilZ == s.floorZ && k.editor->movingLevel()->sectors[i].ceilZ > s.ceilZ + 32 ? 1 : 0;
    }
    CHECK(opened == 1);
}

static const reluva::test::Suite
    kSuite("strata.unit.editor",
           {
               {"keys mid-drag", [](const std::filesystem::path &tmp) { testKeysMidDrag(tmp); }},
               {"reshape panel", [](const std::filesystem::path &tmp) { testReshapePanel(tmp); }},
               {"gradient and same", [](const std::filesystem::path &tmp) { testGradientAndSame(tmp); }},
               {"find tag", [](const std::filesystem::path &tmp) { testFindTag(tmp); }},
               {"backups", [](const std::filesystem::path &tmp) { testBackups(tmp); }},
               {"key list", [](const std::filesystem::path &tmp) { testKeyList(tmp); }},
               {"shape and curve", [](const std::filesystem::path &tmp) { testShapeAndCurve(tmp); }},
               {"tracing", [](const std::filesystem::path &tmp) { testTracing(tmp); }},
               {"script page", [](const std::filesystem::path &tmp) { testScriptPage(tmp); }},
               {"script completion", [](const std::filesystem::path &tmp) { testScriptCompletion(tmp); }},
               {"script links", [](const std::filesystem::path &tmp) { testScriptLinks(tmp); }},
               {"moving in 3D", [](const std::filesystem::path &tmp) { testMoving3D(tmp); }},
               {"skill filter", [](const std::filesystem::path &tmp) { testSkillFilter(tmp); }},
               {"smooth drag", [](const std::filesystem::path &tmp) { testSmoothDrag(tmp); }},
               {"project ops", [](const std::filesystem::path &tmp) { testProjectOps(tmp); }},
               {"escape cancels a drag", [](const std::filesystem::path &tmp) { testEscapeCancelsDrag(tmp); }},
               {"picks after a change", [](const std::filesystem::path &tmp) { testPicksAfterChange(tmp); }},
               {"flat offsets in 3d", [](const std::filesystem::path &tmp) { testFlatOffsets3d(tmp); }},
               {"sector colour", [](const std::filesystem::path &tmp) { testSectorColour(tmp); }},
               {"wall pick", [](const std::filesystem::path &tmp) { testWallPick(tmp); }},
               {"settings paste", [](const std::filesystem::path &tmp) { testSettingsPaste(tmp); }},
               {"align in 3D", [](const std::filesystem::path &tmp) { testAlign3D(tmp); }},
               {"align on the panel", [](const std::filesystem::path &tmp) { testAlignPanel(tmp); }},
               {"replace in 3D", [](const std::filesystem::path &tmp) { testReplace3D(tmp); }},
               {"replace and select on the panel", [](const std::filesystem::path &tmp) { testReplacePanel(tmp); }},
               {"join on drop", [](const std::filesystem::path &tmp) { testJoinOnDrop(tmp); }},
               {"drag things", [](const std::filesystem::path &tmp) { testDragThings(tmp); }},
               {"copy and paste sectors", [](const std::filesystem::path &tmp) { testCopyPasteKeys(tmp); }},
               {"prefabs", [](const std::filesystem::path &tmp) { testPrefabPopup(tmp); }},
               {"special fields where taken", [](const std::filesystem::path &tmp) { testSpecialFields(tmp); }},
               {"prefab while naming", [](const std::filesystem::path &tmp) { testPrefabNaming(tmp); }},
               {"refused keeps redo", [](const std::filesystem::path &tmp) { testRefusedKeepsRedo(tmp); }},
               {"steps keep redo", [](const std::filesystem::path &tmp) { testStepsKeepRedo(tmp); }},
               {"joined nudges", [](const std::filesystem::path &tmp) { testJoinedNudges(tmp); }},
               {"stairs, join and split", [](const std::filesystem::path &tmp) { testStairsJoinSplit(tmp); }},
               {"missing texture", [](const std::filesystem::path &tmp) { testMissingTexture(tmp); }},
               {"copy and paste in 3D", [](const std::filesystem::path &tmp) { testCopyPaste3D(tmp); }},
               {"mouse held to look", [](const std::filesystem::path &tmp) { testMouseHeld(tmp); }},
           });
