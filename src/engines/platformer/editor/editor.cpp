// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/editor/editor.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "image/image.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <utility>

namespace reluva::platformer {

namespace {

constexpr size_t kUndoDepth = 64;
constexpr int kMinZoom = 1;
constexpr int kMaxZoom = 4;

int floorDiv(int a, int b) {
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

bool hasExtension(const std::filesystem::path &file, const char *extension) {
    std::string ext = file.extension().string();
    for (char &c : ext)
        c = char(std::tolower(uint8_t(c)));
    return ext == extension;
}

} // namespace

Editor::Editor(System &sys, const GameTarget &target, audio::Mixer *mixer)
    : _sys(sys), _target(target), _dir(target.path), _sounds(mixer, target.path) {
    _screen.create(kEditorW, kEditorH, PixelFormat::kRGBA32);
    _mapSurface.create(kMapW, kMapH, PixelFormat::kRGBA32);
    _testScreen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
}

Error Editor::open() {
    if (const Error e = loadProject(_dir, _project))
        return e;
    _artProblems = _art.load(_dir);
    for (const std::string &problem : _artProblems)
        log::warning("Platformer: %s; the engine's own art is used for it", problem.c_str());
    _input.configure(_target.settings);
    if (const Error e = _sys.initGraphics(kEditorW, kEditorH, PixelFormat::kRGBA32))
        return e;
    _sys.setWindowTitle(_project.title + " - Level Editor");
    _sounds.music("");
    if (!openLevel(_project.start)) {
        const std::vector<std::string> files = levelFiles();
        if ((files.empty() || !openLevel(files.front())) && !newLevel("level1.lvl", LevelKind::kLevel))
            return Error::fail("the game's levels/ folder can't be written to");
    }
    message(_artProblems.empty() ? "F1 shows the editor's keys" : _artProblems.front());
    return Error::success();
}

Editor::Result Editor::run() {
    while (step()) {}
    _sys.setTextInput(false);
    _sounds.music("");
    return _result;
}

bool Editor::step() {
    Event ev;
    while (_sys.pollEvent(ev)) {
        if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
            if (!dirty() || _sys.confirmQuit("The level has changes not saved. Leave without saving them?",
                                             ev.type == EventType::kReturnToLauncher)) {
                _result = Result::kQuit;
                return false;
            }
            continue;
        }
        if (_test)
            testEvent(ev);
        else
            handle(ev);
        if (_done)
            return false;
    }
    if (_test) {
        testFrame();
    } else {
        draw();
        _sys.delayMillis(8);
    }
    _sys.updateScreen(_screen);
    return !_done;
}

void Editor::handle(const Event &ev) {
    switch (ev.type) {
    case EventType::kMouseMove:
        mouseMove(ev);
        break;
    case EventType::kMouseDown:
        mouseDown(ev);
        break;
    case EventType::kMouseUp:
        mouseUp(ev);
        break;
    case EventType::kMouseWheel:
        wheel(ev);
        break;
    case EventType::kKeyDown:
        key(ev);
        break;
    case EventType::kTextInput:
        if (_field.active)
            for (const char *c = ev.text; *c; ++c)
                if (uint8_t(*c) >= 32 && uint8_t(*c) < 127 && _field.text.size() < 200)
                    _field.text += *c;
        break;
    default:
        break;
    }
}

void Editor::key(const Event &ev) {
    const bool ctrl = (ev.mods & keymod::kCtrl) != 0;
    const bool shift = (ev.mods & keymod::kShift) != 0;
    if (_field.active) {
        if (ev.key == key::kBackspace && !_field.text.empty()) {
            _field.text.pop_back();
        } else if (ev.key == key::kReturn || ev.key == key::kKpEnter) {
            const auto commit = _field.commit;
            const std::string text = text::trim(_field.text);
            endField();
            commit(text);
        } else if (ev.key == key::kEscape) {
            endField();
            message("");
        }
        return;
    }
    if (_help) {
        _help = false;
        return;
    }
    if (!_choices.empty()) {
        if (ev.key == key::kEscape)
            _choices.clear();
        return;
    }
    if (ctrl) {
        if (ev.key == 'z')
            shift ? redo() : undo();
        else if (ev.key == 'y')
            redo();
        else if (ev.key == 's')
            save();
        else if (ev.key == 'o')
            showPanel(Panel::kOpen);
        return;
    }
    const int step = shift ? 16 * kTileSize : 4 * kTileSize;
    switch (ev.key) {
    case key::kF1:
        _help = true;
        break;
    case key::kF1 + 4: // F5
        playtest(shift);
        break;
    case key::kLeft:
        pan(-step, 0);
        break;
    case key::kRight:
        pan(step, 0);
        break;
    case key::kUp:
        pan(0, -step);
        break;
    case key::kDown:
        pan(0, step);
        break;
    case key::kPageUp:
        _paletteTop = std::max(0, _paletteTop - kPaletteRows);
        break;
    case key::kPageDown:
        _paletteTop = std::min(paletteRows() - 1, _paletteTop + kPaletteRows);
        break;
    case key::kTab:
        setLayer(Layer((int(_layer) + 1) % 3));
        break;
    case '1':
        setLayer(Layer::kBack);
        break;
    case '2':
        setLayer(Layer::kFront);
        break;
    case '3':
        setLayer(Layer::kObjects);
        break;
    case 'd':
        _tool = Tool::kDraw;
        break;
    case 'b':
        _tool = Tool::kRect;
        break;
    case 'f':
        _tool = Tool::kFill;
        break;
    case 'p':
        _tool = Tool::kPick;
        break;
    case 'e':
        _tool = Tool::kErase;
        break;
    case 'g':
        _grid = !_grid;
        break;
    case 'o':
        _objectsShown = !_objectsShown;
        break;
    case '=':
    case '+':
        zoom(1);
        break;
    case '-':
        zoom(-1);
        break;
    case key::kDelete:
    case key::kBackspace:
        if (_selected >= 0)
            deleteObject(_selected);
        break;
    case key::kEscape:
        if (_picking) {
            _picking = false;
            message("");
        } else if (_selected >= 0) {
            _selected = -1;
        } else if (_panel != Panel::kPalette) {
            _panel = Panel::kPalette;
        } else {
            askLeave();
        }
        break;
    default:
        break;
    }
}

void Editor::mouseDown(const Event &ev) {
    _mouseX = ev.mouseX;
    _mouseY = ev.mouseY;
    const bool right = ev.button == MouseButton::kRight;
    if (_field.active) {
        endField();
        message("");
    }
    if (_help) {
        _help = false;
        return;
    }
    for (auto it = _buttons.rbegin(); it != _buttons.rend(); ++it) {
        if (_mouseX < it->x || _mouseY < it->y || _mouseX >= it->x + it->w || _mouseY >= it->y + it->h)
            continue;
        const auto action = right ? it->right : it->left;
        if (action)
            action();
        return;
    }
    if (!_choices.empty())
        return;
    if (ev.button == MouseButton::kMiddle) {
        _middleDown = true;
        return;
    }
    const int cell = paletteCell(_mouseX, _mouseY);
    if (cell >= 0) {
        if (right) {
            _tileShown = cell;
        } else {
            _paletteFrom = cell;
            _paletteTo = cell;
        }
        return;
    }
    int tx = 0;
    int ty = 0;
    if (!toTile(_mouseX, _mouseY, tx, ty))
        return;
    (right ? _rightDown : _leftDown) = true;
    _shiftHeld = (ev.mods & keymod::kShift) != 0;
    _inStroke = true;
    _strokeSaved = false;
    _dragX = tx;
    _dragY = ty;
    _lastTx = tx;
    _lastTy = ty;
    mapClick(tx, ty, right, true);
}

void Editor::mouseMove(const Event &ev) {
    const int dx = ev.mouseX - _mouseX;
    const int dy = ev.mouseY - _mouseY;
    _mouseX = ev.mouseX;
    _mouseY = ev.mouseY;
    if (_middleDown) {
        _panRestX -= dx;
        _panRestY -= dy;
        pan(_panRestX / _zoom, _panRestY / _zoom);
        _panRestX %= _zoom;
        _panRestY %= _zoom;
        return;
    }
    if (_paletteFrom >= 0) {
        if (const int cell = paletteCell(_mouseX, _mouseY); cell >= 0)
            _paletteTo = cell;
        return;
    }
    int tx = 0;
    int ty = 0;
    if (!(_leftDown || _rightDown) || !toTile(_mouseX, _mouseY, tx, ty))
        return;
    // Each tile of the line from the last one (Bresenham's), as a quick mouse gives a move for only some
    // of the tiles it passes.
    const int stepX = tx > _lastTx ? 1 : -1;
    const int stepY = ty > _lastTy ? 1 : -1;
    const int spanX = std::abs(tx - _lastTx);
    const int spanY = -std::abs(ty - _lastTy);
    int error = spanX + spanY;
    while (_lastTx != tx || _lastTy != ty) {
        const int twice = 2 * error;
        if (twice >= spanY) {
            error += spanY;
            _lastTx += stepX;
        }
        if (twice <= spanX) {
            error += spanX;
            _lastTy += stepY;
        }
        mapClick(_lastTx, _lastTy, _rightDown, false);
    }
}

void Editor::mouseUp(const Event &ev) {
    _mouseX = ev.mouseX;
    _mouseY = ev.mouseY;
    if (ev.button == MouseButton::kMiddle) {
        _middleDown = false;
        return;
    }
    if (_paletteFrom >= 0) {
        const int from = _paletteFrom;
        _paletteFrom = -1;
        const int c0 = std::min(from % kPaletteColumns, _paletteTo % kPaletteColumns);
        const int c1 = std::max(from % kPaletteColumns, _paletteTo % kPaletteColumns);
        const int r0 = std::min(from / kPaletteColumns, _paletteTo / kPaletteColumns);
        const int r1 = std::max(from / kPaletteColumns, _paletteTo / kPaletteColumns);
        _brush.clear();
        for (int r = r0; r <= r1; ++r)
            for (int c = c0; c <= c1; ++c) {
                const int t = r * kPaletteColumns + c;
                _brush.push_back(uint16_t(t < _art.tiles().count() ? t : 0));
            }
        _brushW = c1 - c0 + 1;
        _brushH = r1 - r0 + 1;
        _tileShown = from;
        if (_tool == Tool::kPick || _tool == Tool::kErase)
            _tool = Tool::kDraw;
        return;
    }
    if (!_leftDown && !_rightDown)
        return;
    const bool right = _rightDown;
    _leftDown = _rightDown = false;
    int tx = _lastTx;
    int ty = _lastTy;
    toTile(_mouseX, _mouseY, tx, ty);
    if (_layer != Layer::kObjects) {
        if (_tool == Tool::kRect)
            rectangle(_dragX, _dragY, tx, ty, right);
        else if (_tool == Tool::kPick)
            pickBrush(_dragX, _dragY, tx, ty);
    }
    _dragObject = -1;
    _resizing = false;
    _inStroke = false;
}

void Editor::wheel(const Event &ev) {
    if (ev.wheelY == 0)
        return;
    const bool ctrl = (ev.mods & keymod::kCtrl) != 0;
    const bool shift = (ev.mods & keymod::kShift) != 0;
    if (_mouseX >= kPanelX) {
        if (_panel == Panel::kOpen)
            _openTop = std::max(0, _openTop - ev.wheelY);
        else if (_layer != Layer::kObjects && _panel == Panel::kPalette)
            _paletteTop = std::clamp(_paletteTop - ev.wheelY, 0, std::max(0, paletteRows() - 1));
        return;
    }
    if (ctrl)
        zoom(ev.wheelY > 0 ? 1 : -1);
    else if (shift)
        pan(-ev.wheelY * 3 * kTileSize, 0);
    else
        pan(0, -ev.wheelY * 3 * kTileSize);
}

void Editor::mapClick(int tx, int ty, bool right, bool first) {
    if (_layer == Layer::kObjects) {
        objectClick(tx, ty, right, first);
        return;
    }
    switch (_tool) {
    case Tool::kDraw:
        if (right)
            eraseTile(tx, ty);
        else
            paint(tx, ty);
        break;
    case Tool::kErase:
        eraseTile(tx, ty);
        break;
    case Tool::kFill:
        if (first)
            fill(tx, ty, right);
        break;
    case Tool::kRect:
    case Tool::kPick:
        break; // done when the button is let go
    }
}

void Editor::objectClick(int tx, int ty, bool right, bool first) {
    if (_picking) {
        if (!first)
            return;
        const int target = objectAt(tx, ty);
        if (target < 0 || target == _selected || _selected < 0) {
            message("Click the object to link to; Esc to stop");
            return;
        }
        if (_level.objects[size_t(target)].prop("id").empty())
            setProp(target, "id", nextId(_level.objects[size_t(target)].type));
        setProp(_selected, _pickingKey, _level.objects[size_t(target)].prop("id"));
        _picking = false;
        message("Linked to " + _level.objects[size_t(target)].prop("id"));
        return;
    }
    if (right) {
        if (first) {
            if (const int found = objectAt(tx, ty); found >= 0)
                deleteObject(found);
        }
        return;
    }
    if (first) {
        const int found = objectAt(tx, ty);
        if (found >= 0) {
            _selected = found;
            _dragObject = found;
            const LevelObject &o = _level.objects[size_t(found)];
            const ObjectSpec *spec = findObjectSpec(o.type);
            _resizing = _shiftHeld && spec && spec->area;
            _grabX = tx - o.x;
            _grabY = ty - o.y;
            if (spec)
                message(spec->help);
        } else {
            _selected = placeObject(_placing, tx, ty);
            _dragObject = _selected;
            _resizing = false;
            if (_selected >= 0) {
                _grabX = tx - _level.objects[size_t(_selected)].x;
                _grabY = ty - _level.objects[size_t(_selected)].y;
            }
        }
        return;
    }
    if (_dragObject < 0 || _dragObject >= int(_level.objects.size()))
        return;
    LevelObject o = _level.objects[size_t(_dragObject)];
    int w = 0;
    int h = 0;
    objectSize(o, w, h);
    if (_resizing) {
        o.w = std::clamp(tx - o.x + 1, 1, _level.width - o.x);
        o.h = std::clamp(ty - o.y + 1, 1, _level.height - o.y);
    } else {
        o.x = std::clamp(tx - _grabX, 0, std::max(0, _level.width - w));
        o.y = std::clamp(ty - _grabY, 0, std::max(0, _level.height - h));
    }
    if (o == _level.objects[size_t(_dragObject)])
        return;
    edit();
    _level.objects[size_t(_dragObject)] = o;
}

void Editor::setLayer(Layer layer) {
    _layer = layer;
    _picking = false;
    if (layer != Layer::kObjects)
        _selected = -1;
    _panel = Panel::kPalette;
}

void Editor::setBrush(uint16_t tile) {
    _brush = {tile};
    _brushW = _brushH = 1;
    _tileShown = tile;
}

Plane Editor::plane() const {
    return _layer == Layer::kBack ? kBackPlane : kFrontPlane;
}

void Editor::paint(int tx, int ty) {
    if (_layer == Layer::kObjects)
        return;
    bool any = false;
    for (int j = 0; j < _brushH; ++j)
        for (int i = 0; i < _brushW; ++i) {
            const uint16_t t = _brush[size_t(j * _brushW + i)];
            if (_level.inside(tx + i, ty + j) && _level.tile(plane(), tx + i, ty + j) != t) {
                if (!any)
                    edit();
                any = true;
                _level.setTile(plane(), tx + i, ty + j, t);
            }
        }
}

void Editor::eraseTile(int tx, int ty) {
    if (_layer == Layer::kObjects || !_level.inside(tx, ty) || _level.tile(plane(), tx, ty) == 0)
        return;
    edit();
    _level.setTile(plane(), tx, ty, 0);
}

uint16_t Editor::brushAt(int x, int y, int fromX, int fromY) const {
    const int i = ((x - fromX) % _brushW + _brushW) % _brushW;
    const int j = ((y - fromY) % _brushH + _brushH) % _brushH;
    return _brush[size_t(j * _brushW + i)];
}

void Editor::fill(int tx, int ty, bool erase) {
    if (_layer == Layer::kObjects || !_level.inside(tx, ty))
        return;
    const Plane p = plane();
    const uint16_t from = _level.tile(p, tx, ty);
    if (erase && from == 0)
        return;
    if (!erase && _brushW == 1 && _brushH == 1 && _brush[0] == from)
        return;
    edit();
    std::vector<uint8_t> seen(size_t(_level.width) * size_t(_level.height), 0);
    std::vector<std::pair<int, int>> todo = {{tx, ty}};
    while (!todo.empty()) {
        const auto [x, y] = todo.back();
        todo.pop_back();
        if (!_level.inside(x, y) || seen[size_t(y) * size_t(_level.width) + size_t(x)] || _level.tile(p, x, y) != from)
            continue;
        seen[size_t(y) * size_t(_level.width) + size_t(x)] = 1;
        _level.setTile(p, x, y, erase ? 0 : brushAt(x, y, tx, ty));
        todo.push_back({x + 1, y});
        todo.push_back({x - 1, y});
        todo.push_back({x, y + 1});
        todo.push_back({x, y - 1});
    }
}

void Editor::rectangle(int x0, int y0, int x1, int y1, bool erase) {
    if (_layer == Layer::kObjects)
        return;
    const int left = std::max(0, std::min(x0, x1));
    const int right = std::min(_level.width - 1, std::max(x0, x1));
    const int top = std::max(0, std::min(y0, y1));
    const int bottom = std::min(_level.height - 1, std::max(y0, y1));
    if (left > right || top > bottom)
        return;
    edit();
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x)
            _level.setTile(plane(), x, y, erase ? 0 : brushAt(x, y, std::min(x0, x1), std::min(y0, y1)));
}

