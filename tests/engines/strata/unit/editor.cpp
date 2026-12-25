// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's level editor driven by events, as the mouse and keys drive it:
// a drag that keys can't change under it, Escape putting it back, and the
// 3D view's picks once the map they name has changed; and the renderer's
// picks, which the 3D view edits by.

#include "common/headless_system.h"
#include "engines/strata/app/canvas.h"
#include "engines/strata/app/content.h"
#include "engines/strata/editor/editor.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/project.h"
#include "engines/strata/render/renderer.h"
#include "engines/strata/starter/demo.h"

#include "tests/support/test.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <memory>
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

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.editor",
           {
               {"keys mid-drag", [](const std::filesystem::path &tmp) { testKeysMidDrag(tmp); }},
               {"escape cancels a drag", [](const std::filesystem::path &tmp) { testEscapeCancelsDrag(tmp); }},
               {"picks after a change", [](const std::filesystem::path &tmp) { testPicksAfterChange(tmp); }},
               {"wall pick", [](const std::filesystem::path &tmp) { testWallPick(tmp); }},
               {"join on drop", [](const std::filesystem::path &tmp) { testJoinOnDrop(tmp); }},
               {"copy and paste sectors", [](const std::filesystem::path &tmp) { testCopyPasteKeys(tmp); }},
               {"prefabs", [](const std::filesystem::path &tmp) { testPrefabPopup(tmp); }},
           });
