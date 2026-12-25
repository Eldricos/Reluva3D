// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's level editor driven by events, as the mouse and keys drive it:
// a drag that keys can't change under it, Escape putting it back, and the
// 3D view's picks once the map they name has changed; pasting settings,
// and lining up, replacing and finding textures; and the renderer's picks,
// which the 3D view edits by.

#include "common/headless_system.h"
#include "engines/strata/app/canvas.h"
#include "engines/strata/app/content.h"
#include "engines/strata/editor/editor.h"
#include "engines/strata/editor/texture_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/project.h"
#include "engines/strata/render/renderer.h"
#include "engines/strata/starter/demo.h"

#include "tests/support/test.h"

#include <algorithm>
#include <cstring>
#include <memory>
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
    const std::vector<int> using_ = edit::wallsUsing(original, texture);

    k.click(1100, 227);
    chooseTexture(k, name.c_str());
    chooseTexture(k, "MARBLE");
    CHECK(edit::wallsUsing(k.editor->level(), texture).empty());
    CHECK(edit::wallsUsing(k.editor->level(), k.content.textures.find("MARBLE")) == using_);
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
    CHECK(std::includes(using_.begin(), using_.end(), changed.begin(), changed.end()));
    CHECK(edit::wallsUsing(k.editor->level(), texture).size() < using_.size());
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.editor",
           {
               {"keys mid-drag", [](const std::filesystem::path &tmp) { testKeysMidDrag(tmp); }},
               {"escape cancels a drag", [](const std::filesystem::path &tmp) { testEscapeCancelsDrag(tmp); }},
               {"picks after a change", [](const std::filesystem::path &tmp) { testPicksAfterChange(tmp); }},
               {"wall pick", [](const std::filesystem::path &tmp) { testWallPick(tmp); }},
               {"settings paste", [](const std::filesystem::path &tmp) { testSettingsPaste(tmp); }},
               {"align in 3D", [](const std::filesystem::path &tmp) { testAlign3D(tmp); }},
               {"align on the panel", [](const std::filesystem::path &tmp) { testAlignPanel(tmp); }},
               {"replace in 3D", [](const std::filesystem::path &tmp) { testReplace3D(tmp); }},
               {"replace and select on the panel", [](const std::filesystem::path &tmp) { testReplacePanel(tmp); }},
           });