void Editor::pickBrush(int x0, int y0, int x1, int y1) {
    const int left = std::max(0, std::min(x0, x1));
    const int right = std::min(_level.width - 1, std::max(x0, x1));
    const int top = std::max(0, std::min(y0, y1));
    const int bottom = std::min(_level.height - 1, std::max(y0, y1));
    if (left > right || top > bottom)
        return;
    _brush.clear();
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x)
            _brush.push_back(_level.tile(plane(), x, y));
    _brushW = right - left + 1;
    _brushH = bottom - top + 1;
    _tileShown = _brush.front();
    _tool = Tool::kDraw;
    message(_brushW * _brushH == 1 ? text::format("Picked tile %d", _brush.front())
                                   : text::format("Picked %d x %d tiles", _brushW, _brushH));
}

int Editor::placeObject(const std::string &type, int tx, int ty) {
    const ObjectSpec *spec = findObjectSpec(type);
    if (!spec || !_level.inside(tx, ty))
        return -1;
    const bool map = _level.kind == LevelKind::kMap;
    if ((spec->where == Where::kLevel && map) || (spec->where == Where::kMap && !map)) {
        message(std::string(spec->label) +
                (map ? " goes in levels, not on maps" : " goes on world maps, not in levels"));
        return -1;
    }
    if (_level.objects.size() >= size_t(kMaxObjects)) {
        message("This level holds as many objects as it can");
        return -1;
    }
    LevelObject o;
    o.type = type;
    if (spec->area) {
        o.w = std::min(spec->w, _level.width);
        o.h = std::min(spec->h, _level.height);
    }
    int w = 0;
    int h = 0;
    objectSize(o, w, h);
    // Placed standing on the tile clicked, as most objects stand on a floor.
    o.x = std::clamp(tx, 0, std::max(0, _level.width - w));
    o.y = std::clamp(ty - (h - 1), 0, std::max(0, _level.height - h));
    if (findPropSpec(*spec, "id"))
        o.props["id"] = nextId(type);
    edit();
    if (type == "start") {
        for (size_t i = 0; i < _level.objects.size(); ++i)
            if (_level.objects[i].type == "start") {
                _level.objects[i].x = o.x;
                _level.objects[i].y = o.y;
                message("Moved the player's start");
                return int(i);
            }
    }
    _level.objects.push_back(o);
    message(spec->help);
    return int(_level.objects.size()) - 1;
}

