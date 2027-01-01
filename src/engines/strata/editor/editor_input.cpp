// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's mouse and keys (docs/engines/strata/systems/editor.md has them all).

#include "engines/strata/editor/editor.h"

#include "engines/strata/game/world_rules.h"

#include <algorithm>
#include <cmath>

namespace reluva::strata {

namespace {

constexpr float kPickPixels = 9; // how near the mouse has to be to a vertex, wall or thing to pick it

bool ctrl(const Event &e) {
    return (e.mods & keymod::kCtrl) != 0;
}

bool shift(const Event &e) {
    return (e.mods & keymod::kShift) != 0;
}

} // namespace

bool Editor::inMapView(int x, int y) const {
    return x >= 0 && x < _w - _panelW && y >= _toolbarH && y < _h - _statusH;
}

Vec2 Editor::toMap(float sx, float sy) const {
    const float cx = float(_w - _panelW) / 2;
    const float cy = float(_toolbarH + (_h - _statusH)) / 2;
    return {_centre.x + (sx - cx) / _zoom, _centre.y - (sy - cy) / _zoom};
}

Vec2 Editor::toScreen(Vec2 p) const {
    const float cx = float(_w - _panelW) / 2;
    const float cy = float(_toolbarH + (_h - _statusH)) / 2;
    return {cx + (p.x - _centre.x) * _zoom, cy - (p.y - _centre.y) * _zoom};
}

Vec2 Editor::onWall(Vec2 p) const {
    const int v = nearestVertex(p, kPickPixels, {});
    if (v != kNone)
        return _level.vertices[size_t(v)];
    const int w = nearestWall(p, kPickPixels);
    if (w == kNone)
        return snapped(p);
    // On the grid, where the grid crosses the wall near enough.
    const Wall &wall = _level.walls[size_t(w)];
    const Vec2 grid = snapped(p);
    const Vec2 onGrid = closestOnSegment(grid, _level.start(wall), _level.end(wall));
    return length(onGrid - grid) < edit::kMerge ? onGrid : closestOnSegment(p, _level.start(wall), _level.end(wall));
}

Vec2 Editor::snapped(Vec2 p, const std::vector<int> &skip) const {
    // An existing vertex near the mouse wins over the grid.
    const int v = nearestVertex(p, kPickPixels, skip);
    if (v != kNone)
        return _level.vertices[size_t(v)];
    if (!_snap)
        return {std::round(p.x), std::round(p.y)};
    const float g = float(_grid);
    return {std::round(p.x / g) * g, std::round(p.y / g) * g};
}

int Editor::nearestVertex(Vec2 p, float pixels, const std::vector<int> &skip) const {
    int best = kNone;
    float bestD = pixels / _zoom;
    for (size_t i = 0; i < _level.vertices.size(); ++i) {
        if (std::find(skip.begin(), skip.end(), int(i)) != skip.end())
            continue;
        const float d = length(_level.vertices[i] - p);
        if (d < bestD) {
            bestD = d;
            best = int(i);
        }
    }
    return best;
}

int Editor::nearestWall(Vec2 p, float pixels) const {
    int best = kNone;
    float bestD = pixels / _zoom;
    for (size_t i = 0; i < _level.walls.size(); ++i) {
        const Wall &w = _level.walls[i];
        const float d = distanceToSegment(p, _level.start(w), _level.end(w));
        if (d < bestD) {
            bestD = d;
            best = int(i);
        }
    }
    return best;
}

void Editor::setSkill(int skill, bool only) {
    _testSkill = std::clamp(skill, 0, kSkills - 1);
    _skillOnly = only;
    // A thing hidden now isn't left selected, for a key to change unseen.
    if (_mode == Mode::kThings)
        std::erase_if(_selection, [this](int i) { return !shown(_level.things[size_t(i)]); });
}

bool Editor::shown(const Thing &t) const {
    return !_skillOnly || (t.flags & skillFlag(_testSkill)) != 0;
}

int Editor::nearestThing(Vec2 p, float pixels) const {
    int best = kNone;
    float bestD = 1e9f;
    for (size_t i = 0; i < _level.things.size(); ++i) {
        const Thing &t = _level.things[i];
        if (!shown(t))
            continue;
        const int def = _content.things.find(t.type);
        const float r = std::max(def == kNone ? 16.0f : _content.things[def].radius, pixels / _zoom);
        const float d = length(t.pos - p);
        if (d < r && d < bestD) {
            bestD = d;
            best = int(i);
        }
    }
    return best;
}

int Editor::hovered() const {
    if (!inMapView(int(_mouseX), int(_mouseY)))
        return kNone;
    switch (_mode) {
    case Mode::kVertices:
        return nearestVertex(_cursor, kPickPixels);
    case Mode::kWalls:
        return nearestWall(_cursor, kPickPixels);
    case Mode::kSectors:
        return _level.sectorAt(_cursor);
    case Mode::kThings:
        return nearestThing(_cursor, kPickPixels);
    }
    return kNone;
}

void Editor::boxSelect(Vec2 a, Vec2 b, bool add) {
    Box box;
    box.add(a);
    box.add(b);
    if (!add)
        _selection.clear();
    auto inside = [&](Vec2 p) { return box.contains(p, 0); };
    switch (_mode) {
    case Mode::kVertices:
        for (size_t i = 0; i < _level.vertices.size(); ++i)
            if (inside(_level.vertices[i]))
                _selection.insert(int(i));
        break;
    case Mode::kWalls:
        for (size_t i = 0; i < _level.walls.size(); ++i)
            if (inside(_level.start(_level.walls[i])) && inside(_level.end(_level.walls[i])))
                _selection.insert(int(i));
        break;
    case Mode::kSectors:
        for (size_t i = 0; i < _level.sectors.size(); ++i) {
            const Box &sb = _level.sectors[i].bounds;
            if (!sb.empty() && inside(sb.min) && inside(sb.max))
                _selection.insert(int(i));
        }
        break;
    case Mode::kThings:
        for (size_t i = 0; i < _level.things.size(); ++i)
            if (inside(_level.things[i].pos) && shown(_level.things[i]))
                _selection.insert(int(i));
        break;
    }
}

void Editor::startDrag(Vec2 at) {
    _drag = {};
    _drag.active = true;
    _drag.start = at;
    _drag.now = at;
    std::set<int> vertices;
    switch (_mode) {
    case Mode::kVertices:
        vertices = _selection;
        break;
    case Mode::kWalls:
        for (int w : _selection) {
            vertices.insert(_level.walls[size_t(w)].v1);
            vertices.insert(_level.walls[size_t(w)].v2);
        }
        break;
    case Mode::kSectors:
        for (int s : _selection)
            for (int w : _level.sectors[size_t(s)].walls) {
                vertices.insert(_level.walls[size_t(w)].v1);
                vertices.insert(_level.walls[size_t(w)].v2);
            }
        // What stands in the sectors goes with them.
        for (size_t i = 0; i < _level.things.size(); ++i) {
            const int s = _level.sectorAt(_level.things[i].pos);
            if (s != kNone && _selection.contains(s)) {
                _drag.things.push_back(int(i));
                _drag.thingFrom.push_back(_level.things[i].pos);
            }
        }
        break;
    case Mode::kThings:
        for (int t : _selection) {
            _drag.things.push_back(t);
            _drag.thingFrom.push_back(_level.things[size_t(t)].pos);
        }
        break;
    }
    for (int v : vertices) {
        _drag.vertices.push_back(v);
        _drag.vertexFrom.push_back(_level.vertices[size_t(v)]);
    }
    change();
}

void Editor::cancelDrag() {
    if (!_drag.box) {
        for (size_t i = 0; i < _drag.vertices.size(); ++i)
            _level.vertices[size_t(_drag.vertices[i])] = _drag.vertexFrom[i];
        for (size_t i = 0; i < _drag.things.size(); ++i)
            _level.things[size_t(_drag.things[i])].pos = _drag.thingFrom[i];
        _level.rebuild();
        unchange();
    }
    _drag = {};
    status("Left as it was.");
}

void Editor::event(const Event &e) {
    if (e.type == EventType::kMouseMove) {
        _mouseX = float(e.mouseX);
        _mouseY = float(e.mouseY);
    }
    // A click away from a field being typed into puts in what was typed, as Enter does, and goes on.
    if (_typing && _popup == Popup::kNone && e.type == EventType::kMouseDown) {
        const Typing t = *_typing;
        _typing.reset();
        _sys.setTextInput(false);
        t.apply(t.text);
    }
    if (_scripting && _popup == Popup::kNone && !_typing) {
        scriptEvent(e);
        return;
    }
    if (_typing || _popup != Popup::kNone) {
        if (e.type == EventType::kTextInput) {
            if (_typing) {
                _typing->text += e.text;
            } else {
                _filter += e.text;
                _scroll = 0; // a new filter's list starts at its top; a field typed in stays where it is
            }
        } else if (e.type == EventType::kKeyDown) {
            popupKey(e);
        } else if (e.type == EventType::kMouseDown && e.button == MouseButton::kLeft) {
            for (auto it = _hits.rbegin(); it != _hits.rend(); ++it)
                if (e.mouseX >= it->x && e.mouseY >= it->y && e.mouseX < it->x + it->w && e.mouseY < it->y + it->h &&
                    it->click) {
                    const auto fn = it->click;
                    fn();
                    return;
                }
        } else if (e.type == EventType::kMouseWheel) {
            _scroll = std::max(0, _scroll - e.wheelY * 3);
        }
        return;
    }
    switch (e.type) {
    case EventType::kMouseDown:
        if (e.button == MouseButton::kLeft)
            for (auto it = _hits.rbegin(); it != _hits.rend(); ++it)
                if (e.mouseX >= it->x && e.mouseY >= it->y && e.mouseX < it->x + it->w && e.mouseY < it->y + it->h &&
                    it->click) {
                    const auto fn = it->click;
                    fn();
                    return;
                }
        if (inMapView(e.mouseX, e.mouseY))
            mouseDown(e);
        break;
    case EventType::kMouseUp:
        mouseUp(e);
        break;
    case EventType::kMouseMove:
        mouseMove(e);
        break;
    case EventType::kMouseWheel:
        for (const Hit &h : _hits)
            if (e.mouseX >= h.x && e.mouseY >= h.y && e.mouseX < h.x + h.w && e.mouseY < h.y + h.h && h.wheel) {
                _wheelField = h.field;
                h.wheel(e.wheelY > 0 ? 1 : -1);
                _wheelField.clear();
                return;
            }
        if (e.mouseX >= _w - _panelW) {
            _panelScroll = std::max(0, _panelScroll - e.wheelY * 2);
            return;
        }
        if (!_3d && inMapView(e.mouseX, e.mouseY)) {
            // About the mouse: the point under it stays there.
            const Vec2 before = toMap(float(e.mouseX), float(e.mouseY));
            _zoom = std::clamp(_zoom * (e.wheelY > 0 ? 1.25f : 0.8f), 0.02f, 16.0f);
            const Vec2 after = toMap(float(e.mouseX), float(e.mouseY));
            _centre = _centre + (before - after);
        }
        break;
    case EventType::kKeyDown:
        // The drag holds vertex and thing numbers: the map mustn't change under it.
        if (_drag.active) {
            if (e.key == key::kEscape)
                cancelDrag();
            break;
        }
        if (_3d)
            key3D(e);
        else
            keyDown(e);
        break;
    case EventType::kKeyUp: {
        const uint32_t k = e.key;
        if (k == 'w' || k == key::kUp)
            _keys3D[0] = false;
        if (k == 's' || k == key::kDown)
            _keys3D[1] = false;
        if (k == 'a')
            _keys3D[2] = false;
        if (k == 'd')
            _keys3D[3] = false;
        if (k == key::kSpace)
            _keys3D[4] = false;
        if (k == 'c')
            _keys3D[5] = false;
        break;
    }
    case EventType::kFocusLost:
        for (bool &k : _keys3D)
            k = false;
        break;
    default:
        break;
    }
}

void Editor::mouseDown(const Event &e) {
    if (_3d) {
        if (e.button == MouseButton::kRight) {
            _looking = true;
            _sys.setRelativeMouse(true);
            _sys.setMouseCursorVisible(false);
            _sys.setMouseConfinementAllowed(true);
        } else if (e.button == MouseButton::kLeft) {
            _picked = _pick;
            // The panel shows what was clicked, as if picked from above.
            switch (_pick.kind) {
            case Pick::kUpper:
            case Pick::kMiddle:
            case Pick::kLower:
                _mode = Mode::kWalls;
                _selection = {_pick.index};
                break;
            case Pick::kFloor:
            case Pick::kCeiling:
                _mode = Mode::kSectors;
                _selection = {_pick.index};
                break;
            case Pick::kSprite:
                _mode = Mode::kThings;
                _selection = {_pick.index - 1};
                break;
            case Pick::kNothing:
                _selection.clear();
                break;
            }
        }
        return;
    }
    if (e.button == MouseButton::kRight || e.button == MouseButton::kMiddle) {
        if (e.button == MouseButton::kRight && _tool == Tool::kPolygon && !_polygon.empty()) {
            _polygon.pop_back();
            return;
        }
        _panning = true;
        _panFromX = float(e.mouseX);
        _panFromY = float(e.mouseY);
        _panFromCentre = _centre;
        return;
    }
    if (e.button != MouseButton::kLeft)
        return;
    const Vec2 at = clampToMap(toMap(float(e.mouseX), float(e.mouseY)));
    _cursor = at;
    if (_tool == Tool::kPolygon) {
        const Vec2 p = snapped(at);
        if (_polygon.size() >= 3 && length(p - _polygon[0]) * _zoom < kPickPixels) {
            finishPolygon();
            return;
        }
        if (_polygon.empty() || length(p - _polygon.back()) > 0.5f)
            _polygon.push_back(p);
        return;
    }
    if (_tool == Tool::kMeasure || _tool == Tool::kCut) {
        const Vec2 p = _tool == Tool::kCut ? onWall(at) : snapped(at);
        _measure = {p, p};
        _measuring = true;
        return;
    }
    if (_tool == Tool::kRectangle || _tool == Tool::kShape) {
        _drag = {};
        _drag.active = true;
        _drag.box = true;
        _drag.start = snapped(at);
        _drag.now = _drag.start;
        return;
    }
    if (e.clicks >= 2 && (_mode == Mode::kThings || _mode == Mode::kVertices)) {
        if (hovered() == kNone || _mode == Mode::kVertices) {
            insertAtCursor();
            return;
        }
    }
    const int h = hovered();
    if (h == kNone) {
        if (!shift(e))
            _selection.clear();
        _drag = {};
        _drag.active = true;
        _drag.box = true;
        _drag.start = at;
        _drag.now = at;
        return;
    }
    if (shift(e)) {
        select(h, true);
        return;
    }
    // On the one thing selected already (as a sector just drawn is), it's still the first clicked.
    if (!_selection.contains(h) || _selection.size() == 1)
        select(h, false);
    startDrag(snapped(at));
}

void Editor::mouseUp(const Event &e) {
    if (e.button == MouseButton::kRight && _looking) {
        _looking = false;
        _sys.setRelativeMouse(false);
        _sys.setMouseCursorVisible(true);
        _sys.setMouseConfinementAllowed(false);
        return;
    }
    if (e.button == MouseButton::kRight || e.button == MouseButton::kMiddle) {
        _panning = false;
        return;
    }
    if (e.button == MouseButton::kLeft && _tool == Tool::kCut && _measuring && _measure) {
        const auto [a, b] = *_measure;
        _measure.reset();
        _measuring = false;
        if (length(b - a) >= 1)
            splitAlong(a, b);
        return;
    }
    if (e.button == MouseButton::kLeft)
        _measuring = false;
    if (e.button != MouseButton::kLeft || !_drag.active)
        return;
    const Drag d = _drag;
    _drag = {};
    if (_tool == Tool::kRectangle && d.box) {
        if (std::fabs(d.now.x - d.start.x) < 1 || std::fabs(d.now.y - d.start.y) < 1)
            return;
        change();
        std::string error;
        const int s = edit::drawRectangle(_level, d.start, d.now, styleAt((d.start + d.now) * 0.5f), error);
        if (s == kNone) {
            unchange();
            status("Can't make that sector: " + error);
            return;
        }
        _mode = Mode::kSectors;
        changed();
        _selection = {s};
        status("Made sector " + std::to_string(s) + ".");
        return;
    }
    if (_tool == Tool::kShape && d.box) {
        if (length(d.now - d.start) < 1)
            return;
        std::string error;
        const std::vector<Vec2> corners = edit::regularShape(d.start, d.now, _shapeSides, error);
        int s = kNone;
        change();
        if (!corners.empty())
            s = edit::drawSector(_level, corners, styleAt(d.start), error);
        if (s == kNone) {
            unchange();
            status("Can't make that sector: " + error);
            return;
        }
        _mode = Mode::kSectors;
        changed();
        _selection = {s};
        status("Made sector " + std::to_string(s) + ", of " + std::to_string(_shapeSides) + " sides.");
        return;
    }
    if (d.box) {
        if (length(d.now - d.start) * _zoom > 3)
            boxSelect(d.start, d.now, shift(e));
        return;
    }
    if (!d.moved) {
        unchange(); // startDrag's, for a move that didn't happen
        return;
    }
    // A thing goes inside a sector, as Insert has it: dropped outside every one, the drag is put back. Things moved
    // with their sectors stay inside them.
    if (d.vertices.empty())
        for (const int t : d.things)
            if (_level.sectorAt(_level.things[size_t(t)].pos) == kNone) {
                for (size_t i = 0; i < d.things.size(); ++i)
                    _level.things[size_t(d.things[i])].pos = d.thingFrom[i];
                unchange();
                status("Things go inside a sector: put back.");
                return;
            }
    joinDropped(d.vertices);
    changed();
}

void Editor::mouseMove(const Event &e) {
    if (_3d) {
        if (_looking) {
            _camera.angle -= e.moveX * 0.004f;
            _camera.pitch = std::clamp(_camera.pitch - e.moveY * 0.003f, -rules::kMaxPitch, rules::kMaxPitch);
        }
        return;
    }
    _cursor = clampToMap(toMap(float(e.mouseX), float(e.mouseY)));
    if (_measuring && _measure)
        _measure->second = _tool == Tool::kCut ? onWall(_cursor) : snapped(_cursor);
    if (_panning) {
        _centre = _panFromCentre + Vec2{-(float(e.mouseX) - _panFromX) / _zoom, (float(e.mouseY) - _panFromY) / _zoom};
        return;
    }
    if (!_drag.active)
        return;
    if (_drag.box) {
        _drag.now = _tool == Tool::kRectangle || _tool == Tool::kShape ? snapped(_cursor) : _cursor;
        return;
    }
    // Moved by whole grid steps, so what's on the grid stays on it. The dragged vertices go with the mouse, so
    // snapping to them would hold the drag where it is.
    const Vec2 now = snapped(_cursor, _drag.vertices);
    Vec2 delta = now - _drag.start;
    if (_mode == Mode::kVertices && _drag.vertices.size() == 1)
        delta = now - _drag.vertexFrom[0];
    if (length(delta) < 0.01f && !_drag.moved)
        return;
    _drag.moved = true;
    Box box;
    for (const Vec2 &p : _drag.vertexFrom)
        box.add(p);
    for (const Vec2 &p : _drag.thingFrom)
        box.add(p);
    delta = clampMove(box, delta);
    for (size_t i = 0; i < _drag.vertices.size(); ++i)
        _level.vertices[size_t(_drag.vertices[i])] = _drag.vertexFrom[i] + delta;
    for (size_t i = 0; i < _drag.things.size(); ++i)
        _level.things[size_t(_drag.things[i])].pos = _drag.thingFrom[i] + delta;
    if (!_drag.vertices.empty())
        _level.rebuild();
}

void Editor::keyDown(const Event &e) {
    const uint32_t k = e.key;
    const float pan = 64 / _zoom;
    if (ctrl(e) && shift(e) && geometryKey(k))
        return;
    if (ctrl(e)) {
        switch (k) {
        case 'z':
            shift(e) ? redo() : undo();
            return;
        case 'y':
            redo();
            return;
        case 's':
            save();
            return;
        case 'a':
            boxSelect({-1e9f, -1e9f}, {1e9f, 1e9f}, false);
            return;
        case 'c':
            copyProperties();
            return;
        case 'v':
            pasteProperties(false);
            return;
        case 'e':
            pasteProperties(true);
            return;
        case 'o':
            _popup = Popup::kMaps;
            _filter.clear();
            _scroll = 0;
            return;
        case 'f':
            // The map's panel, with nothing selected, has the Find field the typing goes to.
            clearSelection();
            startTyping("Tag", "", [this](const std::string &s) {
                const int tag = std::atoi(s.c_str());
                if (tag > 0)
                    findTag(tag);
                else
                    status("Type a tag, 1 or more.");
            });
            status("Type the tag to find, then Enter.");
            return;
        default:
            break;
        }
    }
    if (k >= key::kF1 && k <= key::kF1 + 11) {
        const int f = int(k - key::kF1) + 1;
        if (f == 1) {
            _popup = Popup::kHelp;
            _scroll = 0;
        } else if (f == 4)
            openScript();
        else if (f == 5)
            runChecks();
        else if (f == 9)
            testPlay(shift(e));
        return;
    }
    switch (k) {
    case key::kEscape:
        if (_tool != Tool::kSelect) {
            _tool = Tool::kSelect;
            _polygon.clear();
            _measure.reset();
            _measuring = false;
            _drag = {};
        } else if (!_selection.empty()) {
            _selection.clear();
        } else {
            status("F1 for the keys; the Game button goes back to the title.");
        }
        return;
    case key::kReturn:
    case key::kKpEnter:
        if (_tool == Tool::kPolygon)
            finishPolygon();
        return;
    case key::kBackspace:
        if (_tool == Tool::kPolygon && !_polygon.empty())
            _polygon.pop_back();
        return;
    case key::kDelete:
        deleteSelection();
        return;
    case key::kInsert:
        insertAtCursor();
        return;
    case key::kTab:
        _3d = true;
        return;
    case key::kUp:
        _centre.y += pan;
        return;
    case key::kDown:
        _centre.y -= pan;
        return;
    case key::kLeft:
        _centre.x -= pan;
        return;
    case key::kRight:
        _centre.x += pan;
        return;
    case '1':
    case 'v':
        setMode(Mode::kVertices);
        return;
    case '2':
    case 'l':
        setMode(Mode::kWalls);
        return;
    case '3':
    case 's':
        setMode(Mode::kSectors);
        return;
    case '4':
    case 't':
        setMode(Mode::kThings);
        return;
    case 'd':
        _tool = Tool::kPolygon;
        _polygon.clear();
        status("Click each corner; click the first again, or Enter, to finish. Right-click takes one back.");
        return;
    case 'r':
        _tool = Tool::kRectangle;
        status("Drag from one corner to the other.");
        return;
    case 'n':
        _tool = Tool::kShape;
        status("Drag from the middle out to a corner; the panel's Sides of shapes says how many.");
        return;
    case 'i':
        if (_tracing.file.empty()) {
            status("There's no tracing picture: give one on the panel, under Tracing picture.");
            return;
        }
        _tracing.shown = !_tracing.shown;
        saveTracing();
        status(_tracing.shown ? "Showing the tracing picture." : "Hiding the tracing picture.");
        return;
    case 'm':
        _tool = Tool::kMeasure;
        _measure.reset();
        status("Drag from one point to another to measure between them.");
        return;
    case 'k':
        _tool = Tool::kCut;
        _measure.reset();
        status("Drag a cut across a sector, from one of its walls to another.");
        return;
    case 'g':
        _snap = !_snap;
        status(_snap ? "Snapping to the grid." : "Not snapping to the grid.");
        return;
    case '[':
        _grid = std::max(1, _grid / 2);
        status("Grid " + std::to_string(_grid) + ".");
        return;
    case ']':
        _grid = std::min(512, _grid * 2);
        status("Grid " + std::to_string(_grid) + ".");
        return;
    case 'f':
        if (_mode == Mode::kWalls && !_selection.empty()) {
            change();
            for (int w : _selection)
                edit::flipWall(_level, w);
            changed();
            status("Flipped.");
        }
        return;
    case 'o':
        if (_mode == Mode::kSectors && !_selection.empty()) {
            change();
            for (int s : _selection)
                edit::makeDoor(_level, s, _content.textures, 0);
            changed();
            status("Made a door: walk up to it and press Use to open it.");
        }
        return;
    case 'j':
        if (_mode == Mode::kSectors && !_selection.empty()) {
            change();
            for (int s : _selection)
                edit::makeLift(_level, s, _content.textures);
            changed();
            status("Made a lift: raise its floor, and it lowers when used.");
        }
        return;
    case 'h':
        openMapInfo();
        return;
    case key::kPageUp:
    case key::kPageDown:
        if (_mode == Mode::kSectors && !_selection.empty()) {
            const float step = (shift(e) ? 1.0f : 8.0f) * (k == key::kPageUp ? 1 : -1);
            const bool ceiling = (e.mods & keymod::kAlt) != 0;
            change(ceiling ? "ceiling" : "floor");
            for (int s : _selection)
                (ceiling ? _level.sectors[size_t(s)].ceilZ : _level.sectors[size_t(s)].floorZ) += step;
            changed();
            const Sector &first = _level.sectors[size_t(*_selection.begin())];
            status(ceiling ? "Ceiling " + std::to_string(int(first.ceilZ)) + "."
                           : "Floor " + std::to_string(int(first.floorZ)) + ".");
        }
        return;
    case '=':
    case '-':
    case key::kKpPlus:
    case key::kKpMinus:
        if (_mode == Mode::kSectors && !_selection.empty()) {
            const int step = (k == '=' || k == key::kKpPlus) ? 16 : -16;
            change("light");
            bool moved = false;
            for (int s : _selection) {
                int &light = _level.sectors[size_t(s)].light;
                moved |= std::clamp(light + step, 0, 255) != light;
                light = std::clamp(light + step, 0, 255);
            }
            if (moved)
                changed();
            else
                unchange();
            status("Light " + std::to_string(_level.sectors[size_t(*_selection.begin())].light) + ".");
        } else {
            _zoom = std::clamp(_zoom * (k == '=' || k == key::kKpPlus ? 1.25f : 0.8f), 0.02f, 16.0f);
        }
        return;
    case ',':
    case '.':
        if (_mode == Mode::kThings && !_selection.empty()) {
            change();
            for (int t : _selection) {
                float &a = _level.things[size_t(t)].angle;
                a = std::fmod(a + (k == ',' ? 45.0f : -45.0f) + 360.0f, 360.0f);
            }
            changed();
        }
        return;
    default:
        return;
    }
}

void Editor::key3D(const Event &e) {
    const uint32_t k = e.key;
    // Sectors are pasted where the mouse is on the map, which 3D doesn't show; copied, they're those selected.
    if (ctrl(e) && shift(e) && (k == 'v' || k == 'p')) {
        status("Sectors and prefabs are pasted in the map view, at the mouse: Tab back to it.");
        return;
    }
    if (ctrl(e) && shift(e) && geometryKey(k))
        return;
    if (ctrl(e)) {
        if (k == 'c')
            copyProperties();
        else if (k == 'v')
            pasteProperties(false);
        else if (k == 'e')
            pasteProperties(true);
        else if (k == 'z')
            shift(e) ? redo() : undo();
        else if (k == 'y')
            redo();
        else if (k == 's')
            save();
        return;
    }
    if (k == key::kF1) {
        _popup = Popup::kHelp;
        _scroll = 0;
    }
    if (k == key::kF1 + 3)
        openScript();
    if (k == key::kF1 + 4)
        runChecks();
    if (k == key::kF1 + 8)
        testPlay(true);
    switch (k) {
    case key::kTab:
    case key::kEscape:
        _3d = false;
        _looking = false;
        _sys.setRelativeMouse(false);
        _sys.setMouseCursorVisible(true);
        _sys.setMouseConfinementAllowed(false);
        for (bool &held : _keys3D)
            held = false;
        _centre = _camera.pos;
        return;
    case 'w':
        _keys3D[0] = true;
        return;
    case 's':
        _keys3D[1] = true;
        return;
    case 'a':
        _keys3D[2] = true;
        return;
    case 'd':
        _keys3D[3] = true;
        return;
    case key::kSpace:
        _keys3D[4] = true;
        return;
    case 'c':
        _keys3D[5] = true;
        return;
    case key::kReturn:
        testPlay(true);
        return;
    case 'e':
        if (!shift(e)) {
            setOff(_pick);
        } else if (_moving) {
            stopMoving();
            status("The map is back as it is.");
        }
        return;
    default:
        break;
    }
    // The rest change what's under the mouse.
    const Pick p = _pick;
    if (p.kind == Pick::kNothing)
        return;
    const bool wall = p.kind == Pick::kUpper || p.kind == Pick::kMiddle || p.kind == Pick::kLower;
    const bool plane = p.kind == Pick::kFloor || p.kind == Pick::kCeiling;
    const int sector = plane ? p.index : p.sector;
    switch (k) {
    case key::kPageUp:
    case key::kPageDown:
        if (plane || (wall && sector != kNone)) {
            // On a wall: the floor or ceiling of the sector beyond the step looked at.
            int target = sector;
            bool ceiling = p.kind == Pick::kCeiling;
            if (wall) {
                const Wall &w = _level.walls[size_t(p.index)];
                const int other = w.other(p.sector);
                target = other != kNone && p.kind != Pick::kMiddle ? other : p.sector;
                ceiling = p.kind == Pick::kUpper;
            }
            const float step = (shift(e) ? 1.0f : 8.0f) * (k == key::kPageUp ? 1 : -1);
            change(std::string(ceiling ? "ceiling " : "floor ") + std::to_string(target));
            Sector &s = _level.sectors[size_t(target)];
            (ceiling ? s.ceilZ : s.floorZ) += step;
            changed();
            status(std::string(ceiling ? "Ceiling " : "Floor ") + std::to_string(int(ceiling ? s.ceilZ : s.floorZ)) +
                   ".");
        }
        return;
    case '=':
    case '-':
    case key::kKpPlus:
    case key::kKpMinus:
        if (sector != kNone) {
            change("light " + std::to_string(sector));
            Sector &s = _level.sectors[size_t(sector)];
            const int was = s.light;
            s.light = std::clamp(s.light + ((k == '=' || k == key::kKpPlus) ? 16 : -16), 0, 255);
            if (s.light == was)
                unchange();
            else
                changed();
            status("Light " + std::to_string(s.light) + ".");
        }
        return;
    case key::kLeft:
    case key::kRight:
    case key::kUp:
    case key::kDown:
        if (wall) {
            const float step = shift(e) ? 1.0f : 8.0f;
            change("offset " + std::to_string(p.index) + (p.backSide ? " back" : " front"));
            Wall &w = _level.walls[size_t(p.index)];
            Side &side = p.backSide ? w.backSide : w.frontSide;
            if (k == key::kLeft || k == key::kRight)
                side.offsetX += k == key::kRight ? step : -step;
            else
                side.offsetY += k == key::kDown ? step : -step;
            changed();
            status("Offset " + std::to_string(int(side.offsetX)) + ", " + std::to_string(int(side.offsetY)) + ".");
        } else if (plane) {
            // As on the map: right moves the texture east, up north.
            const float step = shift(e) ? 1.0f : 8.0f;
            const bool ceiling = p.kind == Pick::kCeiling;
            change(std::string(ceiling ? "ceiling offset " : "floor offset ") + std::to_string(p.index));
            Sector &s = _level.sectors[size_t(p.index)];
            Vec2 &o = ceiling ? s.ceilOffset : s.floorOffset;
            if (k == key::kLeft || k == key::kRight)
                o.x = std::clamp(o.x + (k == key::kRight ? step : -step), -kMaxFlatOffset, kMaxFlatOffset);
            else
                o.y = std::clamp(o.y + (k == key::kUp ? step : -step), -kMaxFlatOffset, kMaxFlatOffset);
            changed();
            status(std::string(ceiling ? "Ceiling" : "Floor") + " texture moved " + std::to_string(int(o.x)) +
                   " east, " + std::to_string(int(o.y)) + " north.");
        }
        return;
    case 't':
        chooseTexture(
            [this, p](int tex) {
                change();
                if (p.kind == Pick::kFloor)
                    _level.sectors[size_t(p.index)].floorTex = tex;
                else if (p.kind == Pick::kCeiling)
                    _level.sectors[size_t(p.index)].ceilTex = tex;
                else if (p.kind != Pick::kSprite) {
                    Wall &w = _level.walls[size_t(p.index)];
                    Side &side = p.backSide ? w.backSide : w.frontSide;
                    (p.kind == Pick::kUpper ? side.upper : p.kind == Pick::kLower ? side.lower : side.middle) = tex;
                }
                changed();
            },
            plane);
        return;
    case 'l':
        if (wall)
            alignFrom({p.index, p.backSide},
                      p.kind == Pick::kUpper   ? edit::Part::kUpper
                      : p.kind == Pick::kLower ? edit::Part::kLower
                                               : edit::Part::kMiddle,
                      shift(e));
        return;
    case 'r':
        if (p.kind != Pick::kSprite) {
            const Wall *w = wall ? &_level.walls[size_t(p.index)] : nullptr;
            const Side *side = w ? (p.backSide ? &w->backSide : &w->frontSide) : nullptr;
            const int tex = p.kind == Pick::kFloor     ? _level.sectors[size_t(p.index)].floorTex
                            : p.kind == Pick::kCeiling ? _level.sectors[size_t(p.index)].ceilTex
                            : p.kind == Pick::kUpper   ? side->upper
                            : p.kind == Pick::kLower   ? side->lower
                                                       : side->middle;
            if (tex == kNone)
                status("There's no texture there to replace.");
            else
                replaceTexture(tex, false);
        }
        return;
    case 'u':
        if (wall) {
            change();
            Wall &w = _level.walls[size_t(p.index)];
            w.flags ^= p.kind == Pick::kUpper ? wallflag::kUpperUnpegged : wallflag::kLowerUnpegged;
            changed();
            status((w.flags & (p.kind == Pick::kUpper ? wallflag::kUpperUnpegged : wallflag::kLowerUnpegged))
                       ? "Unpegged."
                       : "Pegged.");
        }
        return;
    default:
        return;
    }
}

void Editor::popupKey(const Event &e) {
    if (_typing) {
        if (e.key == key::kBackspace) {
            // A whole UTF-8 character.
            std::string &t = _typing->text;
            while (!t.empty() && (uint8_t(t.back()) & 0xc0) == 0x80)
                t.pop_back();
            if (!t.empty())
                t.pop_back();
        } else if (e.key == key::kReturn || e.key == key::kKpEnter) {
            const Typing t = *_typing;
            _typing.reset();
            _sys.setTextInput(_popup != Popup::kNone);
            t.apply(t.text);
        } else if (e.key == key::kEscape) {
            _typing.reset();
            _sys.setTextInput(_popup != Popup::kNone);
        }
        return;
    }
    if (e.key == key::kEscape) {
        if (_popup == Popup::kConfirm && _onNo) {
            _popup = Popup::kNone;
            return; // Escape is Cancel, neither yes nor no
        }
        _popup = Popup::kNone;
        _sys.setTextInput(false);
        return;
    }
    if (e.key == key::kBackspace && !_filter.empty()) {
        _filter.pop_back();
        _scroll = 0;
    }
    if (e.key == key::kDown || e.key == key::kPageDown)
        _scroll += e.key == key::kDown ? 1 : 8;
    if (e.key == key::kUp || e.key == key::kPageUp)
        _scroll = std::max(0, _scroll - (e.key == key::kUp ? 1 : 8));
}

void Editor::move3D(float dt) {
    const float speed = 6 * dt * 60;
    const Vec2 fwd = direction(_camera.angle);
    const Vec2 right{fwd.y, -fwd.x};
    Vec2 move;
    if (_keys3D[0])
        move = move + fwd * speed;
    if (_keys3D[1])
        move = move - fwd * speed;
    if (_keys3D[2])
        move = move - right * speed;
    if (_keys3D[3])
        move = move + right * speed;
    _camera.pos = _camera.pos + move;
    if (_keys3D[4])
        _camera.z += speed;
    if (_keys3D[5])
        _camera.z -= speed;
    _camera.sector = _level.sectorAt(_camera.pos, _camera.sector);
}

void Editor::update(uint64_t millis) {
    _now = millis;
    if (_lastMillis == 0)
        _lastMillis = millis;
    const float dt = std::min(0.1f, float(millis - _lastMillis) / 1000.0f);
    _lastMillis = millis;
    if (_3d)
        move3D(dt);
    if (_moving && !_3d)
        _moving.reset();
    if (_moving) {
        const uint64_t due = (_now - _moving->since) * uint64_t(kTicRate) / 1000;
        // A second's ticks at most in a frame: after a longer stall, the time missed is dropped, not caught up.
        const uint64_t most = _moving->ticks + uint64_t(kTicRate);
        for (; _moving->ticks < std::min(due, most); ++_moving->ticks)
            _moving->world->tickMoving();
        if (due > _moving->ticks)
            _moving->since += (due - _moving->ticks) * 1000 / uint64_t(kTicRate);
    }
    backUp();
}

void Editor::stopMoving() {
    _moving.reset();
}

void Editor::setOff(const Pick &p) {
    const bool onWall = p.kind == Pick::kUpper || p.kind == Pick::kMiddle || p.kind == Pick::kLower;
    if (!onWall && p.kind != Pick::kFloor && p.kind != Pick::kCeiling) {
        status("Look at a wall with a special, or at a door, lift or other sector one moves, and press E.");
        return;
    }
    const auto begin = [&] {
        if (_moving)
            return false;
        _moving = std::make_unique<Moving>();
        _moving->level = _level;
        _moving->level.rebuild();
        _moving->world =
            std::make_unique<World>(_moving->level, _content.things, _content.textures, _testSkill, Inventory{}, 1);
        _moving->since = _now;
        return true;
    };
    if (onWall && _level.walls[size_t(p.index)].special) {
        const int wall = p.index;
        const Wall &w = _level.walls[size_t(wall)];
        if (!worksSectors(w.special.action) && w.special.action != Action::kPush) {
            status(std::string("A ") + actionLabel(w.special.action) +
                   " special doesn't show in the editor: Enter plays from the camera, to try it.");
            return;
        }
        const std::string what = "the " + specialLabel(w.special) + " of wall " + std::to_string(wall);
        // A push wall slides from its front, whichever side it's seen from.
        const int side = w.special.action == Action::kPush ? w.front : p.sector;
        const bool fresh = begin();
        if (_moving->world->preview(wall, side)) {
            status("Set off " + what + ". Shift+E puts the map back as it is.");
            return;
        }
        if (fresh)
            _moving.reset();
        status("Set off now, " + what + " moves nothing.");
        return;
    }
    // What's looked at has no special of its own: one that moves its sector, or the sector beyond a step.
    int target = p.index;
    if (onWall) {
        const Wall &w = _level.walls[size_t(p.index)];
        const int other = w.twoSided() ? w.other(p.sector) : kNone;
        target = other != kNone && p.kind != Pick::kMiddle ? other : p.sector;
    }
    const bool fresh = begin();
    bool found = false;
    const int wall = _moving->world->previewSector(target, found);
    if (wall != kNone) {
        status("Set off the " + specialLabel(_level.walls[size_t(wall)].special) + " of wall " + std::to_string(wall) +
               ", which moves sector " + std::to_string(target) + ". Shift+E puts the map back as it is.");
        return;
    }
    if (fresh)
        _moving.reset();
    status(found ? "Set off now, what moves sector " + std::to_string(target) + " moves nothing."
                 : "No special moves sector " + std::to_string(target) + ".");
}

} // namespace reluva::strata
