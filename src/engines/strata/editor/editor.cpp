// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's map and what changes it: opening and saving, undo, the
// selection, deleting and inserting, checks, test play. The input is in
// editor_input.cpp, the panel and popups in editor_panel.cpp, the
// drawing in editor_draw.cpp.

#include "engines/strata/editor/editor.h"

#include "common/config.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/world_rules.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

namespace reluva::strata {

namespace {

constexpr size_t kUndoSteps = 200;
// A nudge this soon after the last of the same, in milliseconds, joins its step.
constexpr uint64_t kJoinNudges = 2000;
// How long after a change not saved it's backed up, in milliseconds; and how many saves are kept.
constexpr uint64_t kBackUpAfter = 3 * 60 * 1000;
constexpr int kBackupsKept = 3;

// "1 wall", "2 walls".
std::string several(size_t n, const std::string &one) {
    return std::to_string(n) + " " + one + (n == 1 ? "" : "s");
}

} // namespace

Editor::Editor(System &sys, Content &content, Canvas &canvas)
    : _sys(sys), _content(content), _canvas(canvas), _renderer(content.palette, content.textures) {
    _renderer.picking = true;
    loadDefaults();
}

void Editor::loadDefaults() {
    TextureSet &t = _content.textures;
    _style = {};
    _style.sector.floorZ = 0;
    _style.sector.ceilZ = 128;
    _style.sector.floorTex = t.find("FLOOR_TILE");
    _style.sector.ceilTex = t.find("CEIL_TILE");
    _style.sector.light = 192;
    _style.wall = t.find("TECH");
    _style.upper = t.find("METAL");
    _style.lower = t.find("STEP");
}

void Editor::open(const std::string &name) {
    Level level;
    const auto file = _content.project.mapFile(name);
    std::error_code ec;
    if (std::filesystem::is_regular_file(file, ec)) {
        if (Error e = loadMap(file, _content.textures, level)) {
            status("Can't open " + name + ": " + e.message);
            return;
        }
        status("Opened " + name + ".");
    } else {
        level.info.title = name;
        level.rebuild();
        status("A new map, " + name + ": draw a sector with D or R, then place a Player 1 Start.");
    }
    _level = std::move(level);
    _mapName = name;
    _dirty = false;
    _changedAt.reset();
    _moving.reset();
    _undo.clear();
    _redo.clear();
    _redoDropped.clear();
    _oldestDropped.reset();
    _lastNudge.clear();
    _selection.clear();
    _polygon.clear();
    _drag = {};
    _pick = {};
    _picked = {};
    _problems.clear();
    _popup = Popup::kNone;
    _typing.reset();
    _3d = false;
    if (_scripting)
        closeScript();
    _scriptFor.clear();
    _script.set("");
    _scriptProblems.clear();
    loadTracing();
    // The whole map in view, or the grid's middle for a new one.
    const Box &b = _level.bounds();
    if (!_level.vertices.empty() && !b.empty()) {
        _centre = (b.min + b.max) * 0.5f;
        const float spanX = std::max(64.0f, b.max.x - b.min.x);
        const float spanY = std::max(64.0f, b.max.y - b.min.y);
        _zoom = std::clamp(std::min(float(_w - _panelW) / spanX, float(_h - _toolbarH - _statusH) / spanY) * 0.85f,
                           0.02f, 8.0f);
    } else {
        _centre = {};
        _zoom = 0.6f;
    }
    // The 3D view at the player start.
    _camera = {};
    for (const Thing &t : _level.things)
        if (t.type == "player1") {
            _camera.pos = t.pos;
            _camera.angle = radians(t.angle);
            break;
        }
    _camera.sector = _level.sectorAt(_camera.pos);
    if (_camera.sector != kNone)
        _camera.z = _level.sectors[size_t(_camera.sector)].floorZ + rules::kViewHeight;
    offerBackup();
}

Error Editor::save() {
    if (_mapName.empty())
        return Error::fail("no map is open");
    std::error_code ec;
    std::filesystem::create_directories(_content.project.folder(kMapsFolder), ec);
    keepSaves();
    if (Error e = saveMap(_content.project.mapFile(_mapName), _level, _content.textures)) {
        status("Not saved: " + e.message);
        return e;
    }
    _dirty = false;
    _changedAt.reset();
    std::filesystem::remove(backupFile(_mapName, "auto"), ec);
    if (Error e = saveScript()) {
        status("Saved " + _mapName + ", but not its script: " + e.message);
        return e;
    }
    _problems = checkMapInProject(_level, _content);
    const size_t errors = size_t(std::count_if(
        _problems.begin(), _problems.end(), [](const Problem &p) { return p.severity == Problem::Severity::kError; }));
    if (errors > 0)
        status("Saved " + _mapName + ", with " + std::to_string(errors) + " errors: F5 lists them.");
    else
        status("Saved " + _mapName + ".");
    return Error::success();
}

void Editor::change(const std::string &nudge) {
    _moving.reset();
    std::string what = nudge.empty() ? _wheelField : nudge;
    if (!what.empty()) {
        what += "|" + std::to_string(int(_mode));
        for (int i : _selection)
            what += " " + std::to_string(i);
    }
    // Nothing undone since the step it joins, or redo would bring back a map from before it.
    _joined =
        !what.empty() && what == _lastNudge && _now - _lastNudgeAt < kJoinNudges && !_undo.empty() && _redo.empty();
    _lastNudge = what;
    _lastNudgeAt = _now;
    if (_joined)
        return;
    _undo.push_back({_level, _mode, _selection});
    _undo.back().level.forgetBuilt();
    _oldestDropped.reset();
    if (_undo.size() > kUndoSteps) {
        _oldestDropped = std::move(_undo.front());
        _undo.erase(_undo.begin());
    }
    _redoDropped = std::move(_redo);
    _redo.clear();
}

void Editor::unchange() {
    _lastNudge.clear();
    if (_joined || _undo.empty())
        return;
    _undo.pop_back();
    if (_oldestDropped)
        _undo.insert(_undo.begin(), std::move(*_oldestDropped));
    _oldestDropped.reset();
    _redo = std::move(_redoDropped);
    _redoDropped.clear();
}

void Editor::changed() {
    _level.rebuild();
    _dirty = true;
    if (!_changedAt)
        _changedAt = _now;
    // What's selected may have gone.
    size_t count = 0;
    switch (_mode) {
    case Mode::kVertices:
        count = _level.vertices.size();
        break;
    case Mode::kWalls:
        count = _level.walls.size();
        break;
    case Mode::kSectors:
        count = _level.sectors.size();
        break;
    case Mode::kThings:
        count = _level.things.size();
        break;
    }
    for (auto it = _selection.begin(); it != _selection.end();)
        it = size_t(*it) >= count ? _selection.erase(it) : std::next(it);
    forgetGonePicks();
}

void Editor::forgetGonePicks() {
    const auto gone = [this](const Pick &p) {
        // A sprite's pick is its thing's index plus one.
        const size_t limit = p.kind == Pick::kSprite                              ? _level.things.size() + 1
                             : p.kind == Pick::kFloor || p.kind == Pick::kCeiling ? _level.sectors.size()
                                                                                  : _level.walls.size();
        return p.kind != Pick::kNothing && (p.index < 0 || size_t(p.index) >= limit ||
                                            (p.sector != kNone && size_t(p.sector) >= _level.sectors.size()));
    };
    if (gone(_picked))
        _picked = {};
    if (gone(_pick))
        _pick = {};
}

void Editor::undo() {
    _redoDropped.clear();
    _oldestDropped.reset();
    if (_undo.empty()) {
        status("Nothing to undo.");
        return;
    }
    _redo.push_back(current());
    restore(std::move(_undo.back()));
    _undo.pop_back();
    status("Undone.");
}

void Editor::redo() {
    _redoDropped.clear();
    _oldestDropped.reset();
    if (_redo.empty()) {
        status("Nothing to redo.");
        return;
    }
    _undo.push_back(current());
    restore(std::move(_redo.back()));
    _redo.pop_back();
    status("Redone.");
}

Editor::Step Editor::current() {
    Step s{std::move(_level), _mode, _selection};
    s.level.forgetBuilt();
    return s;
}

void Editor::restore(Step s) {
    _moving.reset();
    _lastNudge.clear();
    _level = std::move(s.level);
    _level.rebuild();
    _dirty = true;
    if (!_changedAt)
        _changedAt = _now;
    // The mode first: changing it clears the selection.
    if (_mode != s.mode)
        setMode(s.mode);
    _selection = std::move(s.selection);
    forgetGonePicks();
}

void Editor::setMode(Mode m) {
    if (_mode != m)
        _selection.clear();
    _mode = m;
    _tool = Tool::kSelect;
    _polygon.clear();
}

void Editor::select(int index, bool add) {
    if (!add) {
        _selection.clear();
        _clickOrder.clear();
    }
    if (index == kNone)
        return;
    if (add && _selection.contains(index)) {
        _selection.erase(index);
    } else {
        _selection.insert(index);
        std::erase(_clickOrder, index);
        _clickOrder.push_back(index);
    }
}

std::vector<int> Editor::selectedInOrder() const {
    std::vector<int> out;
    for (int i : _clickOrder)
        if (_selection.contains(i) && std::find(out.begin(), out.end(), i) == out.end())
            out.push_back(i);
    for (int i : _selection)
        if (std::find(out.begin(), out.end(), i) == out.end())
            out.push_back(i);
    return out;
}

void Editor::stairs(float step) {
    if (_mode != Mode::kSectors)
        return;
    change();
    std::string error;
    const auto flight = edit::buildStairs(_level, selectedInOrder(), step, _style.upper, _style.lower, error);
    if (flight.empty()) {
        unchange();
        status(error);
        return;
    }
    changed();
    status("Made " + several(flight.size() - 1, "step") + " of " + std::to_string(int(std::fabs(step))) + ", " +
           (step > 0 ? "up" : "down") + " from sector " + std::to_string(flight[0]) + ".");
}

void Editor::joinSelected() {
    if (_mode != Mode::kSectors)
        return;
    change();
    std::string error;
    const std::vector<int> order = selectedInOrder();
    const int joined = edit::joinSectors(_level, order, error);
    if (joined == kNone) {
        unchange();
        status(error);
        return;
    }
    changed();
    select(joined, false);
    status("Joined " + several(order.size(), "sector") + " into sector " + std::to_string(joined) + ".");
}

void Editor::splitAlong(Vec2 a, Vec2 b) {
    change();
    std::string error;
    const int made = edit::splitSector(_level, a, b, error);
    if (made == kNone) {
        unchange();
        status(error);
        return;
    }
    changed();
    // The new sector selected, and the tool kept for the next cut.
    setMode(Mode::kSectors);
    _tool = Tool::kCut;
    select(made, false);
    status("Split off sector " + std::to_string(made) + ", the part on the cut's left.");
}

void Editor::clearSelection() {
    _selection.clear();
    _clickOrder.clear();
}

void Editor::status(const std::string &text) {
    _status = text;
    _statusUntil = _now + 6000;
}

void Editor::deleteSelection() {
    if (_selection.empty()) {
        status("Nothing selected to delete.");
        return;
    }
    change();
    std::string error;
    int failed = 0;
    // From the highest index down, so the others keep theirs.
    std::vector<int> order(_selection.rbegin(), _selection.rend());
    switch (_mode) {
    case Mode::kVertices:
        failed = edit::deleteVertices(_level, order, error);
        break;
    case Mode::kWalls:
        failed = edit::deleteWalls(_level, order, error);
        break;
    case Mode::kSectors:
        for (int s : order)
            if (size_t(s) < _level.sectors.size())
                edit::deleteSector(_level, s, _style.wall);
        break;
    case Mode::kThings:
        for (int t : order)
            if (size_t(t) < _level.things.size())
                _level.things.erase(_level.things.begin() + t);
        break;
    }
    if (failed == int(order.size()) && failed > 0) {
        unchange();
        status(error);
        return;
    }
    _selection.clear();
    changed();
    status(failed > 0 ? "Deleted some; " + error : "Deleted.");
}

void Editor::insertAtCursor() {
    const Vec2 p = snapped(_cursor);
    if (_mode == Mode::kThings) {
        if (_level.sectorAt(p) == kNone) {
            status("Things go inside a sector.");
            return;
        }
        change();
        Thing t;
        t.type = _thingType;
        t.pos = p;
        _level.things.push_back(t);
        changed();
        _selection = {int(_level.things.size()) - 1};
        status("Placed a " + _content.things[_content.things.find(_thingType)].label + ".");
        return;
    }
    // Elsewhere: a vertex on the wall under the mouse.
    const int wall = nearestWall(_cursor, 10);
    if (wall == kNone) {
        status("Insert puts a vertex on the wall under the mouse, or a thing in Things mode.");
        return;
    }
    const Wall &w = _level.walls[size_t(wall)];
    float along = 0;
    Vec2 at = closestOnSegment(snapped(_cursor), _level.start(w), _level.end(w), &along);
    if (along <= 0.001f || along >= 0.999f) {
        status("That's the wall's end already.");
        return;
    }
    change();
    const int v = edit::splitWall(_level, wall, at);
    changed();
    setMode(Mode::kVertices);
    _selection = {v};
    status("Split the wall.");
}

edit::SectorStyle Editor::styleAt(Vec2 p) const {
    edit::SectorStyle style = _style;
    const int s = _level.sectorAt(p);
    if (s != kNone) {
        // Inside a sector: a platform or a pit in it, like it.
        const Sector &in = _level.sectors[size_t(s)];
        style.sector.floorZ = in.floorZ;
        style.sector.ceilZ = in.ceilZ;
        style.sector.floorTex = in.floorTex;
        style.sector.ceilTex = in.ceilTex;
        style.sector.light = in.light;
        style.sector.tint = in.tint;
        style.sector.fog = in.fog;
    }
    style.sector.tag = 0;
    style.sector.flags = 0;
    style.sector.lightFx = LightFx::kNone;
    style.sector.damage = 0;
    return style;
}

void Editor::finishPolygon() {
    if (_polygon.size() < 3) {
        status("A sector needs three corners at least.");
        return;
    }
    Vec2 mid;
    for (Vec2 p : _polygon)
        mid = mid + p;
    mid = mid * (1.0f / float(_polygon.size()));
    change();
    std::string error;
    const int s = edit::drawSector(_level, _polygon, styleAt(mid), error);
    if (s == kNone) {
        unchange();
        status("Can't make that sector: " + error);
        return;
    }
    _polygon.clear();
    _tool = Tool::kSelect;
    _mode = Mode::kSectors;
    changed();
    _selection = {s};
    status("Made sector " + std::to_string(s) + ".");
}

void Editor::runChecks() {
    rereadScript();
    _problems = checkMapInProject(_level, _content);
    _popup = Popup::kChecks;
    _scroll = 0;
    if (_problems.empty())
        status("No problems found.");
}

void Editor::jumpTo(Vec2 at, float zoomTo) {
    _centre = at;
    if (zoomTo > 0)
        _zoom = zoomTo;
    _3d = false;
}

bool Editor::surfacePicked(const Pick &p) const {
    if ((p.kind != Pick::kFloor && p.kind != Pick::kCeiling) || p.index == kNone)
        return false;
    // The renderer draws the water's surface as the floor from above it, and the ceiling from below.
    const Sector &s = _level.sectors[size_t(p.index)];
    return s.water() && (p.kind == Pick::kFloor) == (_camera.z >= s.waterZ);
}

void Editor::rereadScript() {
    // The script page's text, saved or not, is what's checked and played; else what's in its file, which may have
    // been changed in another editor since.
    if (scriptUnsaved())
        _level.script = _script.text();
    else if (hasMap())
        _level.script = readScript(_content.project.mapFile(_mapName));
}

void Editor::testPlay(bool fromCamera) {
    rereadScript();
    _problems = checkMapInProject(_level, _content);
    bool start = false;
    for (const Thing &t : _level.things)
        start |= t.type == "player1";
    if (!start && !fromCamera) {
        status("Place a Player 1 Start first, or test from the 3D view's camera (Shift+F9).");
        return;
    }
    _testFrom.reset();
    if (fromCamera) {
        if (_level.sectorAt(_camera.pos) == kNone) {
            status("The 3D view's camera is outside the map.");
            return;
        }
        _testFrom = _camera;
    }
    _sys.setTextInput(false);
    _request = Request::kTestPlay;
}

void Editor::resume() {
    _looking = false;
    _sys.setRelativeMouse(false);
    _sys.setMouseCursorVisible(true);
    // The window holds the pointer only while the right button looks around in 3D.
    _sys.setMouseConfinementAllowed(false);
    for (bool &k : _keys3D)
        k = false;
    _lastMillis = 0;
}

void Editor::leave(Request then) {
    if (!unsaved()) {
        _request = then;
        return;
    }
    confirm(
        "Save the changes to " + _mapName + " first?",
        [this, then] {
            if (!save())
                _request = then;
        },
        [this, then] {
            _dirty = false;
            _script.saved();
            _request = then;
        });
}

void Editor::copyProperties() {
    // In 3D, the texture under the mouse when it was clicked; and, there as from above, the settings of what's selected.
    std::string copied;
    if (_3d && _picked.kind != Pick::kNothing && _picked.kind != Pick::kSprite) {
        const Pick &p = _picked;
        if (p.kind == Pick::kFloor || p.kind == Pick::kCeiling) {
            const Sector &s = _level.sectors[size_t(p.index)];
            _clip.texture = surfacePicked(p) ? s.waterTex : p.kind == Pick::kFloor ? s.floorTex : s.ceilTex;
        } else {
            const Wall &w = _level.walls[size_t(p.index)];
            const Side &side = p.backSide ? w.backSide : w.frontSide;
            _clip.texture = p.kind == Pick::kUpper ? side.upper : p.kind == Pick::kLower ? side.lower : side.middle;
        }
        copied = "the texture " + _content.textures.name(_clip.texture);
    }
    const auto also = [&copied](const std::string &what) { copied += (copied.empty() ? "" : " and ") + what; };
    if (!_selection.empty()) {
        const int i = *_selection.begin();
        switch (_mode) {
        case Mode::kSectors:
            _clip.sector = true;
            _clip.sectorValue = _level.sectors[size_t(i)];
            also("sector " + std::to_string(i) + "'s settings");
            break;
        case Mode::kWalls:
            _clip.wall = true;
            _clip.wallValue = _level.walls[size_t(i)];
            also("wall " + std::to_string(i) + "'s settings");
            break;
        case Mode::kThings:
            _clip.thing = true;
            _clip.thingValue = _level.things[size_t(i)];
            also("thing " + std::to_string(i) + "'s settings");
            break;
        case Mode::kVertices:
            break;
        }
    }
    if (copied.empty())
        status(_mode == Mode::kVertices && !_selection.empty() ? "A vertex has no settings to copy."
                                                               : "Select something to copy its settings.");
    else
        status("Copied " + copied + ".");
}

void Editor::pasteProperties(bool everything) {
    if (!everything && _3d && _picked.kind != Pick::kNothing && _picked.kind != Pick::kSprite) {
        if (_clip.texture == kNone) {
            status("Copy a texture first (Ctrl+C on a surface).");
            return;
        }
        change();
        const Pick &p = _picked;
        if (surfacePicked(p))
            _level.sectors[size_t(p.index)].waterTex = _clip.texture;
        else if (p.kind == Pick::kFloor)
            _level.sectors[size_t(p.index)].floorTex = _clip.texture;
        else if (p.kind == Pick::kCeiling)
            _level.sectors[size_t(p.index)].ceilTex = _clip.texture;
        else {
            Wall &w = _level.walls[size_t(p.index)];
            Side &side = p.backSide ? w.backSide : w.frontSide;
            (p.kind == Pick::kUpper ? side.upper : p.kind == Pick::kLower ? side.lower : side.middle) = _clip.texture;
        }
        changed();
        status("Pasted " + _content.textures.name(_clip.texture) + ".");
        return;
    }
    if (_selection.empty()) {
        status("Select something to paste settings onto.");
        return;
    }
    const bool can = (_mode == Mode::kSectors && _clip.sector) || (_mode == Mode::kWalls && _clip.wall) ||
                     (_mode == Mode::kThings && _clip.thing);
    if (!can) {
        status("Nothing of this kind copied.");
        return;
    }
    change();
    for (int i : _selection) {
        if (_mode == Mode::kSectors) {
            edit::pasteSector(_level.sectors[size_t(i)], _clip.sectorValue, everything);
        } else if (_mode == Mode::kWalls) {
            edit::pasteWall(_level.walls[size_t(i)], _clip.wallValue, everything);
        } else {
            // A thing's look is its kind.
            Thing &t = _level.things[size_t(i)];
            const Thing &c = _clip.thingValue;
            t.type = c.type;
            if (everything) {
                t.angle = c.angle;
                t.flags = c.flags;
                t.tag = c.tag;
            }
        }
    }
    changed();
    const char *kind = _mode == Mode::kSectors ? "sector" : _mode == Mode::kWalls ? "wall" : "thing";
    status(std::string(everything ? "Pasted everything onto " : "Pasted the look onto ") +
           several(_selection.size(), kind) + ".");
}

void Editor::alignFrom(edit::SideRef side, edit::Part part, bool matchY) {
    // Lined up on a copy, so that nothing lined up leaves the undo and redo steps as they were.
    Level next = _level;
    const std::vector<edit::SideRef> reached = edit::alignAcross(next, side, part, _content.textures, matchY);
    if (reached.size() < 2) {
        status(reached.empty() ? "That part has no texture to line up." : "No wall joins this one with its texture.");
        return;
    }
    change();
    _level = std::move(next);
    changed();
    status("Lined the texture up across " + several(reached.size() - 1, "more wall") + ".");
}

void Editor::alignSelected(bool back, bool matchY) {
    // One wall: as far as the texture goes. More: only across them, each run of them from its lowest numbered.
    const std::set<int> only = _selection.size() > 1 ? _selection : std::set<int>{};
    std::set<int> done;
    size_t lined = 0;
    Level next = _level;
    for (int wi : _selection) {
        const edit::SideRef from{wi, back};
        const std::optional<edit::Part> part = edit::shownPart(next, from, _content.textures);
        if (done.contains(wi) || !part)
            continue;
        const std::vector<edit::SideRef> reached =
            edit::alignAcross(next, from, *part, _content.textures, matchY, only);
        for (const edit::SideRef &s : reached)
            done.insert(s.wall);
        lined += reached.empty() ? 0 : reached.size() - 1;
    }
    if (lined == 0) {
        status("No wall joins these with its texture.");
        return;
    }
    change();
    _level = std::move(next);
    changed();
    status("Lined the texture up across " + several(lined, "more wall") + ".");
}

void Editor::replaceTexture(int from, bool inSelection) {
    if (from == kNone) {
        chooseTexture(
            [this, inSelection](int tex) {
                if (tex == kNone)
                    status("(none) can't be replaced: choose a texture.");
                else
                    replaceTexture(tex, inSelection);
            },
            _mode == Mode::kSectors, "Replace which texture?", true);
        return;
    }
    const std::string name = _content.textures.name(from);
    chooseTexture(
        [this, from, inSelection, name](int to) {
            if (to == kNone || to == from) {
                status(to == kNone ? "A texture can't be replaced with (none)." : "That's the same texture.");
                return;
            }
            edit::TextureScope scope;
            if (inSelection) {
                scope.wholeMap = false;
                if (_mode == Mode::kWalls)
                    scope.walls = _selection;
                else if (_mode == Mode::kSectors)
                    scope.sectors = _selection;
            }
            Level next = _level;
            const edit::Replaced r = edit::replaceTexture(next, from, to, scope);
            const std::string where = inSelection ? " in the selection." : ".";
            if (r.walls + r.sectors == 0) {
                status("No " + name + " to replace" + where);
                return;
            }
            change();
            _level = std::move(next);
            changed();
            status("Replaced " + name + " with " + _content.textures.name(to) + " on " +
                   several(size_t(r.walls), "wall") + " and " + several(size_t(r.sectors), "sector") + where);
        },
        _mode == Mode::kSectors, "Replace " + name + " with");
}

void Editor::selectUsing(bool sectors) {
    chooseTexture(
        [this, sectors](int tex) {
            if (tex == kNone) {
                status("Choose a texture: (none) selects nothing.");
                return;
            }
            const std::vector<int> found = sectors ? edit::sectorsUsing(_level, tex) : edit::wallsUsing(_level, tex);
            const std::string name = _content.textures.name(tex);
            if (found.empty()) {
                status(std::string(sectors ? "No sector has " : "No wall has ") + name + ".");
                return;
            }
            setMode(sectors ? Mode::kSectors : Mode::kWalls);
            _selection = std::set<int>(found.begin(), found.end());
            status(several(found.size(), sectors ? "sector" : "wall") + (found.size() == 1 ? " has " : " have ") +
                   name + ".");
        },
        sectors, sectors ? "Select the sectors with" : "Select the walls with", true);
}

void Editor::reshape(const edit::Reshape &r) {
    if (_selection.empty() || (_mode != Mode::kSectors && _mode != Mode::kThings)) {
        status("Select sectors or things to turn, mirror or scale.");
        return;
    }
    const std::vector<int> chosen(_selection.begin(), _selection.end());
    Box box;
    if (_mode == Mode::kSectors)
        for (int s : chosen)
            for (int w : _level.sectors[size_t(s)].walls) {
                box.add(_level.vertices[size_t(_level.walls[size_t(w)].v1)]);
                box.add(_level.vertices[size_t(_level.walls[size_t(w)].v2)]);
            }
    else
        for (int t : chosen)
            box.add(_level.things[size_t(t)].pos);
    const Vec2 about = edit::middleOnGrid(box, _snap ? _grid : 1);
    change();
    std::string error;
    if (_mode == Mode::kThings) {
        if (!edit::reshapeThings(_level, chosen, about, r, error)) {
            unchange();
            status(error);
            return;
        }
        changed();
        status("Reshaped " + several(chosen.size(), "thing") + ".");
        return;
    }
    const std::vector<int> moved = edit::reshapeSectors(_level, chosen, about, r, error);
    if (moved.empty()) {
        unchange();
        status(error);
        return;
    }
    status("Reshaped " + several(chosen.size(), "sector") + ".");
    joinDropped(moved);
    changed();
}

void Editor::grade(edit::Graded what) {
    if (_mode != Mode::kSectors)
        return;
    change();
    std::string error;
    const std::vector<int> order = selectedInOrder();
    if (!edit::gradient(_level, order, what, error)) {
        unchange();
        status(error);
        return;
    }
    changed();
    const char *name = what == edit::Graded::kLight ? "Light" : what == edit::Graded::kFloor ? "Floors" : "Ceilings";
    status(std::string(name) + " spread from sector " + std::to_string(order.front()) + " to sector " +
           std::to_string(order.back()) + ".");
}

void Editor::selectLike(edit::Same same) {
    if (_selection.empty())
        return;
    const int first = selectedInOrder().front();
    std::vector<int> found;
    if (_mode == Mode::kThings)
        found = edit::thingsLike(_level, first, same);
    else if (_mode == Mode::kWalls)
        found = edit::wallsLike(_level, first, same);
    else if (_mode == Mode::kSectors)
        found = edit::sectorsLike(_level, first, same);
    else
        return;
    _selection = std::set<int>(found.begin(), found.end());
    _clickOrder = {first};
    const char *kind = _mode == Mode::kThings ? "thing" : _mode == Mode::kWalls ? "wall" : "sector";
    status("Selected " + several(found.size(), kind) + " like " + kind + " " + std::to_string(first) + ".");
}

void Editor::findTag(int tag) {
    const edit::Tagged found = edit::withTag(_level, tag);
    const std::pair<Mode, const std::vector<int> *> modes[] = {
        {Mode::kSectors, &found.sectors}, {Mode::kWalls, &found.walls}, {Mode::kThings, &found.things}};
    const std::vector<int> *in = nullptr;
    for (const auto &[mode, list] : modes)
        if (mode == _mode && !list->empty())
            in = list;
    for (const auto &[mode, list] : modes)
        if (!in && !list->empty()) {
            setMode(mode);
            in = list;
        }
    if (!in) {
        status("Nothing has tag " + std::to_string(tag) + ".");
        return;
    }
    _selection = std::set<int>(in->begin(), in->end());
    Box box;
    for (int i : *in) {
        if (_mode == Mode::kThings) {
            box.add(_level.things[size_t(i)].pos);
        } else if (_mode == Mode::kWalls) {
            box.add(_level.vertices[size_t(_level.walls[size_t(i)].v1)]);
            box.add(_level.vertices[size_t(_level.walls[size_t(i)].v2)]);
        } else {
            box.add(_level.sectors[size_t(i)].bounds.min);
            box.add(_level.sectors[size_t(i)].bounds.max);
        }
    }
    jumpTo((box.min + box.max) * 0.5f);
    const size_t others = found.sectors.size() + found.walls.size() + found.things.size() - in->size();
    const char *kind = _mode == Mode::kThings ? "thing" : _mode == Mode::kWalls ? "wall" : "sector";
    status(several(in->size(), kind) + " with tag " + std::to_string(tag) +
           (others ? ", and " + std::to_string(others) + " more in the other modes." : "."));
}

std::filesystem::path Editor::backupFile(const std::string &map, const std::string &which) const {
    return _content.project.folder(kBackupsFolder) / (map + "-" + which + ".smap");
}

void Editor::keepSaves() {
    std::error_code ec;
    const auto file = _content.project.mapFile(_mapName);
    if (!std::filesystem::is_regular_file(file, ec))
        return;
    std::filesystem::create_directories(_content.project.folder(kBackupsFolder), ec);
    for (int n = kBackupsKept; n > 1; --n)
        std::filesystem::rename(backupFile(_mapName, std::to_string(n - 1)), backupFile(_mapName, std::to_string(n)),
                                ec);
    std::filesystem::copy_file(file, backupFile(_mapName, "1"), std::filesystem::copy_options::overwrite_existing, ec);
}

void Editor::backUp() {
    if (!hasMap() || !_dirty || !_changedAt || _now - *_changedAt < kBackUpAfter)
        return;
    std::error_code ec;
    std::filesystem::create_directories(_content.project.folder(kBackupsFolder), ec);
    _changedAt.reset();
    if (Error e = saveMap(backupFile(_mapName, "auto"), _level, _content.textures))
        status("Not backed up: " + e.message);
}

namespace {

// The largest tracing picture read, either way: one of 8192 by 8192 is 256 MB as RGBA.
constexpr int kMostTracingPixels = 8192;

std::string settingText(float v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.6g", double(v));
    return buf;
}

float settingNumber(const std::string &s, float fallback) {
    char *end = nullptr;
    const float v = std::strtof(s.c_str(), &end);
    return end == s.c_str() || !std::isfinite(v) ? fallback : v;
}

} // namespace

void Editor::loadTracing() {
    _tracing = {};
    _tracingImage = {};
    Config ini;
    if (ini.load(_content.project.folder(kTracingFolder) / "tracing.ini"))
        return;
    const std::string &m = _mapName;
    _tracing.file = ini.get(m, "image");
    _tracing.left = settingNumber(ini.get(m, "left"), 0);
    _tracing.top = settingNumber(ini.get(m, "top"), 0);
    _tracing.scale = std::clamp(settingNumber(ini.get(m, "scale"), 1), kMinTracingScale, kMaxTracingScale);
    _tracing.opacity = std::clamp(int(settingNumber(ini.get(m, "opacity"), 50)), 0, 100);
    _tracing.shown = ini.get(m, "shown", "yes") != "no";
    if (!_tracing.file.empty())
        readTracingImage();
}

void Editor::saveTracing() {
    const auto folder = _content.project.folder(kTracingFolder);
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    Config ini;
    if (Error e = ini.load(folder / "tracing.ini")) {
        status("Can't keep the tracing picture's settings: " + e.message);
        return;
    }
    const std::string &m = _mapName;
    if (_tracing.file.empty()) {
        ini.removeSection(m);
    } else {
        ini.set(m, "image", _tracing.file);
        ini.set(m, "left", settingText(_tracing.left));
        ini.set(m, "top", settingText(_tracing.top));
        ini.set(m, "scale", settingText(_tracing.scale));
        ini.set(m, "opacity", std::to_string(_tracing.opacity));
        ini.set(m, "shown", _tracing.shown ? "yes" : "no");
    }
    if (Error e = ini.save())
        status("Can't keep the tracing picture's settings: " + e.message);
}

bool Editor::readTracingImage() {
    _tracingImage = {};
    const std::string &name = _tracing.file;
    // A name, not a path: the picture is one in the tracing folder.
    if (name.empty() || name.find_first_of("/\\:") != std::string::npos || name == "." || name == "..") {
        status("Give the name of a picture in the project's " + std::string(kTracingFolder) + " folder.");
        return false;
    }
    std::ifstream in(_content.project.folder(kTracingFolder) / name, std::ios::binary);
    const std::vector<uint8_t> data{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (!in.good() && !in.eof()) {
        status("Can't read " + name + " in the " + std::string(kTracingFolder) + " folder.");
        return false;
    }
    if (data.empty()) {
        status("There's no picture " + name + " in the " + std::string(kTracingFolder) + " folder.");
        return false;
    }
    image::Image img;
    if (Error e = image::decode(data, img)) {
        status("Can't read " + name + ": " + e.message);
        return false;
    }
    if (img.w > kMostTracingPixels || img.h > kMostTracingPixels) {
        status(name + " is too large to trace: " + std::to_string(kMostTracingPixels) + " pixels across at most.");
        return false;
    }
    _tracingImage = std::move(img);
    return true;
}

void Editor::curveSelected() {
    if (_mode != Mode::kWalls || _selection.empty())
        return;
    change();
    std::set<int> pieces;
    for (const int wi : std::vector<int>(_selection.begin(), _selection.end())) {
        std::string error;
        const std::vector<int> walls = edit::curveWall(_level, wi, _curvePieces, _curveBulge, error);
        if (walls.empty()) {
            unchange();
            status("Can't curve wall " + std::to_string(wi) + ": " + error);
            return;
        }
        pieces.insert(walls.begin(), walls.end());
    }
    changed();
    _selection = pieces;
    _clickOrder.clear();
    status("Curved into " + std::to_string(pieces.size()) + " walls.");
}

void Editor::offerBackup() {
    std::error_code ec;
    const auto backup = backupFile(_mapName, "auto");
    const auto file = _content.project.mapFile(_mapName);
    if (!std::filesystem::is_regular_file(backup, ec))
        return;
    if (std::filesystem::is_regular_file(file, ec) &&
        std::filesystem::last_write_time(backup, ec) <= std::filesystem::last_write_time(file, ec))
        return;
    const std::string name = _mapName;
    confirm("A backup of " + name + " has changes that were never saved. Open it?",
            [this, backup, name] {
                Level level;
                if (Error e = loadMap(backup, _content.textures, level)) {
                    status("Can't open the backup: " + e.message);
                    return;
                }
                change();
                _level = std::move(level);
                _selection.clear();
                changed();
                status("Opened the backup of " + name + ": save to keep it, as the map's file is still as it was.");
            },
            {});
}

} // namespace reluva::strata