void Editor::deleteObject(int index) {
    if (index < 0 || index >= int(_level.objects.size()))
        return;
    edit();
    _level.objects.erase(_level.objects.begin() + index);
    if (_selected == index)
        _selected = -1;
    else if (_selected > index)
        --_selected;
    _picking = false;
}

void Editor::setProp(int index, const std::string &key, const std::string &value) {
    if (index < 0 || index >= int(_level.objects.size()))
        return;
    LevelObject &o = _level.objects[size_t(index)];
    const ObjectSpec *spec = findObjectSpec(o.type);
    const PropSpec *prop = spec ? findPropSpec(*spec, key) : nullptr;
    // A value that's the type's own is left out of the file.
    const bool fallback = value.empty() || (prop && value == prop->fallback);
    const auto it = o.props.find(key);
    if (fallback ? it == o.props.end() : (it != o.props.end() && it->second == value))
        return;
    edit();
    if (fallback)
        o.props.erase(key);
    else
        o.props[key] = value;
}

void Editor::setArea(int index, int w, int h) {
    if (index < 0 || index >= int(_level.objects.size()))
        return;
    LevelObject &o = _level.objects[size_t(index)];
    w = std::clamp(w, 1, _level.width - o.x);
    h = std::clamp(h, 1, _level.height - o.y);
    if (w == o.w && h == o.h)
        return;
    edit();
    o.w = w;
    o.h = h;
}

