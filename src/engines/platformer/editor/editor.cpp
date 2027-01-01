// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/editor/editor.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/platformer/editor/level_files.h"
#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/demo.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "image/image.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace reluva::platformer {

namespace {

// The zooms, as the screen's pixels to the level's, from the smallest.
constexpr std::pair<int, int> kZooms[] = {{1, 4}, {1, 2}, {1, 1}, {2, 1}, {3, 1}, {4, 1}};
constexpr int kZoomCount = int(std::size(kZooms));

int floorDiv(int a, int b) {
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

bool hasExtension(const std::filesystem::path &file, const char *extension) {
    std::string ext = file.extension().string();
    for (char &c : ext)
        c = char(std::tolower(uint8_t(c)));
    return ext == extension;
}

// The type's name with the first number no object of the level's has.
std::string freeId(const Level &level, const std::string &type, const std::set<std::string> &kept = {}) {
    for (int n = 1;; ++n) {
        const std::string id = type + std::to_string(n);
        if (!kept.count(id) && std::none_of(level.objects.begin(), level.objects.end(),
                                            [&](const LevelObject &o) { return o.prop("id") == id; }))
            return id;
    }
}

// Each of an object's links that's set, to read or change.
template<typename Visit>
void eachLink(LevelObject &o, Visit visit) {
    const ObjectSpec *spec = findObjectSpec(o.type);
    if (!spec)
        return;
    for (const PropSpec &prop : spec->props)
        if (const auto link = o.props.find(prop.key); prop.kind == PropKind::kLink && link != o.props.end())
            visit(link->second);
}

// Sets a property as the file keeps it: an empty value, or the type's own, left out. Whether it changed.
bool putProp(LevelObject &o, const std::string &key, const std::string &value) {
    const ObjectSpec *spec = findObjectSpec(o.type);
    const PropSpec *prop = spec ? findPropSpec(*spec, key) : nullptr;
    const bool fallback = value.empty() || (prop && value == prop->fallback);
    const auto it = o.props.find(key);
    if (fallback ? it == o.props.end() : (it != o.props.end() && it->second == value))
        return false;
    if (fallback)
        o.props.erase(key);
    else
        o.props[key] = value;
    return true;
}

// Whether two levels have the same tiles and objects: all a selection changes.
bool sameTiles(const Level &a, const Level &b) {
    return a.planes == b.planes && a.objects == b.objects;
}

// The rectangle around the tiles some of a level's objects cover, and a region if given; one or the other at least.
Editor::Region boxAround(const Level &level, const std::vector<int> &objects,
                         const std::optional<Editor::Region> &with) {
    int left = with ? with->x : level.width;
    int top = with ? with->y : level.height;
    int right = with ? with->x + with->w : 0;
    int bottom = with ? with->y + with->h : 0;
    for (const int i : objects) {
        const LevelObject &o = level.objects[size_t(i)];
        int w = 0;
        int h = 0;
        objectSize(o, w, h);
        left = std::min(left, o.x);
        top = std::min(top, o.y);
        right = std::max(right, o.x + w);
        bottom = std::max(bottom, o.y + h);
    }
    return {left, top, right - left, bottom - top};
}

// The ruler's measure: across and up or down in tiles, and the straight line's length to a tenth.
std::string rulerText(const Editor::Region &line) {
    const int across = std::abs(line.w);
    const int down = line.h;
    // The square root of the length squared in hundredths, rounded: tenths of a tile.
    const int64_t squared = 100 * (int64_t(across) * across + int64_t(down) * down);
    int64_t tenths = 0;
    while ((tenths + 1) * (tenths + 1) <= squared)
        ++tenths;
    if (squared - tenths * tenths > tenths)
        ++tenths;
    return text::format("Ruler: %d across, %d %s, %lld.%lld tiles straight", across, std::abs(down),
                        down < 0 ? "up" : "down", (long long)(tenths / 10), (long long)(tenths % 10));
}

// "1 object", "3 objects".
std::string counted(size_t n, const char *one, const char *many) {
    return std::to_string(n) + " " + (n == 1 ? one : many);
}

} // namespace

Editor::Editor(System &sys, const GameTarget &target, audio::Mixer *mixer, audio::MidiPlayer::MakeSynth instruments)
    : _sys(sys), _target(target), _dir(target.path), _sounds(mixer, target.path, std::move(instruments)) {
    _screen.create(kEditorW, kEditorH, PixelFormat::kRGBA32);
    _mapSurface.create(kMapW, kMapH, PixelFormat::kRGBA32);
    _testScreen.create(screenWidth(target), kScreenH, PixelFormat::kRGBA32);
    _preview.create(screenWidth(target), kScreenH, PixelFormat::kRGBA32);
}

Error Editor::open() {
    if (const Error e = loadProject(_dir, _project))
        return e;
    _artProblems = _art.load(_dir);
    for (const std::string &problem : _artProblems)
        log::warning("Platformer: %s; the engine's own art is used for it", problem.c_str());
    computeTileColours();
    readTexts();
    _input.configure(_target.settings);
    if (const Error e = _sys.initGraphics(kEditorW, kEditorH, PixelFormat::kRGBA32))
        return e;
    _sys.setWindowTitle(_project.title + " - Level Editor");
    _sounds.music("");
    _episode = _project.episodes.empty() ? -1 : 0;
    if (!openLevel(firstLevel())) {
        const std::vector<std::string> files = levelFiles();
        if ((files.empty() || !openLevel(files.front())) && !newLevel("level1.lvl", LevelKind::kLevel))
            return Error::fail("the game's " + levelsFolderName() + "/ folder can't be written to");
    }
    message(_artProblems.empty() ? "F1 shows the editor's keys" : _artProblems.front());
    return Error::success();
}

Editor::Result Editor::run() {
    while (step()) {}
    _sys.setTextInput(false);
    _textInput = false;
    _sounds.music("");
    return _result;
}

bool Editor::step() {
    Event ev;
    while (_sys.pollEvent(ev)) {
        if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
            if (!dirty() || _sys.confirmQuit("Changes to " + unsavedNames() + " aren't saved. Leave without them?",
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
    // A change made by a click, a key or the panel is a step at once; a drag's, once it's let go.
    if (!_inStroke)
        takeStep();
    syncTextInput();
    // The Art panel's music plays only while it's open.
    if (!_test && _panel != Panel::kArt && !_sounds.playing().empty())
        _sounds.music("");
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
        if (_finding && findIn())
            _findEdit.insert(ev.text);
        else if (_field.active)
            _field.edit.insert(ev.text);
        else if (_panel == Panel::kTexts && _choices.empty() && !_help)
            textType(ev.text);
        break;
    default:
        break;
    }
}

void Editor::key(const Event &ev) {
    const bool ctrl = (ev.mods & keymod::kCtrl) != 0;
    const bool shift = (ev.mods & keymod::kShift) != 0;
    if (_finding && !findIn()) {
        _finding = false;
        syncTextInput();
    }
    if (_finding) {
        findKey(ev);
        return;
    }
    if (_field.active) {
        fieldKey(ev);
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
    if (_panel == Panel::kPixels && pixelKey(ev))
        return;
    if (_panel == Panel::kTexts && textKey(ev))
        return;
    if (ctrl) {
        if (ev.key == 'z')
            shift ? redo() : undo();
        else if (ev.key == 'y')
            redo();
        else if (ev.key == 's')
            save();
        else if (ev.key == 'o')
            showPanel(Panel::kOpen);
        else if (ev.key == 'c' && shift)
            askSaveStamp();
        else if (ev.key == 'c')
            copy();
        else if (ev.key == 'x')
            cut();
        else if (ev.key == 'v' && shift)
            showPanel(Panel::kStamps);
        else if (ev.key == 'v')
            pasteHere();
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
    case key::kPageDown: {
        const int page = _panel == Panel::kOpen || _panel == Panel::kCheck || _panel == Panel::kArt ||
                                 _panel == Panel::kGroups || _panel == Panel::kStamps
                             ? _panelPage
                             : kPaletteRows;
        scrollPanel(ev.key == key::kPageUp ? -page : page);
        break;
    }
    case key::kTab:
        setLayer(Layer((int(_layer) + 1) % 3));
        break;
    case '1':
        if (shift)
            show(Shown::kBack, !_backShown);
        else
            setLayer(Layer::kBack);
        break;
    case '2':
        if (shift)
            show(Shown::kFront, !_frontShown);
        else
            setLayer(Layer::kFront);
        break;
    case '3':
        setLayer(Layer::kObjects);
        break;
    case 'd':
        setTool(Tool::kDraw);
        break;
    case 'b':
        setTool(Tool::kRect);
        break;
    case 'f':
        setTool(Tool::kFill);
        break;
    case 'p':
        setTool(Tool::kPick);
        break;
    case 'e':
        setTool(Tool::kErase);
        break;
    case 'a':
        // The group shown in the Groups panel, or back to the brush's tiles.
        if (groupBrush()) {
            setBrushGroup(-1);
            message("Painting with tiles");
        } else if (_art.tiles().groups.empty()) {
            message("No tile groups yet: the Groups panel makes them");
        } else {
            setBrushGroup(std::clamp(_groupShown, 0, int(_art.tiles().groups.size()) - 1));
        }
        break;
    case 'i':
        if (_panel == Panel::kArt) {
            const std::vector<FrameGroup> frames = frameGroups(builtinSprites().frames, _art.ownFrames());
            editFramePixels(!_artFrame.empty() || frames.empty() ? _artFrame : frames.front().frames.front());
        } else
            editTilePixels(_tileShown);
        break;
    case 's':
        // A region is of the planes, whichever is edited: from the objects, to the front one.
        if (_layer == Layer::kObjects)
            setLayer(Layer::kFront);
        setTool(Tool::kSelect);
        message("Drag over the level to select its tiles and objects");
        break;
    case 'g':
        show(Shown::kGrid, !_grid);
        break;
    case 't':
        editText(_textShown);
        break;
    case 'o':
        show(Shown::kObjects, !_objectsShown);
        break;
    case 'k':
        show(Shown::kBackdrop, !_backdropShown);
        break;
    case 'n':
        show(Shown::kMinimap, !_minimap);
        break;
    case 'v':
        show(Shown::kFrame, !_frame);
        break;
    case 'r':
        show(Shown::kReach, !_reachShown);
        break;
    case 'm':
        show(Shown::kRuler, !_rulerOn);
        break;
    case 'w':
        show(Shown::kEffects, !_effectsShown);
        break;
    case '=':
    case '+':
        zoomBy(1);
        break;
    case '-':
        zoomBy(-1);
        break;
    case key::kDelete:
    case key::kBackspace:
        deleteSelection();
        break;
    case key::kEscape:
        if (_picking) {
            _picking = false;
            message("");
        } else if (_rulerOn) {
            show(Shown::kRuler, false);
        } else if (_region || !_chosen.empty()) {
            dropSelection();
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
    if (_field.active && _field.box && ev.button == MouseButton::kLeft && boxText().contains(_mouseX, _mouseY)) {
        const Region box = boxText();
        _boxDrag = true;
        pointText(_field.edit, kBoxColumns, _field.top, box.x, box.y, ev, false);
        return;
    }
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
    if (_panel == Panel::kPixels) {
        // Over the picture, the mouse draws on it; the level isn't shown, nor edited.
        if (ev.button != MouseButton::kMiddle && _mouseX < kMapW && _mouseY >= kMapTop) {
            (right ? _rightDown : _leftDown) = true;
            pixelMouse(_mouseX, _mouseY, right, true);
        }
        return;
    }
    if (_panel == Panel::kTexts) {
        // Over the text, a click puts the cursor there; the level isn't shown, nor edited.
        if (ev.button == MouseButton::kLeft) {
            _leftDown = true;
            textMouse(ev, false);
        }
        return;
    }
    if (ev.button == MouseButton::kMiddle) {
        _middleDown = true;
        return;
    }
    if (const auto box = minimapBox(); box && !right && box->contains(_mouseX, _mouseY)) {
        _minimapDrag = true;
        minimapTo(_mouseX, _mouseY);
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
    // The ruler measures, editing nothing; the right button takes it away.
    if (_rulerOn) {
        _measuring = !right;
        if (right)
            _rulerLine.reset();
        else
            _rulerLine = Region{tx, ty, 0, 0};
        message(right ? "Drag over the level to measure; M or Esc puts the ruler away" : rulerText(*_rulerLine));
        return;
    }
    (right ? _rightDown : _leftDown) = true;
    _shiftHeld = (ev.mods & keymod::kShift) != 0;
    _inStroke = true;
    _strokeSaved = false;
    _dragged = false;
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
    if (_boxDrag && _field.active && _field.box) {
        const Region box = boxText();
        pointText(_field.edit, kBoxColumns, _field.top, box.x, box.y, ev, true);
        return;
    }
    if (_panel == Panel::kPixels) {
        if (_leftDown || _rightDown)
            pixelMouse(_mouseX, _mouseY, _rightDown, false);
        return;
    }
    if (_panel == Panel::kTexts) {
        if (_leftDown)
            textMouse(ev, true);
        return;
    }
    if (_middleDown) {
        // In the level's pixels times zoomIn(), so that a slow drag zoomed in moves the view in the end.
        _panRestX -= dx * zoomOut();
        _panRestY -= dy * zoomOut();
        pan(_panRestX / zoomIn(), _panRestY / zoomIn());
        _panRestX %= zoomIn();
        _panRestY %= zoomIn();
        return;
    }
    if (_paletteFrom >= 0) {
        if (const int cell = paletteCell(_mouseX, _mouseY); cell >= 0)
            _paletteTo = cell;
        return;
    }
    if (_minimapDrag) {
        minimapTo(_mouseX, _mouseY);
        return;
    }
    int tx = 0;
    int ty = 0;
    if (_measuring) {
        if (toTile(_mouseX, _mouseY, tx, ty) && _rulerLine) {
            _rulerLine->w = tx - _rulerLine->x;
            _rulerLine->h = ty - _rulerLine->y;
            message(rulerText(*_rulerLine));
        }
        return;
    }
    if (!(_leftDown || _rightDown) || !toTile(_mouseX, _mouseY, tx, ty) || (tx == _lastTx && ty == _lastTy))
        return;
    _dragged = true;
    // What's moved, or a rectangle marked, goes by the tile the mouse is on alone.
    if (_moving || _marking) {
        _lastTx = tx;
        _lastTy = ty;
        mapClick(tx, ty, _rightDown, false);
        return;
    }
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
    if (std::exchange(_boxDrag, false))
        return;
    if (_panel == Panel::kPixels || _panel == Panel::kTexts) {
        _leftDown = _rightDown = false;
        _pixStroke = false;
        return;
    }
    if (_minimapDrag || _measuring) {
        _minimapDrag = _measuring = false;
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
        _brushGroup = -1;
        _tileShown = from;
        if (_tool == Tool::kPick || _tool == Tool::kErase || _tool == Tool::kSelect)
            setTool(Tool::kDraw);
        return;
    }
    if (!_leftDown && !_rightDown)
        return;
    const bool right = _rightDown;
    _leftDown = _rightDown = false;
    int tx = _lastTx;
    int ty = _lastTy;
    toTile(_mouseX, _mouseY, tx, ty);
    dragEnded(tx, ty, right);
    _dragObject = -1;
    _resizing = false;
    _inStroke = false;
}

void Editor::dragEnded(int tx, int ty, bool right) {
    if (_marking) {
        if (_layer == Layer::kObjects)
            chooseObjects(_dragX, _dragY, tx, ty);
        else if (_tool == Tool::kSelect)
            selectRegion(_dragX, _dragY, tx, ty);
    } else if (_moving) {
        // One of several chosen, clicked and not dragged, is chosen alone.
        if (!_dragged && _layer == Layer::kObjects && _dragObject >= 0)
            chooseObject(_dragObject);
    } else if (_toggleOnUp >= 0) {
        // Shift and a click chooses or not; Shift and a drag sized an area, which is then the one chosen.
        if (_dragged && _resizing)
            chooseObject(_toggleOnUp);
        else
            chooseObject(_toggleOnUp, true);
    } else if (_layer != Layer::kObjects) {
        if (_tool == Tool::kRect)
            rectangle(_dragX, _dragY, tx, ty, right);
        else if (_tool == Tool::kPick)
            pickBrush(_dragX, _dragY, tx, ty);
    }
    _marking = false;
    _moving = false;
    _toggleOnUp = -1;
}

void Editor::wheel(const Event &ev) {
    if (ev.wheelY == 0)
        return;
    const bool ctrl = (ev.mods & keymod::kCtrl) != 0;
    const bool shift = (ev.mods & keymod::kShift) != 0;
    if (_mouseX >= kPanelX) {
        scrollPanel(-ev.wheelY);
        return;
    }
    if (_panel == Panel::kPixels)
        return;
    if (_panel == Panel::kTexts) {
        // The cursor, and with it the lines shown, three lines a step.
        TextFile &f = shownText();
        for (int i = 0; i < 3 * std::abs(ev.wheelY); ++i)
            ev.wheelY > 0 ? f.edit.up(kTextsColumns) : f.edit.down(kTextsColumns);
        // Typed after it is another step to undo, as after the cursor's moved by a key.
        f.run = 0;
        textCursorMoved();
        return;
    }
    if (ctrl)
        zoomBy(ev.wheelY > 0 ? 1 : -1);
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
    case Tool::kSelect:
        selectClick(tx, ty, right, first);
        break;
    }
}

void Editor::selectClick(int tx, int ty, bool right, bool first) {
    if (!first) {
        if (_moving)
            moveTo(tx, ty);
        return;
    }
    if (right) {
        dropSelection();
        return;
    }
    if (_region && _region->contains(tx, ty)) {
        beginMove(tx, ty);
        return;
    }
    markRegion(std::nullopt);
    _marking = true;
}

void Editor::objectClick(int tx, int ty, bool right, bool first) {
    if (_picking) {
        if (!first)
            return;
        const int target = objectAt(tx, ty);
        if (target < 0 || _chosen.empty() || isChosen(target)) {
            message("Click the object to link to; Esc to stop");
            return;
        }
        // A target without a name is given one, in the same step as the link: the click's.
        if (_level.objects[size_t(target)].prop("id").empty())
            setProp(target, "id", nextId(_level.objects[size_t(target)].type));
        const std::string id = _level.objects[size_t(target)].prop("id");
        setChosenProp(_pickingKey, id);
        _picking = false;
        message("Linked to " + id);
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
        if (_shiftHeld) {
            // Shift: an object chosen or not once let go, an area sized if dragged; from no object, a box.
            if (found >= 0) {
                const ObjectSpec *spec = findObjectSpec(_level.objects[size_t(found)].type);
                _toggleOnUp = found;
                _dragObject = found;
                _resizing = spec && spec->area;
            } else {
                _marking = true;
            }
            return;
        }
        if (found >= 0 && _chosen.size() > 1 && isChosen(found)) {
            _dragObject = found;
            beginMove(tx, ty);
            return;
        }
        if (found >= 0) {
            chooseObject(found);
            _dragObject = found;
            const LevelObject &o = _level.objects[size_t(found)];
            const ObjectSpec *spec = findObjectSpec(o.type);
            _resizing = false;
            _grabX = tx - o.x;
            _grabY = ty - o.y;
            if (spec)
                message(spec->help);
        } else {
            const int placed = placeObject(_placing, tx, ty);
            _chosen.clear();
            if (placed >= 0)
                _chosen.push_back(placed);
            _dragObject = placed;
            _resizing = false;
            if (placed >= 0) {
                _grabX = tx - _level.objects[size_t(placed)].x;
                _grabY = ty - _level.objects[size_t(placed)].y;
            }
        }
        return;
    }
    if (_moving) {
        moveTo(tx, ty);
        return;
    }
    if (_dragObject < 0 || _dragObject >= int(_level.objects.size()) || (_toggleOnUp >= 0 && !_resizing))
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
    closePixels();
    _layer = layer;
    _picking = false;
    // The planes have the region, the Objects layer the objects chosen.
    if (layer != Layer::kObjects)
        _chosen.clear();
    else
        markRegion(std::nullopt);
    _panel = Panel::kPalette;
}

void Editor::setTool(Tool tool) {
    _tool = tool;
    if (tool != Tool::kSelect)
        markRegion(std::nullopt);
}

void Editor::setBrush(uint16_t tile) {
    _brush = {tile};
    _brushW = _brushH = 1;
    _brushGroup = -1;
    _tileShown = tile;
}

void Editor::setBrushGroup(int group) {
    const std::vector<TileGroup> &groups = _art.tiles().groups;
    _brushGroup = group >= 0 && group < int(groups.size()) ? group : -1;
    if (_brushGroup < 0)
        return;
    _groupShown = _brushGroup;
    if (_tool == Tool::kPick || _tool == Tool::kSelect)
        setTool(Tool::kDraw);
    message("Painting with " + groups[size_t(_brushGroup)].name + ": its tiles picked by their neighbours");
}

const TileGroup *Editor::groupBrush() const {
    const std::vector<TileGroup> &groups = _art.tiles().groups;
    return _brushGroup >= 0 && _brushGroup < int(groups.size()) ? &groups[size_t(_brushGroup)] : nullptr;
}

void Editor::autoPaint(const std::vector<PlacedTile> &painted) {
    const std::vector<PlacedTile> changes = autotile(_level, plane(), _art.tiles(), groupBrush(), painted);
    bool any = false;
    for (const PlacedTile &c : changes) {
        // A group may name a tile the picture no longer has, put back by undo after it was made smaller.
        if (c.tile >= _art.tiles().count())
            continue;
        if (!any)
            edit();
        any = true;
        _level.setTile(plane(), c.x, c.y, c.tile);
    }
}

std::string Editor::groupName(const std::string &typed) {
    const std::string name = text::trim(typed);
    if (name.empty() || int(name.size()) > kMaxGroupName || name.find_first_of("[]") != std::string::npos) {
        message(text::format("A group's name is 1 to %d characters, without [ or ]", kMaxGroupName));
        return {};
    }
    return name;
}

int Editor::addGroup(const std::string &typed) {
    std::vector<TileGroup> &groups = _art.tiles().groups;
    const std::string name = groupName(typed);
    if (name.empty())
        return -1;
    if (std::any_of(groups.begin(), groups.end(), [&](const TileGroup &g) { return g.name == name; })) {
        message("There's a group named " + name + " already");
        return -1;
    }
    if (int(groups.size()) >= kMaxGroups) {
        message(text::format("A game has at most %d groups", kMaxGroups));
        return -1;
    }
    edit(Part::kTiles);
    TileGroup group;
    group.name = name;
    // Painted, it puts down the tile shown, till it has rules of its own.
    const int tile = std::clamp(_tileShown, 1, std::max(1, _art.tiles().count() - 1));
    group.rules.push_back({0, 0, {uint16_t(tile)}});
    groups.push_back(std::move(group));
    _groupShown = int(groups.size()) - 1;
    _ruleShown = 0;
    message("Made the group " + name);
    return _groupShown;
}

bool Editor::setGroup(int index, const TileGroup &group) {
    std::vector<TileGroup> &groups = _art.tiles().groups;
    if (index < 0 || index >= int(groups.size()))
        return false;
    if (group.name != groups[size_t(index)].name) {
        if (groupName(group.name) != group.name)
            return false;
        for (size_t i = 0; i < groups.size(); ++i)
            if (int(i) != index && groups[i].name == group.name) {
                message("There's a group named " + group.name + " already");
                return false;
            }
    }
    if (group == groups[size_t(index)])
        return true;
    edit(Part::kTiles);
    groups[size_t(index)] = group;
    return true;
}

void Editor::deleteGroup(int index) {
    std::vector<TileGroup> &groups = _art.tiles().groups;
    if (index < 0 || index >= int(groups.size()))
        return;
    edit(Part::kTiles);
    const std::string name = groups[size_t(index)].name;
    groups.erase(groups.begin() + index);
    if (_brushGroup == index)
        _brushGroup = -1;
    else if (_brushGroup > index)
        --_brushGroup;
    _groupShown = std::clamp(_groupShown, 0, std::max(0, int(groups.size()) - 1));
    _ruleShown = 0;
    message("Deleted the group " + name + "; the level's tiles stay as they are");
}

Plane Editor::plane() const {
    return _layer == Layer::kBack ? kBackPlane : kFrontPlane;
}

void Editor::paint(int tx, int ty) {
    if (_layer == Layer::kObjects)
        return;
    if (const TileGroup *group = groupBrush()) {
        if (!_level.inside(tx, ty))
            return;
        // A piece of the group already is picked again; anything else is made one first.
        const uint16_t there = _level.tile(plane(), tx, ty);
        autoPaint({{tx, ty, group->isPiece(there) ? there : groupTile(*group)}});
        return;
    }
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
    if (groupBrush()) {
        autoPaint({{tx, ty, 0}});
        return;
    }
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
    const TileGroup *group = groupBrush();
    if (!erase && !group && _brushW == 1 && _brushH == 1 && _brush[0] == from)
        return;
    std::vector<PlacedTile> filled;
    std::vector<uint8_t> seen(size_t(_level.width) * size_t(_level.height), 0);
    std::vector<std::pair<int, int>> todo = {{tx, ty}};
    while (!todo.empty()) {
        const auto [x, y] = todo.back();
        todo.pop_back();
        if (!_level.inside(x, y) || seen[size_t(y) * size_t(_level.width) + size_t(x)] || _level.tile(p, x, y) != from)
            continue;
        seen[size_t(y) * size_t(_level.width) + size_t(x)] = 1;
        filled.push_back({x, y, erase ? uint16_t(0) : group ? groupTile(*group) : brushAt(x, y, tx, ty)});
        todo.push_back({x + 1, y});
        todo.push_back({x - 1, y});
        todo.push_back({x, y + 1});
        todo.push_back({x, y - 1});
    }
    if (group) {
        autoPaint(filled);
        return;
    }
    edit();
    for (const PlacedTile &f : filled)
        _level.setTile(p, f.x, f.y, f.tile);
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
    if (const TileGroup *group = groupBrush()) {
        std::vector<PlacedTile> box;
        for (int y = top; y <= bottom; ++y)
            for (int x = left; x <= right; ++x)
                box.push_back({x, y, erase ? uint16_t(0) : groupTile(*group)});
        autoPaint(box);
        return;
    }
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
    _brushGroup = -1;
    _tileShown = _brush.front();
    setTool(Tool::kDraw);
    message(_brushW * _brushH == 1 ? text::format("Picked tile %d", _brush.front())
                                   : text::format("Picked %d x %d tiles", _brushW, _brushH));
}

int Editor::placeObject(const std::string &placing, int tx, int ty) {
    std::string type = placing;
    std::string kind;
    if (placing.starts_with(kPlaceEnemy)) {
        type = "enemy";
        kind = placing.substr(std::string_view(kPlaceEnemy).size());
        if (enemyTypeIndex(_project, kind) < 0) {
            message("game.ini has no enemy type " + kind);
            return -1;
        }
    }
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
    if (!kind.empty())
        o.props["kind"] = kind;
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
    message(kind.empty() ? std::string(spec->help)
                         : _project.enemies[size_t(enemyTypeIndex(_project, kind))].shownName() +
                               ": one of the game's own enemy types (Game panel, Enemies)");
    return int(_level.objects.size()) - 1;
}

bool Editor::addEnemyType(const std::string &name) {
    if (!enemyTypeName(name)) {
        message("An enemy type's name is up to 32 letters, digits, - and _");
        return false;
    }
    if (enemyTypeIndex(_project, name) >= 0) {
        message("The game has an enemy type called " + name + " already");
        return false;
    }
    edit(Part::kGame);
    _project.enemies.push_back(enemyDefaults(EnemyMove::kWalk, name));
    _enemyShown = int(_project.enemies.size()) - 1;
    message("Made the enemy type " + name + ": it walks, as the Walker does, till its parts are changed");
    return true;
}

void Editor::deleteEnemyType(int index) {
    if (index < 0 || size_t(index) >= _project.enemies.size())
        return;
    edit(Part::kGame);
    const std::string name = _project.enemies[size_t(index)].name;
    _project.enemies.erase(_project.enemies.begin() + index);
    message("Deleted the enemy type " + name + "; levels' enemies of it are left, for Check to show");
}

bool Editor::addWeapon(const std::string &name) {
    if (!enemyTypeName(name)) {
        message("A weapon's name is up to 32 letters, digits, - and _");
        return false;
    }
    if (weaponIndex(_project, name) >= 0) {
        message("The game has a weapon called " + name + " already");
        return false;
    }
    if (int(_project.weapons.size()) >= kMaxWeapons) {
        message(text::format("A game has %d weapons at most", kMaxWeapons));
        return false;
    }
    edit(Part::kGame);
    Weapon w;
    w.name = name;
    _project.weapons.push_back(std::move(w));
    _weaponShown = int(_project.weapons.size()) - 1;
    message("Made the weapon " + name +
            ": it fires as the blaster does till its parts are changed, and a Weapon "
            "object in a level gives it");
    return true;
}

void Editor::deleteWeapon(int index) {
    if (index < 0 || size_t(index) >= _project.weapons.size())
        return;
    edit(Part::kGame);
    const std::string name = _project.weapons[size_t(index)].name;
    _project.weapons.erase(_project.weapons.begin() + index);
    _weaponShown = std::clamp(_weaponShown, 0, std::max(0, int(_project.weapons.size()) - 1));
    message("Deleted the weapon " + name + "; levels' pickups of it are left, for Check to show");
}

bool Editor::setWeaponPart(int index, const char *key, const std::string &value) {
    if (index < 0 || size_t(index) >= _project.weapons.size())
        return false;
    Weapon w = _project.weapons[size_t(index)];
    if (std::string_view(key) == "label")
        w.label = value;
    else if (!platformer::setWeaponPart(w, key, value))
        return false;
    if (w == _project.weapons[size_t(index)])
        return true;
    edit(Part::kGame);
    _project.weapons[size_t(index)] = std::move(w);
    return true;
}

bool Editor::addItem(const std::string &name) {
    if (!enemyTypeName(name)) {
        message("An item's name is up to 32 letters, digits, - and _");
        return false;
    }
    if (itemIndex(_project, name) >= 0) {
        message("The game has an item called " + name + " already");
        return false;
    }
    if (int(_project.items.size()) >= kMaxItems) {
        message(text::format("A game has %d items at most", kMaxItems));
        return false;
    }
    edit(Part::kGame);
    ItemType item;
    item.name = name;
    _project.items.push_back(std::move(item));
    _itemShown = int(_project.items.size()) - 1;
    message("Made the item " + name + ": a bomb till its Use is changed; an Item to Carry object in a level gives it");
    return true;
}

void Editor::deleteItem(int index) {
    if (index < 0 || size_t(index) >= _project.items.size())
        return;
    edit(Part::kGame);
    const std::string name = _project.items[size_t(index)].name;
    _project.items.erase(_project.items.begin() + index);
    _itemShown = std::clamp(_itemShown, 0, std::max(0, int(_project.items.size()) - 1));
    message("Deleted the item " + name +
            "; levels' pickups of it, and doors asking for it, are left for Check to show");
}

bool Editor::setItemPart(int index, const char *key, const std::string &value) {
    if (index < 0 || size_t(index) >= _project.items.size())
        return false;
    ItemType item = _project.items[size_t(index)];
    if (std::string_view(key) == "label")
        item.label = value;
    else if (!platformer::setItemPart(item, key, value))
        return false;
    if (item == _project.items[size_t(index)])
        return true;
    edit(Part::kGame);
    _project.items[size_t(index)] = std::move(item);
    return true;
}

bool Editor::setEnemyTypePart(int index, const char *key, const std::string &value) {
    if (index < 0 || size_t(index) >= _project.enemies.size())
        return false;
    EnemyType type = _project.enemies[size_t(index)];
    const EnemyMove was = type.move;
    if (!setEnemyPart(type, key, value))
        return false;
    if (type.move != was) {
        // As game.ini would read with its move changed: what it leaves out is the new way's.
        const EnemyType from = enemyDefaults(was);
        const EnemyType to = enemyDefaults(type.move);
        for (const EnemyPart &part : enemyParts())
            if (std::string_view(part.key) != "move" &&
                enemyPartValue(type, part.key) == enemyPartValue(from, part.key))
                setEnemyPart(type, part.key, enemyPartValue(to, part.key));
    }
    if (type == _project.enemies[size_t(index)])
        return true;
    edit(Part::kGame);
    _project.enemies[size_t(index)] = std::move(type);
    return true;
}

void Editor::deleteObject(int index) {
    if (index < 0 || index >= int(_level.objects.size()))
        return;
    edit();
    _level.objects.erase(_level.objects.begin() + index);
    std::erase(_chosen, index);
    for (int &i : _chosen)
        if (i > index)
            --i;
    _picking = false;
}

void Editor::setProp(int index, const std::string &key, const std::string &value) {
    if (index < 0 || index >= int(_level.objects.size()))
        return;
    const bool naming = key == "id";
    const std::string was = _level.objects[size_t(index)].prop("id");
    // Two of one name would leave a link to it working either.
    if (naming && !value.empty() && value != was &&
        std::any_of(_level.objects.begin(), _level.objects.end(),
                    [&](const LevelObject &other) { return other.prop("id") == value; })) {
        message("Another object here is named " + value);
        return;
    }
    LevelObject o = _level.objects[size_t(index)];
    if (!putProp(o, key, value))
        return;
    // What a box held before is its pickup's, not the new one's.
    if (const ObjectSpec *box = findObjectSpec("box"); o.type == "box" && key == "holds" && box)
        std::erase_if(o.props, [&](const auto &prop) { return !findPropSpec(*box, prop.first); });
    edit();
    _level.objects[size_t(index)] = std::move(o);
    // A name changed, the links to it follow it, in the same step; one taken away leaves them for Check to show.
    if (naming && !was.empty() && !value.empty())
        renameLinks(was, value);
}

void Editor::renameLinks(const std::string &from, const std::string &to) {
    const int links = renameLinksIn(_level, from, to);
    message(links == 0 ? "Renamed " + from + " to " + to
                       : text::format("Renamed %s to %s, and the %s to it", from.c_str(), to.c_str(),
                                      counted(size_t(links), "link", "links").c_str()));
    if (_level.kind == LevelKind::kMap)
        askArrivals(from, to);
}

void Editor::askArrivals(const std::string &from, const std::string &to) {
    // Exits in other levels arriving at it here, by its name: changed in their files, so only when asked.
    std::vector<std::pair<std::filesystem::path, Level>> changed;
    int exits = 0;
    for (const std::string &file : levelFiles()) {
        if (sameLevelFile(file, _file))
            continue;
        Level level;
        if (loadLevel(levelPath(file), level, _art.tiles().count()))
            continue;
        if (const int n = renameArrivalsIn(level, _file, from, to); n > 0) {
            exits += n;
            changed.push_back({levelPath(file), std::move(level)});
        }
    }
    if (changed.empty())
        return;
    const std::string said = _status;
    confirm(text::format("%s in %s arrive%s at %s. Change them to arrive at %s too? Their files are saved at once.",
                         exits == 1 ? "An exit" : (std::to_string(exits) + " exits").c_str(),
                         counted(changed.size(), "other level", "other levels").c_str(), exits == 1 ? "s" : "",
                         from.c_str(), to.c_str()),
            {{"Change Them",
              [this, changed, said] {
                  for (const auto &[path, level] : changed)
                      if (const Error e = saveLevel(path, level)) {
                          message("Couldn't save " + path.filename().string() + ": " + e.message);
                          return;
                      }
                  message(said + "; the exits elsewhere arrive at it too");
              }},
             {"Leave Them", [this, said] { message(said + "; exits elsewhere still arrive at the old name"); }}});
}

void Editor::setChosenProp(const std::string &key, const std::string &value) {
    std::vector<LevelObject> objects = _level.objects;
    bool changed = false;
    for (const int i : _chosen) {
        const ObjectSpec *spec = findObjectSpec(objects[size_t(i)].type);
        if (spec && findPropSpec(*spec, key) && putProp(objects[size_t(i)], key, value))
            changed = true;
    }
    if (!changed)
        return;
    edit();
    _level.objects = std::move(objects);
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
    return freeId(_level, type);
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

std::vector<int> Editor::objectsIn(const Region &region) const {
    std::vector<int> found;
    for (size_t i = 0; i < _level.objects.size(); ++i)
        if (region.contains(_level.objects[i].x, _level.objects[i].y))
            found.push_back(int(i));
    return found;
}

bool Editor::isChosen(int index) const {
    return std::binary_search(_chosen.begin(), _chosen.end(), index);
}

void Editor::selectRegion(int x0, int y0, int x1, int y1) {
    const int left = std::max(0, std::min(x0, x1));
    const int right = std::min(_level.width - 1, std::max(x0, x1));
    const int top = std::max(0, std::min(y0, y1));
    const int bottom = std::min(_level.height - 1, std::max(y0, y1));
    if (_layer == Layer::kObjects)
        setLayer(Layer::kFront);
    setTool(Tool::kSelect);
    markRegion(std::nullopt);
    if (left > right || top > bottom)
        return;
    markRegion(Region{left, top, right - left + 1, bottom - top + 1});
    message(text::format("%d x %d tiles, ", _region->w, _region->h) +
            counted(objectsIn(*_region).size(), "object", "objects") + ": Ctrl+C copies, Ctrl+X cuts, a drag moves");
}

void Editor::chooseObject(int index, bool toggle) {
    if (index < 0 || index >= int(_level.objects.size()))
        return;
    _picking = false;
    if (!toggle) {
        _chosen = {index};
        return;
    }
    if (isChosen(index))
        std::erase(_chosen, index);
    else
        _chosen.insert(std::upper_bound(_chosen.begin(), _chosen.end(), index), index);
}

void Editor::chooseObjects(int x0, int y0, int x1, int y1) {
    const Region box = {std::min(x0, x1), std::min(y0, y1), std::abs(x1 - x0) + 1, std::abs(y1 - y0) + 1};
    for (const int i : objectsIn(box))
        if (!isChosen(i))
            chooseObject(i, true);
    message(counted(_chosen.size(), "object", "objects") + " chosen");
}

void Editor::dropSelection() {
    newStroke();
    markRegion(std::nullopt);
    _chosen.clear();
    _picking = false;
}

void Editor::markRegion(std::optional<Region> region) {
    _region = region;
    _regionUnder.clear();
    _regionObjects.reset();
}

std::vector<int> Editor::regionObjects() const {
    return !_region ? std::vector<int>() : _regionObjects ? *_regionObjects : objectsIn(*_region);
}

void Editor::beginMove(int tx, int ty) {
    _moving = true;
    _moveFrom = _level;
    _grabX = tx;
    _grabY = ty;
    if (_layer == Layer::kObjects) {
        _moveRegion.reset();
        _carried = _chosen;
    } else {
        _moveRegion = _region;
        _moveUnder = _regionUnder;
        _carried = regionObjects();
    }
}

void Editor::moveTo(int tx, int ty) {
    const Level &from = _moveFrom;
    // The box around all that moves, kept in the level; an object outside it already isn't pushed in.
    const Region box = boxAround(from, _carried, _moveRegion);
    const int dx = std::clamp(tx - _grabX, std::min(0, -box.x), std::max(0, from.width - box.x - box.w));
    const int dy = std::clamp(ty - _grabY, std::min(0, -box.y), std::max(0, from.height - box.y - box.h));
    Level next = from;
    if (_moveRegion) {
        // The region's tiles go as a block, its empty ones too, and leave what they lay over.
        const Region &r = *_moveRegion;
        const Region to = {r.x + dx, r.y + dy, r.w, r.h};
        std::vector<uint16_t> under;
        size_t i = 0;
        for (int p = 0; p < kPlanes; ++p)
            for (int y = r.y; y < r.y + r.h; ++y)
                for (int x = r.x; x < r.x + r.w; ++x, ++i)
                    next.setTile(Plane(p), x, y, i < _moveUnder.size() ? _moveUnder[i] : 0);
        for (int p = 0; p < kPlanes; ++p)
            for (int y = to.y; y < to.y + to.h; ++y)
                for (int x = to.x; x < to.x + to.w; ++x)
                    under.push_back(next.tile(Plane(p), x, y));
        for (int p = 0; p < kPlanes; ++p)
            for (int y = r.y; y < r.y + r.h; ++y)
                for (int x = r.x; x < r.x + r.w; ++x)
                    next.setTile(Plane(p), x + dx, y + dy, from.tile(Plane(p), x, y));
        _region = to;
        _regionUnder = std::move(under);
        _regionObjects = _carried;
    }
    for (const int i : _carried) {
        next.objects[size_t(i)].x += dx;
        next.objects[size_t(i)].y += dy;
    }
    message(text::format("Moved by %d, %d tiles", dx, dy));
    if (sameTiles(next, _level))
        return;
    edit();
    _level = std::move(next);
}

std::string Editor::clipText() const {
    const std::string objects = counted(_clip.objects.size(), "object", "objects");
    return _clipTiles ? text::format("%d x %d tiles and ", _clip.width, _clip.height) + objects : objects;
}

std::optional<Stamp> Editor::selectionStamp() {
    Stamp taken;
    if (_layer == Layer::kObjects) {
        if (_chosen.empty()) {
            message("Choose objects to copy: Shift and a click, or Shift and a drag across them");
            return std::nullopt;
        }
        // Objects alone, in the box around them.
        const Region box = boxAround(_level, _chosen, std::nullopt);
        taken.piece.create(box.w, box.h);
        for (const int i : _chosen) {
            LevelObject o = _level.objects[size_t(i)];
            o.x -= box.x;
            o.y -= box.y;
            taken.piece.objects.push_back(std::move(o));
        }
        taken.tiles = false;
        return taken;
    }
    if (!_region) {
        message("Select a region to copy: S, then drag over the level");
        return std::nullopt;
    }
    const Region &r = *_region;
    taken.piece.create(r.w, r.h);
    for (int p = 0; p < kPlanes; ++p)
        for (int y = 0; y < r.h; ++y)
            for (int x = 0; x < r.w; ++x)
                taken.piece.setTile(Plane(p), x, y, _level.tile(Plane(p), r.x + x, r.y + y));
    for (const int i : regionObjects()) {
        LevelObject o = _level.objects[size_t(i)];
        o.x -= r.x;
        o.y -= r.y;
        taken.piece.objects.push_back(std::move(o));
    }
    return taken;
}

bool Editor::copy() {
    std::optional<Stamp> taken = selectionStamp();
    if (!taken)
        return false;
    _clip = std::move(taken->piece);
    _clipTiles = taken->tiles;
    message("Copied " + clipText());
    return true;
}

bool Editor::cut() {
    if (!copy())
        return false;
    deleteSelection();
    message("Cut " + clipText());
    return true;
}

void Editor::deleteSelection() {
    // A step of its own, in a drag too, as undo is.
    newStroke();
    if (_layer == Layer::kObjects) {
        if (_chosen.empty())
            return;
        std::vector<LevelObject> kept;
        for (size_t i = 0; i < _level.objects.size(); ++i)
            if (!isChosen(int(i)))
                kept.push_back(_level.objects[i]);
        edit();
        newStroke();
        _level.objects = std::move(kept);
        message("Deleted " + counted(_chosen.size(), "object", "objects"));
        _chosen.clear();
        _picking = false;
        return;
    }
    if (!_region)
        return;
    const Region r = *_region;
    Level next = _level;
    for (int p = 0; p < kPlanes; ++p)
        for (int y = r.y; y < r.y + r.h; ++y)
            for (int x = r.x; x < r.x + r.w; ++x)
                next.setTile(Plane(p), x, y, 0);
    std::vector<int> going = regionObjects();
    std::stable_sort(going.begin(), going.end());
    std::vector<LevelObject> kept;
    for (size_t i = 0; i < next.objects.size(); ++i)
        if (!std::binary_search(going.begin(), going.end(), int(i)))
            kept.push_back(std::move(next.objects[i]));
    next.objects = std::move(kept);
    if (sameTiles(next, _level))
        return;
    edit();
    newStroke();
    _level = std::move(next);
    // Emptied, it covers empty tiles, and the objects' places have changed.
    markRegion(r);
    message(text::format("Cleared %d x %d tiles", r.w, r.h));
}

bool Editor::paste(int tx, int ty) {
    // A step of its own, in a drag too, as undo is.
    newStroke();
    if (_clip.width <= 0) {
        message("Nothing to paste: copy a region (Select, S) or objects first");
        return false;
    }
    Level next = _level;
    Region pasted = {std::max(0, tx), std::max(0, ty), 0, 0};
    pasted.w = std::min(next.width, tx + _clip.width) - pasted.x;
    pasted.h = std::min(next.height, ty + _clip.height) - pasted.y;
    const bool tilesIn = _clipTiles && pasted.w > 0 && pasted.h > 0;
    // Kept, so that the paste dragged into place leaves them as they were.
    std::vector<uint16_t> under;
    if (tilesIn)
        for (int p = 0; p < kPlanes; ++p)
            for (int y = pasted.y; y < pasted.y + pasted.h; ++y)
                for (int x = pasted.x; x < pasted.x + pasted.w; ++x)
                    under.push_back(next.tile(Plane(p), x, y));
    if (tilesIn)
        for (int p = 0; p < kPlanes; ++p)
            for (int y = pasted.y; y < pasted.y + pasted.h; ++y)
                for (int x = pasted.x; x < pasted.x + pasted.w; ++x)
                    next.setTile(Plane(p), x, y, _clip.tile(Plane(p), x - tx, y - ty));
    // What can't go in is counted, to be told.
    int outside = 0;
    int unplaceable = 0;
    int starts = 0;
    int full = 0;
    const bool map = next.kind == LevelKind::kMap;
    bool hasStart =
        std::any_of(next.objects.begin(), next.objects.end(), [](const LevelObject &o) { return o.type == "start"; });
    std::vector<std::string> names; // the pasted objects' names in the clipboard, first to last
    const size_t first = next.objects.size();
    for (LevelObject o : _clip.objects) {
        o.x += tx;
        o.y += ty;
        int w = 0;
        int h = 0;
        objectSize(o, w, h);
        const ObjectSpec *spec = findObjectSpec(o.type);
        if (o.x < 0 || o.y < 0 || o.x + w > next.width || o.y + h > next.height) {
            ++outside;
        } else if (spec && ((spec->where == Where::kLevel && map) || (spec->where == Where::kMap && !map))) {
            ++unplaceable;
        } else if (o.type == "start" && hasStart) {
            ++starts;
        } else if (next.objects.size() >= size_t(kMaxObjects)) {
            ++full;
        } else {
            hasStart = hasStart || o.type == "start";
            names.push_back(o.prop("id"));
            o.props.erase("id");
            next.objects.push_back(std::move(o));
        }
    }
    // Links among the pasted objects go to each other's copies; to any other object, they stay, and no copy takes
    // the name they keep, so as not to be worked in its place.
    const std::set<std::string> pastedNames(names.begin(), names.end());
    std::set<std::string> kept;
    for (size_t i = first; i < next.objects.size(); ++i)
        eachLink(next.objects[i], [&](const std::string &to) {
            if (!pastedNames.count(to))
                kept.insert(to);
        });
    std::map<std::string, std::string> renamed; // a copied object's name, and its copy's
    for (size_t i = first; i < next.objects.size(); ++i)
        if (const std::string &name = names[i - first]; !name.empty()) {
            next.objects[i].props["id"] = freeId(next, next.objects[i].type, kept);
            renamed[name] = next.objects[i].props["id"];
        }
    for (size_t i = first; i < next.objects.size(); ++i)
        eachLink(next.objects[i], [&](std::string &to) {
            if (const auto copy = renamed.find(to); copy != renamed.end())
                to = copy->second;
        });
    const size_t added = next.objects.size() - first;
    const bool edge = (_clipTiles && (pasted.w < _clip.width || pasted.h < _clip.height)) || outside > 0;
    std::vector<std::string> left;
    if (unplaceable > 0)
        left.push_back(map ? "objects that go in levels" : "objects that go on maps");
    if (starts > 0)
        left.push_back("a second Player Start");
    if (full > 0)
        left.push_back("objects past the most a level holds");
    std::string why;
    for (size_t i = 0; i < left.size(); ++i)
        why += (i == 0 ? "; left out: " : ", ") + left[i];
    if (!tilesIn && added == 0) {
        message("Nothing pasted" + std::string(edge ? ": it would all be past the level's edge" : "") + why);
        return false;
    }
    std::vector<std::string> parts;
    if (tilesIn)
        parts.push_back(text::format("%d x %d tiles", pasted.w, pasted.h));
    if (added > 0)
        parts.push_back(counted(added, "object", "objects"));
    std::string said = "Pasted " + parts.front() + (parts.size() > 1 ? " and " + parts.back() : std::string());
    if (edge)
        said += ": the rest was past the level's edge";
    said += why;
    if (!sameTiles(next, _level)) {
        edit();
        newStroke();
        _level = std::move(next);
    }
    // What was pasted is chosen, to be dragged into place.
    if (_clipTiles) {
        if (_layer == Layer::kObjects)
            setLayer(Layer::kFront);
        setTool(Tool::kSelect);
        markRegion(tilesIn ? std::optional<Region>(pasted) : std::nullopt);
        if (tilesIn) {
            _regionUnder = std::move(under);
            _regionObjects.emplace();
            for (size_t i = first; i < _level.objects.size(); ++i)
                _regionObjects->push_back(int(i));
        }
    } else {
        if (_layer != Layer::kObjects)
            setLayer(Layer::kObjects);
        _chosen.clear();
        for (size_t i = first; i < _level.objects.size(); ++i)
            _chosen.push_back(int(i));
    }
    message(said);
    return true;
}

std::vector<std::string> Editor::stamps() const {
    return stampNames(_dir);
}

bool Editor::saveAsStamp(const std::string &name) {
    // The selection, else the clipboard; with neither, what to do.
    const bool chosen = _layer == Layer::kObjects ? !_chosen.empty() : _region.has_value();
    Stamp stamp;
    if (chosen) {
        std::optional<Stamp> taken = selectionStamp();
        if (!taken)
            return false;
        stamp = std::move(*taken);
    } else if (_clip.width > 0) {
        stamp.piece = _clip;
        stamp.tiles = _clipTiles;
    } else {
        message("Nothing to save as a stamp: select a region (S) or choose objects, or copy them, first");
        return false;
    }
    if (const Error err = saveStamp(_dir, name, stamp)) {
        message("Not saved: " + err.message);
        return false;
    }
    _stampChosen = name;
    readStamps();
    message(text::format("Saved %s as the stamp %s", chosen ? "the selection" : "the clipboard", name.c_str()));
    return true;
}

bool Editor::takeStamp(const std::string &name) {
    Stamp stamp;
    if (const Error err = loadStamp(_dir, name, stamp, _art.tiles().count())) {
        message("Not taken: " + err.message);
        return false;
    }
    _stampChosen = name;
    _clip = std::move(stamp.piece);
    _clipTiles = stamp.tiles;
    message("The stamp " + name + " is on the clipboard: Ctrl+V pastes it at the mouse");
    return true;
}

bool Editor::renameStampTo(const std::string &from, const std::string &to) {
    if (const Error err = renameStamp(_dir, from, to)) {
        message("Not renamed: " + err.message);
        return false;
    }
    if (_stampChosen == from)
        _stampChosen = to;
    readStamps();
    message("Renamed the stamp " + from + " to " + to);
    return true;
}

bool Editor::removeStamp(const std::string &name) {
    if (const Error err = deleteStamp(_dir, name)) {
        message("Not deleted: " + err.message);
        return false;
    }
    if (_stampChosen == name)
        _stampChosen.clear();
    readStamps();
    message("Deleted the stamp " + name);
    return true;
}

void Editor::readStamps() {
    _stampList.clear();
    for (const std::string &name : stampNames(_dir)) {
        Stamp stamp;
        std::string said;
        if (loadStamp(_dir, name, stamp, _art.tiles().count()))
            said = "(can't be used)";
        else if (stamp.tiles)
            said = text::format("%d x %d", stamp.piece.width, stamp.piece.height);
        else
            said = counted(stamp.piece.objects.size(), "object", "objects");
        _stampList.emplace_back(name, said);
    }
}

void Editor::askSaveStamp() {
    typeInto("Save as the stamp named", _stampChosen, [this](const std::string &typed) {
        if (typed.empty())
            return;
        if (!stampName(typed)) {
            message(text::format("A stamp's name is up to %d letters, numbers, - and _", kMaxStampName));
            return;
        }
        // A stamp's file is found in any case, so a name in another case is that stamp's, saved over under its own.
        const auto names = stampNames(_dir);
        const auto there = std::find_if(names.begin(), names.end(), [&](const std::string &name) {
            return text::toLower(name) == text::toLower(typed);
        });
        if (there == names.end()) {
            saveAsStamp(typed);
            return;
        }
        const std::string name = *there;
        confirm("There's a stamp " + name + " already. Save over it?",
                {{"Save Over", [this, name] { saveAsStamp(name); }}, {"Cancel", [] {}}});
    });
}

void Editor::askRenameStamp(const std::string &name) {
    typeInto("New name for the stamp " + name, name, [this, name](const std::string &typed) {
        if (!typed.empty() && typed != name)
            renameStampTo(name, typed);
    });
}

void Editor::askDeleteStamp(const std::string &name) {
    confirm("Delete the stamp " + name + " for good? It can't be undone.",
            {{"Delete", [this, name] { removeStamp(name); }}, {"Cancel", [] {}}});
}

void Editor::pasteHere() {
    int tx = 0;
    int ty = 0;
    if (!toTile(_mouseX, _mouseY, tx, ty)) {
        // The first whole tile at the view's top left, in the level.
        tx = std::clamp(floorDiv(_viewX + kTileSize - 1, kTileSize), 0, std::max(0, _level.width - 1));
        ty = std::clamp(floorDiv(_viewY + kTileSize - 1, kTileSize), 0, std::max(0, _level.height - 1));
    }
    paste(tx, ty);
}

std::vector<const PropSpec *> Editor::sharedProps() const {
    std::vector<const PropSpec *> shared;
    if (_chosen.empty())
        return shared;
    const ObjectSpec *first = findObjectSpec(_level.objects[size_t(_chosen.front())].type);
    if (!first)
        return shared;
    for (const PropSpec &prop : first->props) {
        // Each object's name is its own; a card asked for, only in a game with items.
        if (std::string_view(prop.key) == "id" || !propHere(prop, _level.kind) ||
            (std::string_view(prop.key) == "item" && _project.items.empty()))
            continue;
        const bool everyOne = std::all_of(_chosen.begin(), _chosen.end(), [&](int i) {
            const ObjectSpec *spec = findObjectSpec(_level.objects[size_t(i)].type);
            const PropSpec *same = spec ? findPropSpec(*spec, prop.key) : nullptr;
            return same && same->kind == prop.kind && same->min == prop.min && same->max == prop.max &&
                   std::equal(same->choices.begin(), same->choices.end(), prop.choices.begin(), prop.choices.end(),
                              [](const char *a, const char *b) { return std::string_view(a) == b; });
        });
        if (everyOne)
            shared.push_back(&prop);
    }
    return shared;
}

void Editor::resizeLevel(int w, int h, int dx, int dy) {
    w = std::clamp(w, 1, kMaxLevelSize);
    h = std::clamp(h, 1, kMaxLevelSize);
    if (w == _level.width && h == _level.height && dx == 0 && dy == 0)
        return;
    edit();
    _level.resize(w, h, dx, dy);
    dropSelection();
    _viewX += dx * kTileSize;
    _viewY += dy * kTileSize;
    message(text::format("The level is %d x %d tiles", w, h));
}

void Editor::edit(Part part) {
    dirtyFlag(part) = true;
    ++_revision;
    // A stroke of the mouse is one change to undo, however many tiles it drew.
    if (_inStroke && _strokeSaved)
        return;
    _strokeSaved = _inStroke;
    _history.begin(_level, _art.tiles(), _project);
}

bool &Editor::dirtyFlag(Part part) {
    return part == Part::kLevel ? _dirty : part == Part::kTiles ? _tilesDirty : _projectDirty;
}

void Editor::takeStep() {
    // What a held button does after this is a step of its own.
    _strokeSaved = false;
    _history.take(_level, _art.tiles(), _project);
}

void Editor::undo() {
    const std::string brush = groupBrush() ? groupBrush()->name : std::string();
    const Parts changed = _history.undo(_level, _art.tiles(), _project);
    if (changed == 0) {
        message("Nothing to undo");
        return;
    }
    keepBrushGroup(brush);
    undone(changed);
}

void Editor::redo() {
    const std::string brush = groupBrush() ? groupBrush()->name : std::string();
    const Parts changed = _history.redo(_level, _art.tiles(), _project);
    if (changed == 0) {
        message("Nothing to redo");
        return;
    }
    keepBrushGroup(brush);
    undone(changed);
}

void Editor::keepBrushGroup(const std::string &name) {
    // By its name, as a group made or deleted moves the others; gone, the brush is tiles again.
    if (name.empty())
        return;
    const std::vector<TileGroup> &groups = _art.tiles().groups;
    const auto it = std::find_if(groups.begin(), groups.end(), [&](const TileGroup &g) { return g.name == name; });
    _brushGroup = it == groups.end() ? -1 : int(it - groups.begin());
}

void Editor::undone(Parts changed) {
    ++_revision;
    // Back as it was saved, a part has nothing to save; anything else has, though it was saved since.
    for (const Part part : {Part::kLevel, Part::kTiles, Part::kGame})
        if ((changed & partBit(part)) != 0)
            dirtyFlag(part) = !_history.isSaved(part);
    dropSelection();
    pan(0, 0); // the view kept on a level made smaller
}

void Editor::newStroke() {
    // What a held button does after this is a step of its own; what's being dragged may be gone, or another.
    _strokeSaved = false;
    _dragObject = -1;
    _resizing = false;
    _toggleOnUp = -1;
    _marking = false;
    _moving = false;
}

std::string Editor::levelsFolderName() const {
    return levelsFolder(_project, _episode);
}

std::filesystem::path Editor::levelsDir() const {
    const std::string folder = levelsFolderName();
    if (const auto found = fs::findDirectory(_dir, folder))
        return *found;
    // levels/ as it's named, in any case, with the episode's own folder made in it.
    const auto levels = fs::findDirectory(_dir, kLevelsFolder);
    std::filesystem::path dir = levels ? *levels : _dir / kLevelsFolder;
    if (_episode >= 0 && !_project.episodes[size_t(_episode)].levels.empty())
        dir /= _project.episodes[size_t(_episode)].levels;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

std::string Editor::firstLevel() const {
    return episodeProject(_project, _episode).start;
}

std::filesystem::path Editor::levelPath(const std::string &file) const {
    const std::filesystem::path dir = levelsDir();
    const auto found = fs::findFile(dir, file);
    return found ? *found : dir / file;
}

bool Editor::save() {
    // What's saved is marked so in the history, to be back to by undo and redo.
    takeStep();
    if (const Error e = saveLevel(levelPath(_file), _level, _commentsFrom)) {
        message("Couldn't save " + _file + ": " + e.message);
        return false;
    }
    _dirty = false;
    _history.saved(Part::kLevel);
    if (_projectDirty) {
        const auto ini = fs::findFile(_dir, kProjectFile);
        if (const Error e = writeKeepingComments(ini ? *ini : _dir / kProjectFile, writeProject(_project))) {
            message("Couldn't save game.ini: " + e.message);
            return false;
        }
        _projectDirty = false;
        _history.saved(Part::kGame);
    }
    if (!saveTexts())
        return false;
    // The sprites first: reading the tiles back after their save reads the sprites too.
    if (_spritesDirty && !saveSprites())
        return false;
    if ((_tilesDirty || _tilePixelsDirty) && !saveTiles())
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
    // The engine's tiles are copied into the game to keep settings of the game's own with them; drawn on, the
    // picture's saved.
    if (!_art.ownTiles() || _tilePixelsDirty) {
        if (!writeFile(_dir / "tiles.png", image::encodePng(_art.tiles().image))) {
            message("Couldn't save tiles.png");
            return false;
        }
        // Once it's written, other levels may be given its tiles.
        ++_tileSaves;
    }
    if (_tilesDirty || !_art.ownTiles()) {
        const std::string text = writeTileInfo(_art.tiles().info, _art.tiles().groups);
        const auto ini = fs::findFile(_dir, "tiles.ini");
        if (const Error e = writeKeepingComments(ini ? *ini : _dir / "tiles.ini", text)) {
            message("Couldn't save tiles.ini: " + e.message);
            return false;
        }
    }
    if (readArtBack(true, false)) {
        _tilesDirty = false;
        _tilePixelsDirty = false;
        _history.saved(Part::kTiles);
        return true;
    }
    message("tiles.ini doesn't read back as it was set" +
            (_artProblems.empty() ? std::string() : ": " + _artProblems.front()));
    return false;
}

bool Editor::saveSprites() {
    if (!_art.spritesProblem().empty() && !std::exchange(_overwriteSprites, false)) {
        message(_art.spritesProblem());
        confirm("The game's sprites couldn't be read. Save over them with the frames drawn here?",
                {{"Save Over",
                  [this] {
                      _overwriteSprites = true;
                      save();
                  }},
                 {"Don't Save", [this] { message("The sprites drawn aren't saved"); }}});
        return false;
    }
    const SpriteSheet &own = _art.ownSprites();
    const auto png = fs::findFile(_dir, "sprites.png");
    if (!writeFile(png ? *png : _dir / "sprites.png", image::encodePng(own.image))) {
        message("Couldn't save sprites.png");
        return false;
    }
    // sprites.ini is written only when it doesn't say where each frame is already: a frame new, moved or resized,
    // or a handle moved.
    const auto ini = fs::findFile(_dir, "sprites.ini");
    std::string text;
    SpriteFrames there;
    if (!ini || !readText(*ini, text) || parseSpriteFrames(text, own.image.w, own.image.h, there) ||
        there != own.frames) {
        if (const Error e = writeKeepingComments(ini ? *ini : _dir / "sprites.ini", writeSpriteFrames(own.frames))) {
            message("Couldn't save sprites.ini: " + e.message);
            return false;
        }
    }
    if (readArtBack(false, true)) {
        _spritesDirty = false;
        return true;
    }
    message("sprites.png doesn't read back as it was drawn" +
            (_artProblems.empty() ? std::string() : ": " + _artProblems.front()));
    return false;
}

bool Editor::readArtBack(bool tilesSaved, bool spritesSaved) {
    const TileSet kept = _art.tiles();
    const SpriteSheet keptSprites = _art.ownSprites();
    _artProblems = _art.load(_dir);
    TileSet &tiles = _art.tiles();
    // Tiles added and not saved yet stay, with their settings, for the tiles' save to write.
    if (_tilePixelsDirty && !tilesSaved && (kept.image.w != tiles.image.w || kept.image.h != tiles.image.h))
        tiles = kept;
    const size_t both = std::min(kept.info.size(), tiles.info.size());
    bool same = true;
    if (tilesSaved) {
        // The groups as the file can have them: without tiles the picture hasn't.
        std::vector<TileGroup> groups = kept.groups;
        for (TileGroup &g : groups) {
            std::erase_if(g.joins, [&](uint16_t t) { return t >= tiles.count(); });
            for (TileRule &r : g.rules)
                std::erase_if(r.tiles, [&](uint16_t t) { return t >= tiles.count(); });
            std::erase_if(g.rules, [](const TileRule &r) { return r.tiles.empty(); });
            for (TileCondition &c : g.conditions)
                std::erase_if(c.tiles, [&](uint16_t t) { return t >= tiles.count(); });
            std::erase_if(g.conditions,
                          [](const TileCondition &c) { return c.ask == TileAsk::kTile && c.tiles.empty(); });
        }
        same = std::equal(kept.info.begin(), kept.info.begin() + std::ptrdiff_t(both), tiles.info.begin()) &&
               groups == tiles.groups &&
               (!_tilePixelsDirty || (kept.image.w == tiles.image.w && kept.image.h == tiles.image.h &&
                                      kept.image.rgba == tiles.image.rgba));
    }
    if (spritesSaved)
        same = keptSprites.frames == _art.ownFrames() && keptSprites.image.rgba == _art.ownSprites().image.rgba;
    // What was set or drawn stays as it was, for each tile the picture still has: saved, or to be saved again.
    std::copy_n(kept.info.begin(), both, tiles.info.begin());
    tiles.groups = kept.groups;
    if ((tilesSaved || _tilePixelsDirty) && kept.image.w == tiles.image.w && kept.image.h == tiles.image.h)
        tiles.image = kept.image;
    if (spritesSaved || _spritesDirty)
        _art.setOwnSprites(keptSprites);
    _history.retile(tiles);
    ++_revision;
    computeTileColours();
    return same;
}

bool Editor::parseLetters(const std::string &text, std::vector<TileCondition> &out) {
    out.clear();
    for (const std::string &part : text::split(text, ';')) {
        const std::string one = text::trim(part);
        if (one.empty())
            continue;
        std::string key;
        std::string value;
        TileCondition c;
        const bool letter = keyValue(one, key, value) && key.size() == 1 && key[0] >= 'A' && key[0] <= 'Z';
        if (!letter || !parseCondition(value, _art.tiles().count(), c)) {
            message("Each is <letter>=tile <numbers>, group <name>, solid or empty, A to Z; ';' between");
            return false;
        }
        c.letter = key[0];
        // tiles.ini can't hold a list of none.
        if (c.ask == TileAsk::kTile && c.tiles.empty()) {
            message(std::string("The letter ") + c.letter + " asks for no tile the picture has");
            return false;
        }
        if (std::any_of(out.begin(), out.end(), [&](const TileCondition &o) { return o.letter == c.letter; })) {
            message(std::string("The letter ") + c.letter + " is said twice");
            return false;
        }
        out.push_back(std::move(c));
    }
    return true;
}

bool Editor::parseTileNumbers(const std::string &text, std::vector<uint16_t> &out) {
    std::vector<std::string> words;
    out.clear();
    if (!splitWords(text, words) || int(words.size()) > kMaxRuleTiles) {
        message(text::format("Up to %d tile numbers, spaces between", kMaxRuleTiles));
        return false;
    }
    for (const std::string &word : words) {
        int tile = 0;
        if (!parseNumber(word, tile, 1, _art.tiles().count() - 1)) {
            message(text::format("Tiles are numbered 1 to %d", _art.tiles().count() - 1));
            return false;
        }
        out.push_back(uint16_t(tile));
    }
    return true;
}

std::vector<std::string> Editor::levelFiles() const {
    return gameFiles(levelsFolderName().c_str(), ".lvl");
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

std::vector<std::string> Editor::musicFiles() const {
    std::vector<std::string> files;
    for (const char *extension : kMusicExtensions)
        for (const std::string &file : gameFiles(kMusicFolder, extension))
            files.push_back(file);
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
        message(file + " isn't in " + levelsFolderName() + "/");
        return false;
    }
    if (const Error e = loadLevel(path, level, _art.tiles().count())) {
        message(file + ": " + e.message);
        return false;
    }
    _level = std::move(level);
    // As it's named in its folder, which a name in game.ini or a link may give in another case.
    _file = path.filename().string();
    _dirty = false;
    ++_revision;
    _fileChosen.clear();
    _rulerLine.reset();
    // The history is the level's: game.ini's and the tiles' changes not saved stay, to be saved with it.
    _history.reset(_level, _art.tiles(), _project);
    for (const Part part : {Part::kLevel, Part::kTiles, Part::kGame})
        if (!dirty(part))
            _history.saved(part);
    dropSelection(); // the clipboard stays, to be pasted here
    _viewX = _viewY = 0;
    for (const LevelObject &o : _level.objects)
        if (o.type == "start") {
            _viewX = o.x * kTileSize - viewW() / 2;
            _viewY = o.y * kTileSize - viewH() / 2;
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

std::string Editor::newFileName(const std::string &typed) {
    std::string file = typed;
    if (!hasExtension(file, ".lvl"))
        file += ".lvl";
    if (!plainFileName(file)) {
        message("A level's file name is letters, numbers, - and _");
        return {};
    }
    std::error_code ec;
    if (std::filesystem::exists(levelPath(file), ec)) {
        message(file + " is already a level of this game's");
        return {};
    }
    return file;
}

bool Editor::newLevel(const std::string &name, LevelKind kind) {
    const std::string file = newFileName(name);
    if (file.empty())
        return false;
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
    const std::string file = newFileName(name);
    if (file.empty())
        return false;
    const std::filesystem::path from = levelPath(_file);
    _file = file;
    _commentsFrom = from;
    const bool saved = save();
    _commentsFrom.clear();
    return saved;
}

std::vector<std::string> Editor::levelReferences(const std::string &file) const {
    std::vector<std::string> found;
    if (sameLevelFile(firstLevel(), file))
        found.push_back(std::string(kProjectFile) + ": First Level");
    for (const std::string &other : allFiles(levelsFolderName().c_str(), ".lvl")) {
        Level read;
        const Level *level = &_level;
        if (!sameLevelFile(other, _file)) {
            if (loadLevel(levelsDir() / other, read, _art.tiles().count()))
                continue;
            level = &read;
        }
        for (const std::string &what : levelNamesIn(*level, file))
            found.push_back(other + ": " + what);
    }
    return found;
}

bool Editor::renameLevel(const std::string &from, const std::string &typed) {
    if (_dirty || _projectDirty) {
        message("Save the changes first: renaming changes the game's files");
        return false;
    }
    std::error_code ec;
    const std::filesystem::path oldPath = levelPath(from);
    if (!plainFileName(from) || !std::filesystem::exists(oldPath, ec)) {
        message(from + " isn't in " + levelsFolderName() + "/");
        return false;
    }
    const std::string to = newFileName(typed);
    if (to.empty())
        return false;
    // Each level's names of it changed, the level renamed among them; one that can't be read can't be.
    std::vector<std::pair<std::filesystem::path, Level>> changed;
    std::vector<std::string> unreadable;
    int names = 0;
    int levels = 0;
    for (const std::string &file : allFiles(levelsFolderName().c_str(), ".lvl")) {
        const bool renamed = sameLevelFile(file, oldPath.filename().string());
        Level level;
        if (loadLevel(levelsDir() / file, level, _art.tiles().count())) {
            if (!renamed)
                unreadable.push_back(file);
            continue;
        }
        const int n = renameLevelIn(level, from, to);
        names += n;
        levels += n > 0 ? 1 : 0;
        if (n > 0)
            changed.push_back({renamed ? levelsDir() / to : levelsDir() / file, std::move(level)});
    }
    std::filesystem::rename(oldPath, levelsDir() / to, ec);
    if (ec) {
        message("Couldn't rename " + from + ": " + ec.message());
        return false;
    }
    for (const auto &[path, level] : changed)
        if (const Error e = saveLevel(path, level)) {
            message("Couldn't save " + path.filename().string() + ": " + e.message);
            return false;
        }
    Project project = _project;
    if (const int n = renameLevelIn(project, from, to, levelsFolderName()); n > 0) {
        const auto ini = fs::findFile(_dir, kProjectFile);
        if (const Error e = writeKeepingComments(ini ? *ini : _dir / kProjectFile, writeProject(project))) {
            message("Couldn't save game.ini: " + e.message);
            return false;
        }
        _project = project;
        names += n;
    }
    int saves = 0;
    for (int slot = 1; slot <= kSaveSlots; ++slot) {
        const std::filesystem::path file = saveFile(_target.savePath, slot);
        std::string text;
        Progress progress;
        // Only those of an episode whose levels are these.
        if (!readText(file, text) || parseProgress(text, progress) ||
            episodeOf(_project, progress.episode) == kNoEpisode ||
            text::toLower(levelsFolder(_project, episodeOf(_project, progress.episode))) !=
                text::toLower(levelsFolderName()) ||
            renameLevelIn(progress, from, to) == 0)
            continue;
        if (!writeText(file, writeProgress(progress)))
            ++saves;
    }
    // The level open is read again, as it may name it, or be it; the view stays where it was.
    const int viewX = _viewX;
    const int viewY = _viewY;
    const Layer layer = _layer;
    openLevel(sameLevelFile(_file, from) ? to : _file);
    _viewX = viewX;
    _viewY = viewY;
    _layer = layer;
    pan(0, 0);
    std::string said = text::format("Renamed %s to %s; %s to it changed", from.c_str(), to.c_str(),
                                    counted(size_t(names), "name", "names").c_str());
    if (levels > 0 || saves > 0)
        said += ", in " + counted(size_t(levels), "level", "levels") +
                (sameLevelFile(firstLevel(), to) ? ", game.ini" : "") + " and " +
                counted(size_t(saves), "saved game", "saved games");
    if (!unreadable.empty())
        said += "; " + unreadable.front() + (unreadable.size() > 1 ? " and others" : "") + " couldn't be read";
    message(said);
    return true;
}

bool Editor::duplicateLevel(const std::string &from, const std::string &typed) {
    if (_dirty && sameLevelFile(from, _file)) {
        message("Save the changes first: the copy is of the level as saved");
        return false;
    }
    std::error_code ec;
    const std::filesystem::path path = levelPath(from);
    if (!plainFileName(from) || !std::filesystem::exists(path, ec)) {
        message(from + " isn't in " + levelsFolderName() + "/");
        return false;
    }
    const std::string to = newFileName(typed);
    if (to.empty())
        return false;
    if (!std::filesystem::copy_file(path, levelsDir() / to, ec)) {
        message("Couldn't copy " + from + ": " + ec.message());
        return false;
    }
    message("Copied " + from + " to " + to + "; nothing names the copy yet");
    return true;
}

bool Editor::deleteLevel(const std::string &file) {
    // Any episode's first level, not only this one's: two episodes can share a folder.
    if (const std::vector<int> started = startedIn(_project, file, levelsFolderName()); !started.empty()) {
        if (_episode < 0)
            message("The first level can't be deleted: game.ini starts the game in it");
        else if (std::find(started.begin(), started.end(), _episode) != started.end())
            message("The first level can't be deleted: game.ini starts the episode in it");
        else
            message(file + " can't be deleted: it's the first level of the episode " +
                    _project.episodes[size_t(started.front())].shownName() + ", whose levels are in this folder too");
        return false;
    }
    std::error_code ec;
    const std::filesystem::path path = levelPath(file);
    if (!std::filesystem::exists(path, ec) || !std::filesystem::remove(path, ec)) {
        message("Couldn't delete " + file + (ec ? ": " + ec.message() : std::string()));
        return false;
    }
    const size_t left = levelReferences(file).size();
    if (sameLevelFile(file, _file)) {
        // Its changes went with it: the first level opened in its place.
        _dirty = false;
        if (!openLevel(firstLevel())) {
            const std::vector<std::string> files = levelFiles();
            if ((files.empty() || !openLevel(files.front())) && !newLevel("level1.lvl", LevelKind::kLevel))
                return true;
        }
    }
    _fileChosen.clear();
    message("Deleted " + file +
            (left == 0 ? std::string()
                       : "; " + counted(left, "place still names", "places still name") + " it, for Check to show"));
    return true;
}

bool Editor::unsavedFirst(const std::function<void()> &then) {
    if (!_dirty && !_projectDirty) {
        then();
        return true;
    }
    confirm("This changes the game's files: save the changes first?", {{"Save",
                                                                        [this, then] {
                                                                            if (save())
                                                                                then();
                                                                        }},
                                                                       {"Stay", [] {}}});
    return false;
}

void Editor::askRename(const std::string &file) {
    unsavedFirst([this, file] {
        typeInto("New file name for " + file, std::filesystem::path(file).stem().string(),
                 [this, file](const std::string &typed) {
                     const std::string to = newFileName(typed);
                     if (to.empty())
                         return;
                     const std::vector<std::string> refs = levelReferences(file);
                     std::string text = "Rename " + file + " to " + to + "?";
                     if (!refs.empty())
                         text += " " + counted(refs.size(), "place names", "places name") + " it, changed with it";
                     text += "; saved games in it follow it.";
                     confirm(text, {{"Rename", [this, file, to] { renameLevel(file, to); }}, {"Cancel", [] {}}});
                 });
    });
}

void Editor::askDuplicate(const std::string &file) {
    const auto copy = [this, file] {
        typeInto("Copy " + file + " as", "", [this, file](const std::string &typed) {
            if (!typed.empty())
                duplicateLevel(file, typed);
        });
    };
    if (_dirty && sameLevelFile(file, _file))
        unsavedFirst(copy);
    else
        copy();
}

void Editor::askDelete(const std::string &file) {
    if (!startedIn(_project, file, levelsFolderName()).empty()) {
        deleteLevel(file);
        return;
    }
    const std::vector<std::string> refs = levelReferences(file);
    std::string text = "Delete " + file + " for good? It can't be undone.";
    if (!refs.empty()) {
        text += "\nStill naming it:";
        for (size_t i = 0; i < refs.size() && i < 6; ++i)
            text += "\n" + refs[i];
        if (refs.size() > 6)
            text += text::format("\nand %d more", int(refs.size() - 6));
    }
    confirm(text, {{"Delete", [this, file] { deleteLevel(file); }}, {"Cancel", [] {}}});
}

bool Editor::openEpisode(int episode) {
    if (episode < 0 || episode >= int(_project.episodes.size())) {
        message("The game has no such episode");
        return false;
    }
    if (_dirty) {
        message("Save the changes first: the level open is the episode's");
        return false;
    }
    const int was = _episode;
    _episode = episode;
    _fileChosen.clear();
    _openTop = 0;
    if (!openLevel(firstLevel())) {
        const std::vector<std::string> files = levelFiles();
        if ((files.empty() || !openLevel(files.front())) && !newLevel("level1.lvl", LevelKind::kLevel)) {
            _episode = was;
            message("The episode's folder, " + levelsFolder(_project, episode) + "/, can't be written to");
            return false;
        }
    }
    message("Editing the episode " + _project.episodes[size_t(episode)].shownName() + ", in " + levelsFolderName() +
            "/");
    return true;
}

namespace {

// game.ini written, keeping its comments.
Error writeGameIni(const std::filesystem::path &dir, const Project &project) {
    const auto ini = fs::findFile(dir, kProjectFile);
    return writeKeepingComments(ini ? *ini : dir / kProjectFile, writeProject(project));
}

// The saved games that name no episode, and the plain scores.txt and times.txt the first episode reads till it has
// its own, made the first episode's, `id`, by name: so that, it taken out, they don't become the next one's.
void keepFirstEpisodeFiles(const std::filesystem::path &savePath, const std::string &id) {
    if (savePath.empty())
        return;
    for (int slot = 1; slot <= kSaveSlots; ++slot) {
        const std::filesystem::path file = saveFile(savePath, slot);
        std::string text;
        Progress progress;
        if (!readText(file, text) || parseProgress(text, progress) || !progress.episode.empty())
            continue;
        progress.episode = id;
        if (const Error e = writeText(file, writeProgress(progress)))
            log::warning("Platformer: %s", e.message.c_str());
    }
    for (const char *name : {"scores", "times"}) {
        std::error_code ec;
        const std::filesystem::path plain = episodeFile(savePath, name, "");
        const std::filesystem::path own = episodeFile(savePath, name, id);
        if (std::filesystem::exists(plain, ec) && !std::filesystem::exists(own, ec))
            std::filesystem::rename(plain, own, ec);
    }
}

} // namespace

bool Editor::newEpisode(const std::string &id) {
    if (_dirty || _projectDirty) {
        message("Save the changes first: a new episode is saved in game.ini at once");
        return false;
    }
    Project project = _project;
    // A game of one becomes the first of two, its levels where they are.
    if (project.episodes.empty()) {
        Episode first;
        first.id = "episode1";
        first.title = "Episode 1";
        project.episodes.push_back(first);
    }
    if (!enemyTypeName(id)) {
        message("An episode's id is up to 32 letters, digits, - and _");
        return false;
    }
    for (const Episode &other : project.episodes)
        if (text::toLower(other.id) == text::toLower(id)) {
            message("The game has an episode " + other.id + " already");
            return false;
        }
    if (int(project.episodes.size()) >= kMaxEpisodes) {
        message(text::format("A game has %d episodes at most", kMaxEpisodes));
        return false;
    }
    // Its folder named by its id, unless that's another episode's in any case, which the game, finding folders
    // whatever their case, would share: then by its id and a number, a folder not there yet.
    const auto whose = [&](const std::string &folder) -> const Episode * {
        for (size_t i = 0; i < project.episodes.size(); ++i)
            if (sameLevelFile(levelsFolder(project, int(i)), std::string(kLevelsFolder) + "/" + folder))
                return &project.episodes[i];
        return nullptr;
    };
    const auto there = [&](const std::string &folder) {
        return fs::findDirectory(_dir, std::string(kLevelsFolder) + "/" + folder).has_value();
    };
    constexpr size_t kLongest = 32; // an id's, and so a folder's (enemyTypeName)
    const Episode *sharing = whose(id);
    std::string folder = id;
    for (int n = 2; sharing && (whose(folder) || there(folder)); ++n) {
        const std::string number = "-" + std::to_string(n);
        folder = id.substr(0, kLongest - number.size()) + number;
    }
    const bool found = !sharing && there(folder);
    // Named now: the episodes are added to below, which can move them.
    const std::string sharer = sharing ? sharing->shownName() : std::string();
    Episode e;
    e.id = id;
    e.title = "Episode " + std::to_string(project.episodes.size() + 1);
    e.levels = folder;
    e.start = "level1.lvl";
    project.episodes.push_back(e);
    if (const Error err = writeGameIni(_dir, project)) {
        message("Couldn't save game.ini: " + err.message);
        return false;
    }
    _project = project;
    _history.reset(_level, _art.tiles(), _project);
    if (!openEpisode(int(_project.episodes.size()) - 1))
        return false;
    std::string where = "its levels in " + levelsFolderName() + "/";
    if (!sharer.empty())
        where += ", as " + std::string(kLevelsFolder) + "/" + id + "/ is the episode " + sharer + "'s";
    else if (found)
        where = "its levels those already in " + levelsFolderName() + "/";
    message("Made the episode " + id + ", " + where + "; game.ini saved");
    return true;
}

bool Editor::deleteEpisode(int episode) {
    if (episode < 0 || episode >= int(_project.episodes.size()))
        return false;
    if (_dirty || _projectDirty) {
        message("Save the changes first: deleting an episode saves game.ini at once");
        return false;
    }
    Project project = _project;
    const Episode gone = project.episodes[size_t(episode)];
    project.episodes.erase(project.episodes.begin() + episode);
    if (const Error err = writeGameIni(_dir, project)) {
        message("Couldn't save game.ini: " + err.message);
        return false;
    }
    // What names no episode is the first's: the first gone, what it had stays its, not the next's.
    if (episode == 0 && !project.episodes.empty())
        keepFirstEpisodeFiles(_target.savePath, gone.id);
    const std::string folder = levelsFolder(_project, episode);
    _project = project;
    _history.reset(_level, _art.tiles(), _project);
    // On to the first that's left, or the game's own levels.
    _episode = -1;
    if (!_project.episodes.empty())
        openEpisode(0);
    else if (!openLevel(firstLevel())) {
        const std::vector<std::string> files = levelFiles();
        if (!files.empty())
            openLevel(files.front());
    }
    message("Took the episode " + gone.id + " out of game.ini, which is saved; its levels are left in " + folder + "/");
    return true;
}

void Editor::askEpisode(int episode) {
    if (episode == _episode)
        return;
    unsavedFirst([this, episode] { openEpisode(episode); });
}

void Editor::askNewEpisode() {
    unsavedFirst([this] {
        const size_t n = std::max<size_t>(_project.episodes.size(), 1) + 1;
        typeInto("Id of the new episode (letters, digits, - and _)", "episode" + std::to_string(n),
                 [this](const std::string &t) {
                     if (!t.empty())
                         newEpisode(t);
                 });
    });
}

void Editor::askDeleteEpisode() {
    if (_episode < 0)
        return;
    const int episode = _episode;
    unsavedFirst([this, episode] {
        const Episode &e = _project.episodes[size_t(episode)];
        confirm("Take the episode " + e.shownName() + " out of game.ini? Its levels stay in " +
                    levelsFolder(_project, episode) + "/; its saved games can't be gone on with.",
                {{"Delete", [this, episode] { deleteEpisode(episode); }}, {"Cancel", [] {}}});
    });
}

void Editor::showPanel(Panel panel) {
    if (_panel == Panel::kPixels)
        closePixels();
    _panel = _panel == panel ? Panel::kPalette : panel;
    if (_panel == Panel::kCheck)
        checkNow();
    if (_panel == Panel::kStamps)
        readStamps();
    _openTop = 0;
    _artTop = 0;
}

void Editor::checkNow() {
    _art.setEnemyTypes(_project.enemies);
    _problems = checkGameFolder(_dir, _project, _art.tiles(), _file, &_level, nullptr, _episode);
    for (const std::string &problem : _artProblems)
        _problems.push_back({{}, problem});
    // The story and the ending as they're typed here, saved or not.
    std::map<std::string, std::string> texts;
    for (const GameText which : {GameText::kStory, GameText::kEnding})
        if (_texts[size_t(which)].readable)
            texts[gameTextFile(which)] = _texts[size_t(which)].edit.text();
    for (const std::string &problem : mediaProblems(_dir, _art, &texts, &_project))
        _problems.push_back({{}, problem});
    // The level being edited first, then the game's own, then each other level's, the episode's before the others'.
    const std::string episode = _episode >= 0 ? _project.episodes[size_t(_episode)].id : std::string();
    const auto rank = [this, episode](const Problem &p) {
        const bool here = p.episode.empty() || p.episode == episode;
        return std::tuple(here && p.level == _file ? 0 : p.level.empty() ? 1 : here ? 2 : 3, p.episode, p.level);
    };
    std::stable_sort(_problems.begin(), _problems.end(),
                     [&](const Problem &a, const Problem &b) { return rank(a) < rank(b); });
    _checkTop = 0;
}

void Editor::goToProblem(const Problem &problem) {
    // A line of the story or the ending: the Texts panel, at it.
    GameText which = GameText::kStory;
    int line = 0;
    if (textProblemAt(problem, which, line)) {
        if (editText(which)) {
            shownText().edit.moveTo(int(kMaxGameText) + 1, line - 1, 0);
            message(problem.text);
        }
        return;
    }
    // Another episode's level: that episode's levels, then the level.
    const int episode = problem.episode.empty() ? _episode : episodeIndex(_project, problem.episode);
    if (episode != _episode && !problem.level.empty() && episode >= 0) {
        unsavedFirst([this, episode, problem] {
            if (openEpisode(episode) && problem.level != _file)
                askOpen(problem.level, [this, problem] { showProblem(problem); });
            else if (problem.level == _file)
                showProblem(problem);
        });
        return;
    }
    if (problem.level.empty() || problem.level == _file)
        showProblem(problem);
    else
        askOpen(problem.level, [this, problem] { showProblem(problem); });
}

void Editor::showProblem(const Problem &problem) {
    message(problem.text);
    if (problem.x < 0)
        return;
    // Its object, unless the level has changed since it was checked.
    const bool there = problem.object >= 0 && problem.object < int(_level.objects.size()) &&
                       _level.objects[size_t(problem.object)].x == problem.x &&
                       _level.objects[size_t(problem.object)].y == problem.y;
    int w = 1;
    int h = 1;
    if (there)
        objectSize(_level.objects[size_t(problem.object)], w, h);
    _viewX = problem.x * kTileSize + w * kTileSize / 2 - viewW() / 2;
    _viewY = problem.y * kTileSize + h * kTileSize / 2 - viewH() / 2;
    pan(0, 0);
    if (!there)
        return;
    // Chosen on the Objects layer, Check's panel left open for the next problem.
    _layer = Layer::kObjects;
    markRegion(std::nullopt);
    _picking = false;
    _chosen = {problem.object};
}

std::string Editor::unsavedNames() const {
    std::vector<std::string> names;
    if (_dirty)
        names.push_back(_file);
    if (_projectDirty)
        names.push_back("game.ini");
    if (_tilesDirty)
        names.push_back("the tiles' settings");
    if (_tilePixelsDirty)
        names.push_back("the tiles' pictures");
    if (_spritesDirty)
        names.push_back("the sprites' pictures");
    for (int i = 0; i < kGameTexts; ++i)
        if (textDirty(GameText(i)))
            names.push_back(gameTextFile(GameText(i)));
    std::string out;
    for (size_t i = 0; i < names.size(); ++i)
        out += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
    return out;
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

void Editor::askOpen(const std::string &file, const std::function<void()> &then) {
    const auto open = [this, file, then] {
        if (openLevel(file) && then)
            then();
    };
    // A name it can't open is told at once, not after asking about saving.
    if (!_dirty || !plainFileName(file)) {
        open();
        return;
    }
    confirm("Save the changes to " + _file + " first?", {{"Save",
                                                          [this, open] {
                                                              if (save())
                                                                  open();
                                                          }},
                                                         {"Don't Save", open},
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

bool Editor::answer(const std::string &choice) {
    for (size_t i = 0; i < _choices.size(); ++i)
        if (_choices[i].first == choice) {
            choose(i);
            return true;
        }
    return false;
}

void Editor::leave(Result result) {
    _result = result;
    _done = true;
}

void Editor::typeInto(const std::string &label, const std::string &text,
                      std::function<void(const std::string &)> commit, bool box) {
    _field.label = label;
    _field.edit = TextEdit(text, box);
    _field.commit = std::move(commit);
    _field.active = true;
    _field.box = box;
    _field.top = 0;
    _finding = false;
    syncTextInput();
    if (box)
        message("Enter starts a new line; Ctrl+Enter takes the text, Esc leaves it as it was");
}

void Editor::fieldKey(const Event &ev) {
    TextEdit &t = _field.edit;
    // A field on the status line is one line, however long.
    const int columns = _field.box ? kBoxColumns : int(kMaxTyped) + 1;
    const bool ctrl = (ev.mods & keymod::kCtrl) != 0;
    const bool shift = (ev.mods & keymod::kShift) != 0;
    if (moveKey(t, ev, columns, _field.box ? boxRows() - 1 : 1))
        return;
    if (ctrl) {
        if (ev.key == 'c' || ev.key == 'x') {
            copyText(t.selected());
            if (ev.key == 'x')
                t.cut();
        } else if (ev.key == 'v') {
            t.paste(pastedText());
        } else if (ev.key == 'f' && _field.box) {
            openFind();
        }
    }
    switch (ev.key) {
    case key::kReturn:
    case key::kKpEnter:
        if (_field.box && !ctrl) {
            t.insert("\n");
        } else {
            const auto commit = _field.commit;
            const std::string text = text::trim(t.text());
            endField();
            message("");
            commit(text);
        }
        break;
    case key::kF1 + 2: // F3
        if (_field.box)
            findNext(shift);
        break;
    case key::kEscape:
        endField();
        message("");
        break;
    case key::kBackspace:
        t.backspace();
        break;
    case key::kDelete:
        t.erase();
        break;
    default:
        break;
    }
}

void Editor::endField() {
    _field.active = false;
    _finding = _boxDrag = false;
    syncTextInput();
}

void Editor::pan(int dx, int dy) {
    // Kept on the level; a level smaller than the view is in its middle.
    const auto clampView = [](int at, int view, int size) {
        return size <= view ? (size - view) / 2 : std::clamp(at, 0, size - view);
    };
    _viewX = clampView(_viewX + dx, viewW(), _level.width * kTileSize);
    _viewY = clampView(_viewY + dy, viewH(), _level.height * kTileSize);
}

void Editor::scrollPanel(int by) {
    if (_panel == Panel::kOpen || _panel == Panel::kStamps)
        _openTop = std::max(0, _openTop + by); // drawOpen and drawStamps keep it within the list
    else if (_panel == Panel::kCheck)
        _checkTop = std::clamp(_checkTop + by, 0, std::max(0, int(_problems.size()) - 1));
    else if (_panel == Panel::kArt)
        _artTop = std::max(0, _artTop + by); // drawArt keeps it within the list
    else if (_panel == Panel::kGroups)
        _rulesTop = std::max(0, _rulesTop + by); // drawGroups keeps it within the list
    else if (_layer != Layer::kObjects && _panel == Panel::kPalette)
        _paletteTop = std::clamp(_paletteTop + by, 0, std::max(0, paletteRows() - 1));
}

std::pair<int, int> Editor::middleTile() const {
    return {floorDiv(_viewX + viewW() / 2, kTileSize), floorDiv(_viewY + viewH() / 2, kTileSize)};
}

int Editor::zoomPercent() const {
    return 100 * zoomIn() / zoomOut();
}

int Editor::zoomIn() const {
    return kZooms[_zoom].first;
}

int Editor::zoomOut() const {
    return kZooms[_zoom].second;
}

int Editor::toScreen(int levelPixels) const {
    return floorDiv(levelPixels * zoomIn(), zoomOut());
}

int Editor::toLevel(int screenPixels) const {
    return floorDiv(screenPixels * zoomOut(), zoomIn());
}

Camera Editor::backdropCamera() const {
    Camera camera;
    camera.x = _viewX + viewW() / 2 - _testScreen.w / 2;
    camera.y = _viewY + viewH() / 2 - kScreenH / 2;
    camera.keepIn(_level, _testScreen.w, kScreenH);
    return camera;
}

int Editor::viewW() const {
    return kMapW * zoomOut() / zoomIn();
}

int Editor::viewH() const {
    return kMapH * zoomOut() / zoomIn();
}

void Editor::zoomBy(int by) {
    const int to = std::clamp(_zoom + by, 0, kZoomCount - 1);
    if (to == _zoom)
        return;
    // The middle of the view stays where it is.
    const int cx = _viewX + viewW() / 2;
    const int cy = _viewY + viewH() / 2;
    _zoom = to;
    _viewX = cx - viewW() / 2;
    _viewY = cy - viewH() / 2;
    _panRestX = _panRestY = 0;
    pan(0, 0);
    message(text::format("Zoomed to %d%%", zoomPercent()));
}

bool Editor::shown(Shown what) const {
    switch (what) {
    case Shown::kGrid:
        return _grid;
    case Shown::kBack:
        return _backShown;
    case Shown::kFront:
        return _frontShown;
    case Shown::kObjects:
        return _objectsShown;
    case Shown::kBackdrop:
        return _backdropShown;
    case Shown::kMinimap:
        return _minimap;
    case Shown::kFrame:
        return _frame;
    case Shown::kReach:
        return _reachShown;
    case Shown::kRuler:
        return _rulerOn;
    case Shown::kEffects:
        return _effectsShown;
    }
    return false;
}

void Editor::show(Shown what, bool on) {
    const auto said = [this, on](const char *what, const char *key) {
        message(std::string(what) + (on ? " shown" : " hidden") + " (" + key + ")");
    };
    switch (what) {
    case Shown::kGrid:
        _grid = on;
        said("The grid", "G");
        break;
    case Shown::kBack:
        _backShown = on;
        said("The back plane", "Shift+1");
        break;
    case Shown::kFront:
        _frontShown = on;
        said("The front plane", "Shift+2");
        break;
    case Shown::kObjects:
        _objectsShown = on;
        said("The objects", "O");
        break;
    case Shown::kBackdrop:
        _backdropShown = on;
        said("The backdrop", "K");
        break;
    case Shown::kMinimap:
        _minimap = on;
        message(on ? "The minimap: click or drag on it to move the view (N hides it)" : "The minimap hidden (N)");
        break;
    case Shown::kFrame:
        _frame = on;
        message(on ? "The game's screen at the mouse: 320 x 200 white, widescreen's 356 x 200 blue (V hides it)"
                   : "The screen's frame hidden (V)");
        break;
    case Shown::kReach:
        _reachShown = on;
        _reachFor.reset();
        _reachPaths.clear();
        message(!on                              ? "Reach hidden (R)"
                : _level.kind == LevelKind::kMap ? "A world map has no jumps to show"
                                                 : "Reach: where the player gets to from the tile under the mouse, "
                                                   "jumping held (yellow), tapped (green), on the pogo (pink)");
        break;
    case Shown::kRuler:
        _rulerOn = on;
        _measuring = false;
        _rulerLine.reset();
        message(on ? "Drag over the level to measure; M or Esc puts the ruler away" : "The ruler put away");
        break;
    case Shown::kEffects:
        _effectsShown = on;
        message(!on ? "The weather and darkness hidden (W)"
                : _level.effects.weather == Weather::kNone && _level.effects.dark == 0
                    ? "This level has no weather or darkness: the Level panel sets them (W hides them)"
                    : "The weather and darkness as play draws them, lit from the player's start (W hides them)");
        break;
    }
}

std::optional<Editor::Region> Editor::minimapBox() const {
    if (!_minimap || _level.width <= 0 || _level.height <= 0)
        return std::nullopt;
    // Up to 4 pixels a tile, in the corner, as big as fits there in the level's shape.
    constexpr int kMostW = 150;
    constexpr int kMostH = 110;
    int w = std::min(kMostW, _level.width * 4);
    int h = std::max(1, _level.height * w / _level.width);
    if (h > kMostH) {
        h = kMostH;
        w = std::max(1, _level.width * h / _level.height);
    }
    return Region{kMapW - w - 4, kMapTop + kMapH - h - 4, w, h};
}

void Editor::minimapTo(int sx, int sy) {
    const std::optional<Region> box = minimapBox();
    if (!box)
        return;
    const int x = std::clamp(sx - box->x, 0, box->w - 1);
    const int y = std::clamp(sy - box->y, 0, box->h - 1);
    _viewX = (x * 2 + 1) * _level.width * kTileSize / (2 * box->w) - viewW() / 2;
    _viewY = (y * 2 + 1) * _level.height * kTileSize / (2 * box->h) - viewH() / 2;
    pan(0, 0);
}

void Editor::computeTileColours() {
    // Each tile's colour, its pixels' that show, mixed: what it is on the minimap.
    const TileSet &tiles = _art.tiles();
    const int across = std::max(1, tiles.image.w / kTileSize);
    _tileColours.assign(size_t(tiles.count()), Color{0, 0, 0});
    for (int t = 1; t < tiles.count(); ++t) {
        int64_t sum[3] = {};
        int64_t n = 0;
        for (int y = 0; y < kTileSize; ++y)
            for (int x = 0; x < kTileSize; ++x) {
                const int ix = (t % across) * kTileSize + x;
                const int iy = (t / across) * kTileSize + y;
                if (ix >= tiles.image.w || iy >= tiles.image.h)
                    continue;
                const uint8_t *p = tiles.image.pixel(ix, iy);
                if (p[3] < 128)
                    continue;
                for (int c = 0; c < 3; ++c)
                    sum[c] += p[c];
                ++n;
            }
        if (n > 0)
            _tileColours[size_t(t)] = {uint8_t(sum[0] / n), uint8_t(sum[1] / n), uint8_t(sum[2] / n)};
    }
}

bool Editor::toTile(int sx, int sy, int &tx, int &ty) const {
    if (sx < 0 || sx >= kMapW || sy < kMapTop || sy >= kMapTop + kMapH)
        return false;
    tx = floorDiv(_viewX + toLevel(sx), kTileSize);
    ty = floorDiv(_viewY + toLevel(sy - kMapTop), kTileSize);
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
    int tx = 0;
    int ty = 0;
    _testFromSpot = fromMouse && toTile(_mouseX, _mouseY, tx, ty) && _level.inside(tx, ty);
    _testX = tx * kTileUnits + kTileUnits / 2;
    _testY = (ty + 1) * kTileUnits;
    _recording = false;
    _testNotice.clear();
    startTest();
    _sounds.music(!_level.music.empty()            ? _level.music
                  : _level.kind == LevelKind::kMap ? episodeProject(_project, _episode).mapMusic
                                                   : "");
}

int Editor::testAbilities() const {
    const int start = episodeProject(_project, _episode).abilities;
    if (!_testFound)
        return start;
    // The level as it's edited, saved or not, in place of its file.
    int abilities = start | abilitiesGiven(_level);
    for (const std::string &other : allFiles(levelsFolderName().c_str(), ".lvl")) {
        Level read;
        if (!sameLevelFile(other, _file) && !loadLevel(levelsDir() / other, read, _art.tiles().count()))
            abilities |= abilitiesGiven(read);
    }
    return abilities & kAllAbilities;
}

void Editor::startTest() {
    // As the title screen's demo starts its level, so that one recorded here plays the same there: as its episode.
    _testProject = episodeProject(_project, _episode);
    // The game's own choice, the player's unknown here; speaker.txt read again, as it may have been changed.
    _sounds.setSpeaker(_project.speaker, true);
    Carried carried;
    carried.lives = std::max(1, _testProject.lives);
    carried.ammo = std::max(0, _testProject.ammo);
    carried.nextLife = _testProject.extraLife;
    carried.abilities = testAbilities();
    _test.emplace(_level, _file, _art.tiles(), _testProject, _testSkill, carried);
    if (_testFromSpot)
        _test->startAt(_testX, _testY);
    _testCamera.follow(*_test, _testScreen.w, _testScreen.h, true);
    _input.setPlaying(true);
    _input.clear();
    _testLast = 0;
    _testBehind = 0;
    _testMessage.clear();
    _testPage = 0;
}

void Editor::recordDemo() {
    if (_recording) {
        _recording = false;
        _testNotice = saveDemo();
        return;
    }
    if (_level.kind == LevelKind::kMap) {
        _testNotice = "A demo is of a level, not a map";
        return;
    }
    // The title screen plays it on the files as saved: recorded on changes not saved, it would play otherwise there.
    if (_dirty || _projectDirty || _tilesDirty) {
        _testNotice = "Save the level first: a demo plays it as it's saved";
        return;
    }
    // The title screen plays it with game.ini's abilities alone.
    if (testAbilities() != episodeProject(_project, _episode).abilities) {
        _testNotice = "A demo has the abilities the game starts with: set Try Abilities to From the Start";
        return;
    }
    // From the trial's start again, with nothing held: a demo plays from a level just begun.
    startTest();
    _recording = true;
    _demo.clear();
    _testNotice.clear();
}

std::string Editor::saveDemo() {
    if (_demo.empty())
        return "No demo saved: nothing was played";
    Demo demo;
    demo.level = _file;
    demo.episode = _episode >= 0 ? _project.episodes[size_t(_episode)].id : std::string();
    demo.skill = _testSkill;
    demo.fromSpot = _testFromSpot;
    demo.startX = _testX;
    demo.startY = _testY;
    demo.ticks = std::move(_demo);
    _demo.clear();
    const auto folder = fs::findDirectory(_dir, kDemosFolder);
    const std::filesystem::path dir = folder ? *folder : _dir / kDemosFolder;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    // Named for its episode too, whose levels may have the names of another's.
    const std::string name = (demo.episode.empty() ? std::string() : demo.episode + "-") +
                             std::filesystem::path(_file).stem().string() + ".txt";
    if (const Error e = writeText(dir / name, writeDemo(demo)))
        return "The demo couldn't be saved: " + e.message;
    return std::string("Demo saved as ") + kDemosFolder + "/" + name;
}

void Editor::stopTest(const std::string &why) {
    // A demo being recorded is kept, as F9 would keep it.
    const std::string demo = _recording ? "; " + saveDemo() : std::string();
    _recording = false;
    _test.reset();
    _input.setPlaying(false);
    _sounds.music("");
    // A button held as the trial began was let go in it: what it was dragging, marking or about to choose is over.
    _leftDown = _rightDown = _middleDown = false;
    _inStroke = false;
    newStroke();
    message(why + demo);
}

void Editor::testEvent(const Event &ev) {
    if (ev.type == EventType::kKeyDown && ev.key == key::kEscape && !ev.repeat) {
        stopTest("Back from trying the level");
        return;
    }
    if (ev.type == EventType::kKeyDown && ev.key == key::kF1 + 8 && !ev.repeat) { // F9
        recordDemo();
        _input.clear();
        return;
    }
    if (!_testMessage.empty()) {
        if ((ev.type == EventType::kKeyDown && !ev.repeat) || ev.type == EventType::kMouseDown ||
            ev.type == EventType::kJoyButtonDown) {
            // A long message a page at a time, as the game shows it.
            if (_testPage + 1 < messagePages(wrapWords(_testMessage, kMessageColumns).size())) {
                ++_testPage;
            } else {
                _testMessage.clear();
                _testPage = 0;
            }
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
        const Controls in = _input.takeControls();
        world.tick(in);
        if (_recording)
            _demo.push_back(demoPresses(in, _project));
        if (_recording && int(_demo.size()) >= kMaxDemoTicks) {
            _recording = false;
            _testNotice = saveDemo();
        }
        for (const Sfx sfx : world.takeSounds())
            _sounds.play(sfx);
        world.takeCheckpoint();
        _testCamera.follow(world, _testScreen.w, _testScreen.h, false);
        _testMessage = world.takeMessage();
        _testPage = 0;
        if (world.outcome() == Outcome::kDied) {
            world.respawn();
            _testCamera.follow(world, _testScreen.w, _testScreen.h, true);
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