std::string Editor::nextId(const std::string &type) const {
    for (int n = 1;; ++n) {
        const std::string id = type + std::to_string(n);
        if (std::none_of(_level.objects.begin(), _level.objects.end(),
                         [&](const LevelObject &o) { return o.prop("id") == id; }))
            return id;
    }
}

int Editor::objectAt(int tx, int ty) const {
    for (int i = int(_level.objects.size()) - 1; i >= 0; --i) {
        const LevelObject &o = _level.objects[size_t(i)];
        int w = 0;
        int h = 0;
        objectSize(o, w, h);
        if (tx >= o.x && ty >= o.y && tx < o.x + w && ty < o.y + h)
            return i;
    }
    return -1;
}

void Editor::resizeLevel(int w, int h, int dx, int dy) {
    w = std::clamp(w, 1, kMaxLevelSize);
    h = std::clamp(h, 1, kMaxLevelSize);
    if (w == _level.width && h == _level.height && dx == 0 && dy == 0)
        return;
    edit();
    _level.resize(w, h, dx, dy);
    _selected = -1;
    _picking = false;
    _viewX += dx * kTileSize;
    _viewY += dy * kTileSize;
    message(text::format("The level is %d x %d tiles", w, h));
}

void Editor::edit() {
    // A stroke of the mouse is one change to undo, however many tiles it drew.
    if (_inStroke && _strokeSaved)
        return;
    _strokeSaved = _inStroke;
    _undo.push_back(_level);
    if (_undo.size() > kUndoDepth)
        _undo.erase(_undo.begin());
    _redo.clear();
    _dirty = true;
}

void Editor::undo() {
    if (_undo.empty()) {
        message("Nothing to undo");
        return;
    }
    newStroke();
    _redo.push_back(std::move(_level));
    _level = std::move(_undo.back());
    _undo.pop_back();
    _dirty = true;
    _selected = -1;
    _picking = false;
}

void Editor::redo() {
    if (_redo.empty()) {
        message("Nothing to redo");
        return;
    }
    newStroke();
    _undo.push_back(std::move(_level));
    _level = std::move(_redo.back());
    _redo.pop_back();
    _dirty = true;
    _selected = -1;
    _picking = false;
}

void Editor::newStroke() {
    // What a held button does after this is a step of its own; an object being dragged may be gone, or another.
    _strokeSaved = false;
    _dragObject = -1;
    _resizing = false;
}

std::filesystem::path Editor::levelsDir() const {
    if (const auto found = fs::findDirectory(_dir, kLevelsFolder))
        return *found;
    std::error_code ec;
    std::filesystem::create_directories(_dir / kLevelsFolder, ec);
    return _dir / kLevelsFolder;
}

std::filesystem::path Editor::levelPath(const std::string &file) const {
    const std::filesystem::path dir = levelsDir();
    const auto found = fs::findFile(dir, file);
    return found ? *found : dir / file;
}

bool Editor::save() {
    if (const Error e = saveLevel(levelPath(_file), _level)) {
        message("Couldn't save " + _file + ": " + e.message);
        return false;
    }
    _dirty = false;
    if (_projectDirty) {
        const auto ini = fs::findFile(_dir, kProjectFile);
        if (const Error e = writeText(ini ? *ini : _dir / kProjectFile, writeProject(_project))) {
            message("Couldn't save game.ini: " + e.message);
            return false;
        }
        _projectDirty = false;
    }
    if (_tilesDirty && !saveTiles())
        return false;
    message("Saved " + _file);
    return true;
}

bool Editor::saveTiles() {
    // What couldn't be read isn't here to be saved again, so it's written over only when the maker says so.
    if (!_art.tilesProblem().empty() && !std::exchange(_overwriteTiles, false)) {
        message(_art.tilesProblem());
        confirm("The game's tiles couldn't be read. Save over them with these settings?",
                {{"Save Over",
                  [this] {
                      _overwriteTiles = true;
                      save();
                  }},
                 {"Don't Save", [this] { message("The tiles' settings aren't saved"); }}});
        return false;
    }
    // The engine's tiles are copied into the game to keep settings of the game's own with them.
    if (!_art.ownTiles() && !writeFile(_dir / "tiles.png", image::encodePng(_art.tiles().image))) {
        message("Couldn't save tiles.png");
        return false;
    }
    const std::string text = writeTileInfo(_art.tiles().info);
    const auto ini = fs::findFile(_dir, "tiles.ini");
    if (const Error e = writeText(ini ? *ini : _dir / "tiles.ini", text)) {
        message("Couldn't save tiles.ini: " + e.message);
        return false;
    }
    // Read back as the game will read it, so that a file it wouldn't take is told of now.
    const std::vector<TileInfo> kept = _art.tiles().info;
    _artProblems = _art.load(_dir);
    std::vector<TileInfo> &info = _art.tiles().info;
    const size_t both = std::min(kept.size(), info.size());
    if (std::equal(kept.begin(), kept.begin() + std::ptrdiff_t(both), info.begin())) {
        _tilesDirty = false;
        return true;
    }
    // The settings stay as they were set, for each tile the picture still has, to be saved again.
    std::copy_n(kept.begin(), both, info.begin());
    message("tiles.ini doesn't read back as it was set" +
            (_artProblems.empty() ? std::string() : ": " + _artProblems.front()));
    return false;
}

std::vector<std::string> Editor::levelFiles() const {
    return gameFiles(kLevelsFolder, ".lvl");
}

std::vector<std::string> Editor::allFiles(const char *folder, const char *extension) const {
    std::vector<std::string> files;
    const auto dir = folder[0] ? fs::findDirectory(_dir, folder) : std::optional<std::filesystem::path>(_dir);
    if (!dir)
        return files;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(*dir, ec))
        if (entry.is_regular_file(ec) && hasExtension(entry.path(), extension))
            files.push_back(entry.path().filename().string());
    std::stable_sort(files.begin(), files.end());
    return files;
}

std::vector<std::string> Editor::gameFiles(const char *folder, const char *extension) const {
    std::vector<std::string> files = allFiles(folder, extension);
    std::erase_if(files, [](const std::string &file) { return !plainFileName(file); });
    return files;
}

bool Editor::openLevel(const std::string &file) {
    if (!plainFileName(file)) {
        message(badFileName(file));
        return false;
    }
    Level level;
    const std::filesystem::path path = levelPath(file);
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        message(file + " isn't in levels/");
        return false;
    }
    if (const Error e = loadLevel(path, level, _art.tiles().count())) {
        message(file + ": " + e.message);
        return false;
    }
    _level = std::move(level);
    _file = file;
    _dirty = false;
    _undo.clear();
    _redo.clear();
    _selected = -1;
    _picking = false;
    _viewX = _viewY = 0;
    for (const LevelObject &o : _level.objects)
        if (o.type == "start") {
            _viewX = o.x * kTileSize - kMapW / (2 * _zoom);
            _viewY = o.y * kTileSize - kMapH / (2 * _zoom);
            break;
        }
    pan(0, 0);
    if (_layer == Layer::kObjects) {
        const ObjectSpec *spec = findObjectSpec(_placing);
        if (spec && spec->where != Where::kBoth)
            _placing = "start";
    }
    message("Opened " + file);
    return true;
}

bool Editor::newLevel(const std::string &name, LevelKind kind) {
    std::string file = name;
    if (!hasExtension(file, ".lvl"))
        file += ".lvl";
    if (!plainFileName(file)) {
        message("A level's file name is letters, numbers, - and _");
        return false;
    }
    std::error_code ec;
    if (std::filesystem::exists(levelPath(file), ec)) {
        message(file + " is already a level of this game's");
        return false;
    }
    Level level;
    level.name = std::filesystem::path(file).stem().string();
    level.kind = kind;
    if (kind == LevelKind::kMap) {
        level.create(40, 30);
        level.sky = {0, 0, 0};
        for (int y = 0; y < level.height; ++y)
            for (int x = 0; x < level.width; ++x) {
                level.setTile(kBackPlane, x, y, tile::kMapGrass);
                if (x == 0 || y == 0 || x == level.width - 1 || y == level.height - 1)
                    level.setTile(kFrontPlane, x, y, tile::kMapTree);
            }
        level.objects.push_back({"start", 4, 4, 1, 1, {}});
    } else {
        level.create(60, 20);
        level.sky = {85, 170, 255};
        for (int x = 0; x < level.width; ++x) {
            level.setTile(kFrontPlane, x, 17, tile::kGrass);
            level.setTile(kFrontPlane, x, 18, tile::kDirt);
            level.setTile(kFrontPlane, x, 19, tile::kDirt);
        }
        level.objects.push_back({"start", 2, 16, 1, 1, {}});
        level.objects.push_back({"exit", 56, 15, 1, 1, {}});
    }
    if (const Error e = saveLevel(levelsDir() / file, level)) {
        message("Couldn't make " + file + ": " + e.message);
        return false;
    }
    return openLevel(file);
}

bool Editor::saveAs(const std::string &name) {
    std::string file = name;
    if (!hasExtension(file, ".lvl"))
        file += ".lvl";
    if (!plainFileName(file)) {
        message("A level's file name is letters, numbers, - and _");
        return false;
    }
    std::error_code ec;
    if (std::filesystem::exists(levelPath(file), ec)) {
        message(file + " is already a level of this game's");
        return false;
    }
    _file = file;
    return save();
}

void Editor::showPanel(Panel panel) {
    _panel = _panel == panel ? Panel::kPalette : panel;
    if (_panel == Panel::kCheck)
        checkNow();
    _openTop = 0;
}

void Editor::checkNow() {
    const std::vector<std::string> files = levelFiles();
    _problems = checkLevel(_level, [&](const std::string &file) {
        return std::find(files.begin(), files.end(), file) != files.end() || (_file == file);
    });
    for (const std::string &problem : _artProblems)
        _problems.push_back(problem);
    for (const std::string &file : badlyNamedFiles(_dir))
        _problems.push_back(badFileName(file));
}

void Editor::askLeave() {
    if (!dirty()) {
        leave(Result::kGame);
        return;
    }
    confirm("Save the changes before leaving the editor?", {{"Save",
                                                             [this] {
                                                                 if (save())
                                                                     leave(Result::kGame);
                                                             }},
                                                            {"Don't Save", [this] { leave(Result::kGame); }},
                                                            {"Stay", [] {}}});
}

void Editor::askOpen(const std::string &file) {
    // A name it can't open is told at once, not after asking about saving.
    if (!_dirty || !plainFileName(file)) {
        openLevel(file);
        return;
    }
    confirm("Save the changes to " + _file + " first?", {{"Save",
                                                          [this, file] {
                                                              if (save())
                                                                  openLevel(file);
                                                          }},
                                                         {"Don't Save", [this, file] { openLevel(file); }},
                                                         {"Stay", [] {}}});
}

void Editor::askNew(const std::string &file, LevelKind kind) {
    if (!_dirty) {
        newLevel(file, kind);
        return;
    }
    confirm("Save the changes to " + _file + " first?", {{"Save",
                                                          [this, file, kind] {
                                                              if (save())
                                                                  newLevel(file, kind);
                                                          }},
                                                         {"Don't Save", [this, file, kind] { newLevel(file, kind); }},
                                                         {"Stay", [] {}}});
}

void Editor::confirm(const std::string &text, std::vector<Choice> choices) {
    _confirmText = text;
    _choices = std::move(choices);
}

void Editor::choose(size_t index) {
    if (index >= _choices.size())
        return;
    const auto action = _choices[index].second;
    _choices.clear();
    action();
}

void Editor::leave(Result result) {
    _result = result;
    _done = true;
}

void Editor::typeInto(const std::string &label, const std::string &text,
                      std::function<void(const std::string &)> commit) {
    _field.label = label;
    _field.text = text;
    _field.commit = std::move(commit);
    _field.active = true;
    _sys.setTextInput(true);
}

void Editor::endField() {
    _field.active = false;
    _sys.setTextInput(false);
}

void Editor::pan(int dx, int dy) {
    // Kept on the level; a level smaller than the view is in its middle.
    const auto clampView = [](int at, int view, int size) {
        return size <= view ? (size - view) / 2 : std::clamp(at, 0, size - view);
    };
    _viewX = clampView(_viewX + dx, kMapW / _zoom, _level.width * kTileSize);
    _viewY = clampView(_viewY + dy, kMapH / _zoom, _level.height * kTileSize);
}

void Editor::zoom(int by) {
    const int to = std::clamp(_zoom + by, kMinZoom, kMaxZoom);
    if (to == _zoom)
        return;
    // The middle of the view stays where it is.
    const int cx = _viewX + kMapW / (2 * _zoom);
    const int cy = _viewY + kMapH / (2 * _zoom);
    _zoom = to;
    _viewX = cx - kMapW / (2 * _zoom);
    _viewY = cy - kMapH / (2 * _zoom);
    pan(0, 0);
}

bool Editor::toTile(int sx, int sy, int &tx, int &ty) const {
    if (sx < 0 || sx >= kMapW || sy < kMapTop || sy >= kMapTop + kMapH)
        return false;
    tx = floorDiv(_viewX + sx / _zoom, kTileSize);
    ty = floorDiv(_viewY + (sy - kMapTop) / _zoom, kTileSize);
    return true;
}

int Editor::paletteRows() const {
    return (_art.tiles().count() + kPaletteColumns - 1) / kPaletteColumns;
}

int Editor::paletteCell(int sx, int sy) const {
    if (_layer == Layer::kObjects || _panel != Panel::kPalette || !_choices.empty() || _help)
        return -1;
    if (sx < kPaletteX || sy < kPaletteY || sx >= kPaletteX + kPaletteColumns * kCell ||
        sy >= kPaletteY + kPaletteRows * kCell)
        return -1;
    const int index = ((sy - kPaletteY) / kCell + _paletteTop) * kPaletteColumns + (sx - kPaletteX) / kCell;
    return index < _art.tiles().count() ? index : -1;
}

void Editor::playtest(bool fromMouse) {
    if (_field.active)
        endField();
    Carried carried;
    carried.lives = std::max(1, _project.lives);
    carried.ammo = std::max(0, _project.ammo);
    carried.nextLife = _project.extraLife;
    _test.emplace(_level, _file, _art.tiles(), _project, _testSkill, carried);
    int tx = 0;
    int ty = 0;
    if (fromMouse && toTile(_mouseX, _mouseY, tx, ty) && _level.inside(tx, ty))
        _test->startAt(tx * kTileUnits + kTileUnits / 2, (ty + 1) * kTileUnits);
    _testCamera.follow(*_test, kScreenW, kScreenH, true);
    _input.setPlaying(true);
    _input.clear();
    _testLast = 0;
    _testBehind = 0;
    _testMessage.clear();
    _sounds.music(!_level.music.empty() ? _level.music : _level.kind == LevelKind::kMap ? _project.mapMusic : "");
}

void Editor::stopTest(const std::string &why) {
    _test.reset();
    _input.setPlaying(false);
    _sounds.music("");
    _leftDown = _rightDown = _middleDown = false;
    message(why);
}

void Editor::testEvent(const Event &ev) {
    if (ev.type == EventType::kKeyDown && ev.key == key::kEscape && !ev.repeat) {
        stopTest("Back from trying the level");
        return;
    }
    if (!_testMessage.empty()) {
        if ((ev.type == EventType::kKeyDown && !ev.repeat) || ev.type == EventType::kMouseDown ||
            ev.type == EventType::kJoyButtonDown) {
            _testMessage.clear();
            _input.clear();
        }
        return;
    }
    _input.event(ev);
}

void Editor::testFrame() {
    const uint64_t now = _sys.getMillis();
    if (_testLast == 0)
        _testLast = now;
    _testBehind += (now - _testLast) * kTicksPerSecond;
    _testLast = now;
    _input.frame(_sys, now);
    for (int ticks = 0; _testBehind >= 1000 && ticks < 5; ++ticks) {
        _testBehind -= 1000;
        if (!_testMessage.empty())
            continue;
        World &world = *_test;
        world.tick(_input.takeControls());
        for (const Sfx sfx : world.takeSounds())
            _sounds.play(sfx);
        world.takeCheckpoint();
        _testCamera.follow(world, kScreenW, kScreenH, false);
        _testMessage = world.takeMessage();
        if (world.outcome() == Outcome::kDied) {
            world.respawn();
            _testCamera.follow(world, kScreenW, kScreenH, true);
        } else if (world.outcome() == Outcome::kExited) {
            stopTest("The player reached the exit");
            draw();
            return;
        } else if (world.outcome() == Outcome::kEnter) {
            _testMessage = "Here the player would enter " + world.enterLevel() + ".";
            world.cancelEnter();
        }
    }
    if (_testBehind >= 5000)
        _testBehind = 0;
    drawTest();
    if (_testBehind < 1000)
        _sys.delayMillis(2);
}

} // namespace reluva::platformer
