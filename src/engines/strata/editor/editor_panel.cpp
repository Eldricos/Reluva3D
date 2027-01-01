// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's toolbar, its panel of the selection's settings, its status
// line and its popups: textures, things, specials, the map's and the
// project's settings, the maps, the checks, the keys.

#include "engines/strata/editor/editor.h"

#include "engines/strata/editor/project_ops.h"

#include "common/fs.h"
#include "engines/strata/content/sounds.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/world/specials.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>
#include <vector>

namespace reluva::strata {

namespace {

constexpr Rgba kBack{22, 26, 32, 255};
constexpr Rgba kBar{34, 40, 48, 255};
constexpr Rgba kLine{60, 70, 82, 255};
constexpr Rgba kText{220, 228, 232, 255};
constexpr Rgba kDim{140, 152, 160, 255};
constexpr Rgba kAccent{90, 200, 190, 255};
constexpr Rgba kValue{255, 222, 140, 255};
constexpr Rgba kHot{50, 64, 78, 255};
constexpr Rgba kError{255, 110, 90, 255};
constexpr Rgba kWarning{255, 200, 90, 255};

std::string number(float v) {
    if (std::fabs(v - std::round(v)) < 0.01f)
        return std::to_string(int(std::round(v)));
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f", double(v));
    return buf;
}

// A word as a panel shows a value: its first letter a capital.
std::string capitalised(std::string word) {
    if (!word.empty() && word[0] >= 'a' && word[0] <= 'z')
        word[0] = char(word[0] - 'a' + 'A');
    return word;
}

bool parseNumber(const std::string &s, float &out) {
    char *end = nullptr;
    const float v = std::strtof(s.c_str(), &end);
    if (end == s.c_str())
        return false;
    out = v;
    return true;
}

bool matches(const std::string &text, const std::string &filter) {
    return filter.empty() || fs::toLower(text).find(fs::toLower(filter)) != std::string::npos;
}

const char *const kKeyNames[] = {"", "red", "blue", "yellow"};

// The value `d` steps on from `v`, round from the last to `first`.
template<typename E>
E cycle(E v, int d, int first = 0) {
    const int n = int(E::kCount) - first;
    return E(first + ((int(v) - first + d) % n + n) % n);
}

} // namespace

bool Editor::button(int x, int y, int w, int h, const std::string &label, std::function<void()> click, bool on) {
    const bool hot = _mouseX >= float(x) && _mouseY >= float(y) && _mouseX < float(x + w) && _mouseY < float(y + h);
    _canvas.fill(x, y, w, h, on ? Rgba{40, 110, 105, 255} : hot ? kHot : kBar);
    _canvas.frame(x, y, w, h, on ? kAccent : kLine, 1);
    const float size = 15 * _u;
    _canvas.centred(x + w / 2, y + (h - _canvas.lineHeight(size)) / 2, label, size,
                    on ? Rgba{255, 255, 255, 255} : kText, on);
    _nextHits.push_back({x, y, w, h, std::move(click), {}, label});
    return hot;
}

void Editor::drawToolbar() {
    _canvas.fill(0, 0, _w, _toolbarH, kBar);
    _canvas.fill(0, _toolbarH - 1, _w, 1, kLine);
    const int h = _toolbarH - int(10 * _u);
    const int y = int(5 * _u);
    int x = int(6 * _u);
    auto add = [&](const std::string &label, int w, std::function<void()> fn, bool on = false) {
        button(x, y, int(float(w) * _u), h, label, std::move(fn), on);
        x += int(float(w) * _u) + int(3 * _u);
    };
    auto gap = [&] { x += int(6 * _u); };
    add("Vertices", 74, [this] { _3d = false, setMode(Mode::kVertices); }, !_3d && _mode == Mode::kVertices);
    add("Walls", 56, [this] { _3d = false, setMode(Mode::kWalls); }, !_3d && _mode == Mode::kWalls);
    add("Sectors", 62, [this] { _3d = false, setMode(Mode::kSectors); }, !_3d && _mode == Mode::kSectors);
    add("Things", 62, [this] { _3d = false, setMode(Mode::kThings); }, !_3d && _mode == Mode::kThings);
    add("3D", 40, [this] { _3d = !_3d; }, _3d);
    gap();
    add("Select", 58, [this] { _tool = Tool::kSelect, _polygon.clear(); }, !_3d && _tool == Tool::kSelect);
    add("Draw", 50, [this] { _3d = false, _tool = Tool::kPolygon, _polygon.clear(); }, !_3d && _tool == Tool::kPolygon);
    add("Rectangle", 82, [this] { _3d = false, _tool = Tool::kRectangle; }, !_3d && _tool == Tool::kRectangle);
    add("Shape", 54, [this] { _3d = false, _tool = Tool::kShape; }, !_3d && _tool == Tool::kShape);
    add(
        "Measure", 72, [this] { _3d = false, _tool = Tool::kMeasure, _measure.reset(); },
        !_3d && _tool == Tool::kMeasure);
    add("Cut", 40, [this] { _3d = false, _tool = Tool::kCut, _measure.reset(); }, !_3d && _tool == Tool::kCut);
    gap();
    add("Undo", 50, [this] { undo(); });
    add("Redo", 50, [this] { redo(); });
    gap();
    add(unsaved() ? "Save*" : "Save", 54, [this] { save(); });
    add("Script", 58, [this] { _scripting ? closeScript() : openScript(); }, _scripting);
    add("Test", 48, [this] { testPlay(_3d); });
    add("Checks", 60, [this] { runChecks(); });
    add("Map", 44, [this] { openMapInfo(); });
    add("Project", 66, [this] {
        _popup = Popup::kMaps;
        _filter.clear();
        _scroll = 0;
    });
    add("Help", 48, [this] {
        _popup = Popup::kHelp;
        _scroll = 0;
    });
    add("Game", 54, [this] { leave(Request::kGame); });
}

void Editor::drawStatus() {
    const int y = _h - _statusH;
    _canvas.fill(0, y, _w, _statusH, kBar);
    _canvas.fill(0, y, _w, 1, kLine);
    const float size = 15 * _u;
    const int ty = y + (_statusH - _canvas.lineHeight(size)) / 2;
    std::string left = _now < _statusUntil ? _status : "";
    if (left.empty()) {
        if (_scripting)
            left =
                "Ctrl+Space offers what a word could be; Ctrl+click a tag to find it on the map; F4 back to the map.";
        else if (_3d)
            left =
                "WASD move, Space and C up and down, right-drag to look, click to pick, E to see a door or lift move; "
                "Tab for the map.";
        else if (_tool == Tool::kPolygon)
            left = "Click each corner; the first again or Enter finishes; right-click takes one back.";
        else if (_tool == Tool::kMeasure)
            left = "Drag from one point to another to measure between them; Escape to stop.";
        else if (_tool == Tool::kCut)
            left = "Drag a cut across a sector from wall to wall: the part on its left becomes a new sector.";
        else
            left = "D draw, R rectangle, Ins insert, Del delete, right-drag to pan, wheel to zoom. F1 for every key.";
    }
    _canvas.text(int(10 * _u), ty, left, size, _now < _statusUntil ? kValue : kDim);
    const Vec2 c = snapped(_cursor);
    std::string right = (_3d ? number(_camera.pos.x) + ", " + number(_camera.pos.y) + "  z " + number(_camera.z)
                             : number(c.x) + ", " + number(c.y)) +
                        "   grid " + std::to_string(_grid) + (_snap ? "" : " (off)") + "   " + _mapName +
                        (unsaved() ? "*" : "");
    _canvas.text(_w - _panelW - _canvas.textWidth(right, size) - int(10 * _u) + _panelW, ty, right, size, kText);
}

void Editor::heading(int &y, const std::string &text) {
    y += int(6 * _u);
    _canvas.text(_w - _panelW + int(12 * _u), y, text, 17 * _u, kAccent, true);
    y += int(26 * _u);
}

void Editor::field(int &y, const std::string &label, const std::string &value, std::function<void()> click,
                   std::function<void(int)> wheel) {
    const int x = _w - _panelW + int(8 * _u);
    const int w = _panelW - int(16 * _u);
    const int h = int(24 * _u);
    const bool hot = _mouseX >= float(x) && _mouseY >= float(y) && _mouseX < float(x + w) && _mouseY < float(y + h);
    if (hot && (click || wheel))
        _canvas.fill(x, y, w, h, kHot);
    const float size = 15 * _u;
    const int ty = y + (h - _canvas.lineHeight(size)) / 2;
    _canvas.text(x + int(4 * _u), ty, label, size, kDim);
    const bool typing = _typing && _typing->label == label && _popup == Popup::kNone;
    std::string shown = typing ? _typing->text + ((_now / 500) % 2 ? "_" : " ") : value;
    // Long values cut at the left edge of the value column.
    const int maxW = w - int(130 * _u);
    while (shown.size() > 1 && _canvas.textWidth(shown, size) > maxW)
        shown.erase(typing ? 0 : shown.size() - 1, 1);
    _canvas.text(x + w - int(6 * _u) - _canvas.textWidth(shown, size), ty, shown, size, typing ? kAccent : kValue);
    if (click || wheel)
        _nextHits.push_back({x, y, w, h, std::move(click), std::move(wheel), label});
    y += h + int(2 * _u);
}

std::optional<std::pair<int, int>> Editor::fieldAt(const std::string &label) const {
    for (const Hit &h : _hits)
        if (h.field == label)
            return std::pair{h.x + h.w / 2, h.y + h.h / 2};
    return std::nullopt;
}

void Editor::textField(int &y, const std::string &label, const std::string &value,
                       const std::function<void(const std::string &)> &apply, std::function<void(int)> wheel) {
    field(y, label, value, [this, label, value, apply] { startTyping(label, value, apply); }, std::move(wheel));
}

void Editor::toggle(int &y, const std::string &label, bool on, std::function<void()> flip) {
    field(y, label, on ? "Yes" : "No", std::move(flip));
}

void Editor::buttonRow(int &y, const std::vector<std::pair<std::string, std::function<void()>>> &buttons) {
    if (buttons.empty())
        return;
    const int x0 = _w - _panelW + int(10 * _u);
    const int total = _panelW - int(20 * _u);
    const int gap = int(6 * _u);
    const int w = (total - gap * int(buttons.size() - 1)) / int(buttons.size());
    const int h = int(26 * _u);
    for (size_t i = 0; i < buttons.size(); ++i)
        button(x0 + int(i) * (w + gap), y, w, h, buttons[i].first, buttons[i].second);
    y += h + int(6 * _u);
}

void Editor::startTyping(const std::string &label, const std::string &text,
                         std::function<void(const std::string &)> apply) {
    _typing = Typing{label, text, std::move(apply)};
    _sys.setTextInput(true);
}

void Editor::chooseTexture(std::function<void(int)> then, bool flats, std::string title, bool missing) {
    _onTexture = std::move(then);
    _flatsOnly = flats;
    _listMissing = missing;
    _textureTitle = std::move(title);
    _popup = Popup::kTextures;
    _filter.clear();
    _scroll = 0;
    _sys.setTextInput(true);
}

void Editor::chooseThing(std::function<void(const std::string &)> then) {
    _onThing = std::move(then);
    _popup = Popup::kThings;
    _filter.clear();
    _scroll = 0;
    _sys.setTextInput(true);
}

void Editor::chooseSpecial(std::function<void(const Special &)> then) {
    _onSpecial = std::move(then);
    _popup = Popup::kSpecials;
    _filter.clear();
    _scroll = 0;
    _sys.setTextInput(true);
}

void Editor::openMapInfo() {
    _popup = Popup::kMapInfo;
    _scroll = 0;
}

void Editor::confirm(const std::string &text, std::function<void()> yes, std::function<void()> no) {
    _confirmText = text;
    _onYes = std::move(yes);
    _onNo = std::move(no);
    _popup = Popup::kConfirm;
}

// The panel: what's selected, its settings changed on all of the selection at once.
void Editor::drawPanel() {
    const size_t from = _nextHits.size();
    const int asked = _panelScroll;
    panelContents();
    // Scrolled past its end, it's laid out again where the clamp puts it, so what's drawn is where it's clicked.
    if (_panelScroll != asked) {
        _nextHits.erase(_nextHits.begin() + long(from), _nextHits.end());
        panelContents();
    }
}

void Editor::panelContents() {
    const int x = _w - _panelW;
    _canvas.fill(x, _toolbarH, _panelW, _h - _toolbarH - _statusH, kBack);
    _canvas.fill(x, _toolbarH, 1, _h - _toolbarH - _statusH, kLine);
    if (_selection != _panelFor || _mode != _panelMode) {
        _panelScroll = 0;
        _panelFor = _selection;
        _panelMode = _mode;
    }
    const int rowH = int(26 * _u);
    const int top = _toolbarH + int(6 * _u);
    int y = top - _panelScroll * rowH;
    // Scrolled no further than its last row reaching the panel's bottom.
    const auto clampScroll = [&] {
        const int content = y - (top - _panelScroll * rowH);
        const int shown = _h - _statusH - top;
        _panelScroll = std::clamp(_panelScroll, 0, std::max(0, (content - shown + rowH - 1) / rowH));
    };
    if (_selection.empty()) {
        panelMap(y);
        clampScroll();
        return;
    }
    switch (_mode) {
    case Mode::kVertices:
        panelVertex(y);
        break;
    case Mode::kWalls:
        panelWalls(y);
        break;
    case Mode::kSectors:
        panelSectors(y);
        break;
    case Mode::kThings:
        panelThings(y);
        break;
    }
    clampScroll();
}

void Editor::panelMap(int &y) {
    heading(y, _level.info.title.empty() ? _mapName : _level.info.title);
    field(y, "Vertices", std::to_string(_level.vertices.size()), {});
    field(y, "Walls", std::to_string(_level.walls.size()), {});
    field(y, "Sectors", std::to_string(_level.sectors.size()), {});
    field(y, "Things", std::to_string(_level.things.size()), {});
    heading(y, "Textures");
    buttonRow(y, {{"Replace a texture", [this] { replaceTexture(kNone, false); }}});
    buttonRow(y, {{"Select walls", [this] { selectUsing(false); }}, {"Select sectors", [this] { selectUsing(true); }}});
    heading(y, "New sectors");
    textField(
        y, "Floor height", number(_style.sector.floorZ),
        [this](const std::string &s) { parseNumber(s, _style.sector.floorZ); },
        [this](int d) { _style.sector.floorZ += float(d * 8); });
    textField(
        y, "Ceiling height", number(_style.sector.ceilZ),
        [this](const std::string &s) { parseNumber(s, _style.sector.ceilZ); },
        [this](int d) { _style.sector.ceilZ += float(d * 8); });
    field(y, "Floor", _content.textures.name(_style.sector.floorTex),
          [this] { chooseTexture([this](int t) { _style.sector.floorTex = t; }, true); });
    field(y, "Ceiling", _content.textures.name(_style.sector.ceilTex),
          [this] { chooseTexture([this](int t) { _style.sector.ceilTex = t; }, true); });
    field(y, "Walls", _content.textures.name(_style.wall),
          [this] { chooseTexture([this](int t) { _style.wall = t; }, false); });
    field(y, "Steps", _content.textures.name(_style.lower),
          [this] { chooseTexture([this](int t) { _style.lower = t; }, false); });
    field(y, "Above openings", _content.textures.name(_style.upper),
          [this] { chooseTexture([this](int t) { _style.upper = t; }, false); });
    textField(
        y, "Light", std::to_string(_style.sector.light),
        [this](const std::string &s) { _style.sector.light = std::clamp(std::atoi(s.c_str()), 0, 255); },
        [this](int d) { _style.sector.light = std::clamp(_style.sector.light + d * 16, 0, 255); });
    textField(
        y, "Sides of shapes", std::to_string(_shapeSides),
        [this](const std::string &s) {
            _shapeSides = std::clamp(std::atoi(s.c_str()), edit::kMinSides, edit::kMaxSides);
        },
        [this](int d) { _shapeSides = std::clamp(_shapeSides + d, edit::kMinSides, edit::kMaxSides); });
    heading(y, "New things");
    const int def = _content.things.find(_thingType);
    field(y, "Kind", def == kNone ? _thingType : _content.things[def].label,
          [this] { chooseThing([this](const std::string &t) { _thingType = t; }); });
    y += int(8 * _u);
    const float size = 14 * _u;
    for (
        const std::string &line : _canvas.wrap(
            "Draw a sector with D (corner by corner), R (a rectangle) or N (a shape); a sector drawn inside another is a "
            "platform or a pit in it, drawn against one shares the wall as an opening. Things mode: "
            "double-click to place. Select with a click, Shift to add, or drag a box.",
            size, _panelW - int(24 * _u))) {
        _canvas.text(_w - _panelW + int(12 * _u), y, line, size, kDim);
        y += _canvas.lineHeight(size);
    }
    // Last, so the sections above keep their places.
    y += int(8 * _u);
    heading(y, "Skill");
    field(
        y, "Played at", skillName(_testSkill), [this] { setSkill((_testSkill + 1) % kSkills, _skillOnly); },
        [this](int d) { setSkill(_testSkill + d, _skillOnly); });
    toggle(y, "Only its things", _skillOnly, [this] { setSkill(_testSkill, !_skillOnly); });
    const SkillTotals totals = skillTotals(_level, _content.things, _testSkill);
    field(y, "Monsters",
          std::to_string(totals.monsters) + ", " + std::to_string(totals.monsterHealth) + " health in all", {});
    field(y, "Health", std::to_string(totals.health), {});
    field(y, "Armour", std::to_string(totals.armor), {});
    const char *ammoNames[kAmmoTypes] = {"Bullets", "Shells", "Cells", "Rockets"};
    for (int a = 0; a < kAmmoTypes; ++a)
        field(y, ammoNames[a], std::to_string(totals.ammo[size_t(a)]), {});
    heading(y, "Find");
    textField(y, "Tag", "", [this](const std::string &s) {
        const int tag = std::atoi(s.c_str());
        if (tag > 0)
            findTag(tag);
        else
            status("Type a tag, 1 or more.");
    });
    buttonRow(y, {{"Things of a kind",
                   [this] {
                       chooseThing([this](const std::string &type) {
                           std::vector<int> found;
                           for (size_t i = 0; i < _level.things.size(); ++i)
                               if (_level.things[i].type == type)
                                   found.push_back(int(i));
                           if (found.empty()) {
                               status("The map has no " + type + ".");
                               return;
                           }
                           setMode(Mode::kThings);
                           _selection = std::set<int>(found.begin(), found.end());
                           status(std::to_string(found.size()) + " of " + type + ".");
                       });
                   }},
                  {"Walls with a special", [this] {
                       chooseSpecial([this](const Special &sp) {
                           std::vector<int> found;
                           for (size_t i = 0; i < _level.walls.size(); ++i)
                               if (_level.walls[i].special.action == sp.action && sp.action != Action::kNone)
                                   found.push_back(int(i));
                           if (found.empty()) {
                               status("No wall has that special.");
                               return;
                           }
                           setMode(Mode::kWalls);
                           _selection = std::set<int>(found.begin(), found.end());
                           status(std::to_string(found.size()) + " walls with that special.");
                       });
                   }}});
    panelTracing(y);
}

void Editor::panelTracing(int &y) {
    heading(y, "Tracing picture");
    textField(y, "Picture (in " + std::string(kTracingFolder) + "/)", _tracing.file.empty() ? "(none)" : _tracing.file,
              [this](const std::string &s) {
                  const Tracing was = _tracing;
                  _tracing.file = s;
                  if (!readTracingImage()) {
                      _tracing = was;
                      readTracingImage();
                      return;
                  }
                  // A new picture starts with its south-west corner at the map's 0, 0, a unit a pixel.
                  if (was.file.empty()) {
                      _tracing.scale = 1;
                      _tracing.left = 0;
                      _tracing.top = float(_tracingImage.h);
                  }
                  _tracing.shown = true;
                  saveTracing();
                  status("Tracing " + s + ", " + std::to_string(_tracingImage.w) + " by " +
                         std::to_string(_tracingImage.h) + " pixels.");
              });
    if (_tracing.file.empty())
        return;
    // Each changes the picture's settings, kept at once: they aren't the map's, to undo.
    const auto set = [this](const std::function<void()> &fn) {
        fn();
        saveTracing();
    };
    textField(
        y, "West edge", number(_tracing.left),
        [this, set](const std::string &s) { set([&] { parseNumber(s, _tracing.left); }); },
        [this, set](int d) { set([&] { _tracing.left += float(d * _grid); }); });
    textField(
        y, "North edge", number(_tracing.top),
        [this, set](const std::string &s) { set([&] { parseNumber(s, _tracing.top); }); },
        [this, set](int d) { set([&] { _tracing.top += float(d * _grid); }); });
    textField(
        y, "Units a pixel", number(_tracing.scale),
        [this, set](const std::string &s) {
            set([&] {
                float v = _tracing.scale;
                if (parseNumber(s, v))
                    _tracing.scale = std::clamp(v, kMinTracingScale, kMaxTracingScale);
            });
        },
        [this, set](int d) {
            set([&] {
                _tracing.scale = std::clamp(_tracing.scale * (d > 0 ? 2.0f : 0.5f), kMinTracingScale, kMaxTracingScale);
            });
        });
    textField(
        y, "Opacity (%)", std::to_string(_tracing.opacity),
        [this, set](const std::string &s) {
            set([&] { _tracing.opacity = std::clamp(std::atoi(s.c_str()), 0, 100); });
        },
        [this, set](int d) { set([&] { _tracing.opacity = std::clamp(_tracing.opacity + d * 10, 0, 100); }); });
    buttonRow(
        y, {{_tracing.shown ? "Hide (I)" : "Show (I)", [this, set] { set([&] { _tracing.shown = !_tracing.shown; }); }},
            {"Remove picture", [this, set] {
                 set([&] {
                     _tracing = {};
                     _tracingImage = {};
                 });
                 status("No tracing picture.");
             }}});
}

const std::vector<std::pair<std::string, std::string>> &editorKeys() {
    static const std::vector<std::pair<std::string, std::string>> kKeys = {
        {"F1", "These keys; Up, Down and the wheel scroll them"},
        {"1 2 3 4, or V L S T", "Vertices, walls, sectors, things"},
        {"Click, Shift+click, drag", "Select, add to it, move it; drag on nothing for a box"},
        {"Ctrl+A, Escape", "Select everything; nothing, or leave a tool"},
        {"Drag and drop", "What's dropped joins what it touches; Escape mid-drag puts it back"},
        {"D", "Draw a sector corner by corner: Enter or the first corner ends it, Backspace takes one back"},
        {"R", "Draw a sector as a rectangle"},
        {"N", "Draw a sector as a regular shape, dragged from its middle to a corner"},
        {"I", "Show or hide the tracing picture"},
        {"F4", "The map's script, to edit; F4 or Escape goes back to the map"},
        {"Script: Ctrl+Space", "What the word at the cursor could be; Up, Down and Tab or Enter pick"},
        {"Script: Ctrl+click", "On a tag: back to the map, with what has the tag selected"},
        {"Script: Tab, Shift+Tab", "The lines selected a step in or out"},
        {"Script: Ctrl+C, Ctrl+X, Ctrl+V", "Copy, cut and paste, with other programs"},
        {"Script: Ctrl+Z, Ctrl+Y", "Undo and redo in the script, apart from the map's"},
        {"M", "Measure: the length and direction of a line dragged out"},
        {"K", "Cut: a sector split in two by a line dragged from wall to wall"},
        {"Double-click, Insert", "A thing (Things mode), or a vertex on a wall"},
        {"Delete", "Delete what's selected"},
        {"Right-drag, arrows, wheel", "Pan and zoom"},
        {"G, [ and ]", "Snap to the grid on or off, the grid finer or coarser"},
        {"PageUp / PageDown", "Floor up or down 8 (Alt: ceiling; Shift: by 1)"},
        {"= and -", "Light up or down (sectors), zoom (otherwise)"},
        {", and .", "Turn the things selected"},
        {"F (walls)", "Flip the walls selected"},
        {"O, J (sectors)", "Make a door, make a lift"},
        {"Ctrl+C, Ctrl+V, Ctrl+E", "Copy settings; paste only the look (textures), or everything"},
        {"Ctrl+Shift+C, Ctrl+Shift+V", "Copy the sectors selected, paste them at the mouse on the map"},
        {"Ctrl+Shift+P", "Prefabs: save what's copied as one, insert one"},
        {"Ctrl+F", "Find what has a tag"},
        {"Ctrl+Z, Ctrl+Y, Ctrl+Shift+Z", "Undo, redo, redo"},
        {"Ctrl+S", "Save, keeping the last saves in backups"},
        {"Ctrl+O, H", "The project and its maps, the map's settings"},
        {"F5", "Check the map"},
        {"F9, Shift+F9", "Test from the start, test from the 3D camera"},
        {"Tab", "The 3D view, and back"},
        {"3D: W A S D, Space, C", "Move, up, down"},
        {"3D: right-drag, click", "Look around; pick what's under the mouse"},
        {"3D: PageUp / PageDown", "The floor or ceiling under the mouse up or down 8 (Shift: 1)"},
        {"3D: = and -", "The light of the sector under the mouse up or down"},
        {"3D: arrows", "The texture's offsets (Shift: by 1)"},
        {"3D: T, U", "Choose the texture, unpeg it"},
        {"3D: L, Shift+L", "Align the texture across the walls it runs on to (Shift: up too)"},
        {"3D: R", "Replace the texture across the map"},
        {"3D: Ctrl+C, Ctrl+V", "Copy and paste a surface's texture"},
        {"3D: Ctrl+Shift+C", "Copy the sectors selected"},
        {"3D: E", "Set off the special of what's under the mouse, or what moves its sector, and see it move"},
        {"3D: Shift+E", "Put back the map as it is, after E"},
        {"3D: Enter", "Test from here"},
        {"3D: Tab, Escape", "Back to the map"},
    };
    return kKeys;
}

void Editor::panelShape(int &y) {
    heading(y, "Turn, mirror, scale");
    buttonRow(
        y, {{"Turn left", [this] { reshape({false, 90, 1}); }}, {"Turn right", [this] { reshape({false, -90, 1}); }}});
    buttonRow(y, {{"Mirror east-west", [this] { reshape({true, 0, 1}); }},
                  {"Mirror north-south", [this] { reshape({true, 180, 1}); }}});
    textField(y, "Turn by (degrees)", "0", [this](const std::string &s) {
        float v = 0;
        if (parseNumber(s, v) && v != 0)
            reshape({false, v, 1});
    });
    textField(y, "Scale by", "1", [this](const std::string &s) {
        float v = 0;
        if (parseNumber(s, v) && v != 1)
            reshape({false, 0, v});
    });
}

void Editor::panelVertex(int &y) {
    const int v = *_selection.begin();
    heading(y,
            _selection.size() == 1 ? "Vertex " + std::to_string(v) : std::to_string(_selection.size()) + " vertices");
    auto set = [this](int axis) {
        return [this, axis](const std::string &s) {
            float value = 0;
            if (!parseNumber(s, value))
                return;
            change();
            for (int i : _selection)
                (axis == 0 ? _level.vertices[size_t(i)].x : _level.vertices[size_t(i)].y) = value;
            changed();
        };
    };
    textField(y, "X", number(_level.vertices[size_t(v)].x), set(0));
    textField(y, "Y", number(_level.vertices[size_t(v)].y), set(1));
    buttonRow(y, {{"Delete", [this] { deleteSelection(); }}});
}

void Editor::panelWalls(int &y) {
    const int wi = *_selection.begin();
    const Wall &w = _level.walls[size_t(wi)];
    heading(y, _selection.size() == 1 ? "Wall " + std::to_string(wi) : std::to_string(_selection.size()) + " walls");
    field(y, "Length", number(length(_level.end(w) - _level.start(w))), {});
    field(y, "Front, back", std::to_string(w.front) + ", " + (w.twoSided() ? std::to_string(w.back) : "solid"), {});

    auto each = [this](auto fn) {
        change();
        for (int i : _selection)
            fn(_level.walls[size_t(i)]);
        changed();
    };
    auto sideFields = [&](bool back) {
        const Side &side = back ? w.backSide : w.frontSide;
        heading(y, back ? "Back side" : w.twoSided() ? "Front side" : "Side");
        auto tex = [&](const char *label, int value, int part) {
            field(y, label, _content.textures.name(value), [this, back, part, each] {
                chooseTexture(
                    [back, part, each](int t) {
                        each([&](Wall &x) {
                            Side &s = back ? x.backSide : x.frontSide;
                            (part == 0 ? s.upper : part == 1 ? s.middle : s.lower) = t;
                        });
                    },
                    false);
            });
        };
        if (w.twoSided())
            tex("Upper", side.upper, 0);
        tex(w.twoSided() ? "Middle (a grate)" : "Texture", side.middle, 1);
        if (w.twoSided())
            tex("Lower", side.lower, 2);
        auto offset = [&](const char *label, float value, bool x) {
            textField(
                y, label, number(value),
                [back, x, each](const std::string &s) {
                    float v = 0;
                    if (parseNumber(s, v))
                        each([&](Wall &wall) {
                            ((back ? wall.backSide : wall.frontSide).*(x ? &Side::offsetX : &Side::offsetY)) = v;
                        });
                },
                [back, x, each](int d) {
                    each([&](Wall &wall) {
                        ((back ? wall.backSide : wall.frontSide).*(x ? &Side::offsetX : &Side::offsetY)) +=
                            float(d * 8);
                    });
                });
        };
        offset("Offset across", side.offsetX, true);
        offset("Offset up", side.offsetY, false);
        buttonRow(y, {{"Align across", [this, back] { alignSelected(back, false); }},
                      {"Across and up", [this, back] { alignSelected(back, true); }}});
    };
    sideFields(false);
    if (w.twoSided())
        sideFields(true);
    buttonRow(y, {{"Replace texture", [this] { replaceTexture(kNone, true); }},
                  {"Select by texture", [this] { selectUsing(false); }}});

    heading(y, "Special");
    const Special &sp = w.special;
    const LineSpecial *ready = lineSpecialFor(sp);
    field(y, "Ready-made",
          !sp     ? "Nothing"
          : ready ? ready->label
                  : "Your own",
          [this, each] { chooseSpecial([each](const Special &s) { each([&](Wall &x) { x.special = s; }); }); });
    auto action = [each](Action a) { each([&](Wall &x) { edit::setAction(x.special, a); }); };
    field(
        y, "Does", actionLabel(sp.action), [action, a = sp.action] { action(cycle(a, 1)); },
        [action, a = sp.action](int d) { action(cycle(a, d)); });
    // The fields shown are the first wall's; each other wall selected takes only what its own action does.
    const auto triggered = [](const Special &s) { return s && s.action != Action::kScroll; };
    if (triggered(sp)) {
        auto trigger = [each, triggered](Trigger t) {
            each([&](Wall &x) {
                if (triggered(x.special))
                    x.special.trigger = t;
            });
        };
        field(
            y, "Set off by", triggerLabel(sp.trigger), [trigger, t = sp.trigger] { trigger(cycle(t, 1, 1)); },
            [trigger, t = sp.trigger](int d) { trigger(cycle(t, d, 1)); });
        auto key = [each, triggered](KeyColor k) {
            each([&](Wall &x) {
                if (triggered(x.special))
                    x.special.key = k;
            });
        };
        field(
            y, "Key", keyLabel(sp.key), [key, k = sp.key] { key(cycle(k, 1)); },
            [key, k = sp.key](int d) { key(cycle(k, d)); });
    }
    // Typed as 0 or less, back to the action's own; the wheel goes on from what the first wall has.
    if (takesSpeed(sp.action)) {
        auto speed = [each](float v) {
            each([&](Wall &x) {
                if (takesSpeed(x.special.action))
                    x.special.speed = v <= 0 ? 0 : std::clamp(v, kMinSpecialSpeed, kMaxSpecialSpeed);
            });
        };
        const float own = specialSpeed({sp.trigger, sp.action}) * float(kTicRate);
        textField(
            y, "Speed", sp.speed > 0 ? number(sp.speed) + " a second" : "Own, " + number(own) + " a second",
            [speed](const std::string &s) {
                float v = 0;
                if (parseNumber(s, v))
                    speed(v);
            },
            [speed, from = sp.speed > 0 ? sp.speed : own](int d) {
                speed(std::max(kMinSpecialSpeed, from + float(d * 8)));
            });
    }
    if (takesWait(sp.action)) {
        auto wait = [each](float v) {
            each([&](Wall &x) {
                if (takesWait(x.special.action))
                    x.special.wait = v <= 0 ? 0 : std::clamp(v, kMinSpecialWait, kMaxSpecialWait);
            });
        };
        const float own = float(specialWait({sp.trigger, sp.action})) / float(kTicRate);
        textField(
            y, "Wait", sp.wait > 0 ? number(sp.wait) + " seconds" : "Own, " + number(own) + " seconds",
            [wait](const std::string &s) {
                float v = 0;
                if (parseNumber(s, v))
                    wait(v);
            },
            [wait, from = sp.wait > 0 ? sp.wait : own](int d) {
                wait(std::max(kMinSpecialWait, from + float(d) * 0.5f));
            });
    }
    if (takesMoveTo(sp.action)) {
        // Each wall takes the place its own action can go to, or its own.
        auto to = [each](MoveTo m) {
            each([&](Wall &x) {
                if (!takesMoveTo(x.special.action))
                    return;
                x.special.to = validMoveTo(x.special.action, m) ? m : MoveTo::kOwn;
                x.special.by = x.special.to == MoveTo::kBy ? std::max(x.special.by, 64.0f) : 0;
            });
        };
        auto step = [a = sp.action, m = sp.to](int d) {
            MoveTo next = m;
            do
                next = cycle(next, d);
            while (!validMoveTo(a, next));
            return next;
        };
        field(
            y, "Goes to", moveToLabel(sp.to, sp.action), [to, step] { to(step(1)); },
            [to, step](int d) { to(step(d)); });
        if (sp.to == MoveTo::kBy) {
            auto by = [each](float v) {
                each([&](Wall &x) {
                    if (x.special.to == MoveTo::kBy)
                        x.special.by = std::clamp(v, 1.0f, kMaxSpecialBy);
                });
            };
            textField(
                y, sp.action == Action::kStairs ? "Step" : "Distance", number(sp.by) + " units",
                [by](const std::string &s) {
                    float v = 0;
                    if (parseNumber(s, v))
                        by(v);
                },
                [by, from = sp.by](int d) { by(from + float(d * 8)); });
        }
    }
    if (triggered(sp))
        toggle(y, "Monsters set it off", sp.monsters, [each, on = sp.monsters] {
            each([&](Wall &x) {
                if (x.special && x.special.action != Action::kScroll)
                    x.special.monsters = !on;
            });
        });
    textField(
        y, "Tag", std::to_string(w.tag),
        [each](const std::string &s) { each([&](Wall &x) { x.tag = std::max(0, std::atoi(s.c_str())); }); },
        [each](int d) { each([&](Wall &x) { x.tag = std::max(0, x.tag + d); }); });

    heading(y, "Flags");
    auto flag = [&](const char *label, uint32_t bit) {
        toggle(y, label, (w.flags & bit) != 0, [this, bit, each, on = (w.flags & bit) != 0] {
            each([&](Wall &x) { x.flags = on ? x.flags & ~bit : x.flags | bit; });
        });
    };
    flag("Blocks everything", wallflag::kImpassable);
    flag("Blocks monsters", wallflag::kBlockMonsters);
    flag("Blocks sound", wallflag::kBlockSound);
    flag("Upper unpegged", wallflag::kUpperUnpegged);
    flag("Lower unpegged", wallflag::kLowerUnpegged);
    flag("Secret (a wall on the map)", wallflag::kSecret);
    flag("Hidden from the map", wallflag::kHidden);
    buttonRow(y, {{"Flip",
                   [this] {
                       change();
                       for (int i : _selection)
                           edit::flipWall(_level, i);
                       changed();
                   }},
                  {"Split",
                   [this] {
                       // At each wall's own middle: snapped, it could leave the wall or land on its end.
                       change();
                       const std::vector<int> made =
                           edit::splitInHalf(_level, std::vector<int>(_selection.begin(), _selection.end()));
                       if (made.empty()) {
                           unchange();
                           status("Too short to split.");
                           return;
                       }
                       changed();
                       setMode(Mode::kVertices);
                       _selection = std::set<int>(made.begin(), made.end());
                   }},
                  {"Delete", [this] { deleteSelection(); }}});
    flag("Middle half see-through", wallflag::kTranslucent);
    flag("Ladder", wallflag::kLadder);
    // Only an opening breaks, into the opening it was.
    if (w.twoSided()) {
        heading(y, "Breaks");
        textField(
            y, "Damage to break (0: never)", std::to_string(w.strength),
            [each](const std::string &s) {
                each([&](Wall &x) { x.strength = std::clamp(std::atoi(s.c_str()), 0, kMaxWallStrength); });
            },
            [each](int d) {
                each([&](Wall &x) { x.strength = std::clamp(x.strength + d * 10, 0, kMaxWallStrength); });
            });
        if (w.strength > 0)
            field(y, "Broken texture",
                  w.brokenTex == kNone ? std::string("(none)") : _content.textures.name(w.brokenTex),
                  [this, each] { chooseTexture([each](int t) { each([&](Wall &x) { x.brokenTex = t; }); }, false); });
    }
    heading(y, "Curve");
    textField(
        y, "Pieces", std::to_string(_curvePieces),
        [this](const std::string &s) {
            _curvePieces = std::clamp(std::atoi(s.c_str()), edit::kMinPieces, edit::kMaxPieces);
        },
        [this](int d) { _curvePieces = std::clamp(_curvePieces + d, edit::kMinPieces, edit::kMaxPieces); });
    textField(
        y, "Bulge (out, or - in)", number(_curveBulge), [this](const std::string &s) { parseNumber(s, _curveBulge); },
        [this](int d) { _curveBulge += float(d * 8); });
    buttonRow(y, {{"Curve", [this] { curveSelected(); }}});
    heading(y, "Select the same");
    buttonRow(y, {{"Same special", [this] { selectLike(edit::Same::kSpecial); }},
                  {"Same tag", [this] { selectLike(edit::Same::kTag); }}});
    buttonRow(y, {{"Same textures", [this] { selectLike(edit::Same::kLook); }}});
}

void Editor::panelSectors(int &y) {
    const int si = *_selection.begin();
    const Sector &s = _level.sectors[size_t(si)];
    heading(y,
            _selection.size() == 1 ? "Sector " + std::to_string(si) : std::to_string(_selection.size()) + " sectors");
    auto each = [this](auto fn) {
        change();
        for (int i : _selection)
            fn(_level.sectors[size_t(i)]);
        changed();
    };
    auto height = [&](const char *label, float value, bool ceiling) {
        textField(
            y, label, number(value),
            [each, ceiling](const std::string &str) {
                float v = 0;
                if (parseNumber(str, v))
                    each([&](Sector &x) { (ceiling ? x.ceilZ : x.floorZ) = v; });
            },
            [each, ceiling](int d) { each([&](Sector &x) { (ceiling ? x.ceilZ : x.floorZ) += float(d * 8); }); });
    };
    height("Floor height", s.floorZ, false);
    height("Ceiling height", s.ceilZ, true);
    field(y, "Floor", _content.textures.name(s.floorTex),
          [this, each] { chooseTexture([each](int t) { each([&](Sector &x) { x.floorTex = t; }); }, true); });
    field(y, "Ceiling", _content.textures.name(s.ceilTex),
          [this, each] { chooseTexture([each](int t) { each([&](Sector &x) { x.ceilTex = t; }); }, true); });
    buttonRow(y, {{"Replace texture", [this] { replaceTexture(kNone, true); }},
                  {"Select by texture", [this] { selectUsing(true); }}});
    textField(
        y, "Light", std::to_string(s.light),
        [each](const std::string &str) {
            each([&](Sector &x) { x.light = std::clamp(std::atoi(str.c_str()), 0, 255); });
        },
        [each](int d) { each([&](Sector &x) { x.light = std::clamp(x.light + d * 16, 0, 255); }); });
    const char *fxNames[] = {"Steady", "Flickers", "Strobes", "Strobes slowly", "Glows"};
    field(
        y, "Light changes", fxNames[int(s.lightFx)],
        [each, fx = s.lightFx] { each([&](Sector &x) { x.lightFx = LightFx((int(fx) + 1) % int(LightFx::kCount)); }); },
        [each, fx = s.lightFx](int d) {
            each([&](Sector &x) { x.lightFx = LightFx((int(fx) + d + int(LightFx::kCount)) % int(LightFx::kCount)); });
        });
    const int damages[] = {0, 5, 10, 20};
    field(y, "Floor hurts", s.damage == 0 ? "No" : std::to_string(s.damage) + " a second",
          [each, damage = s.damage, damages] {
              int next = 0;
              for (size_t i = 0; i < 4; ++i)
                  if (damages[i] == damage)
                      next = damages[(i + 1) % 4];
              each([&](Sector &x) { x.damage = next; });
          });
    toggle(y, "Secret area", (s.flags & sectorflag::kSecret) != 0, [each, on = (s.flags & sectorflag::kSecret) != 0] {
        each([&](Sector &x) { x.flags = on ? x.flags & ~sectorflag::kSecret : x.flags | sectorflag::kSecret; });
    });
    textField(
        y, "Tag", std::to_string(s.tag),
        [each](const std::string &str) { each([&](Sector &x) { x.tag = std::max(0, std::atoi(str.c_str())); }); },
        [each](int d) { each([&](Sector &x) { x.tag = std::max(0, x.tag + d); }); });
    buttonRow(y, {{"New tag", [this, each] {
                       int top = 0;
                       for (const Sector &x : _level.sectors)
                           top = std::max(top, x.tag);
                       for (const Wall &x : _level.walls)
                           top = std::max(top, x.tag);
                       each([&](Sector &x) { x.tag = top + 1; });
                       status("Tag " + std::to_string(top + 1) + ": give a wall's special the same tag.");
                   }}});
    heading(y, "Make it");
    auto door = [this](int key) {
        return [this, key] {
            change();
            for (int i : _selection)
                edit::makeDoor(_level, i, _content.textures, key);
            changed();
            status(key == 0 ? std::string("Made a door.")
                            : std::string("Made a ") + kKeyNames[key] + " key door: place the keycard somewhere.");
        };
    };
    buttonRow(y, {{"Door", door(0)}, {"Red door", door(1)}});
    buttonRow(y, {{"Blue door", door(2)}, {"Yellow door", door(3)}});
    buttonRow(y, {{"Lift",
                   [this] {
                       change();
                       for (int i : _selection)
                           edit::makeLift(_level, i, _content.textures);
                       changed();
                       status("Made a lift: its floor lowers to the lowest beside it when used.");
                   }},
                  {"Delete", [this] { deleteSelection(); }}});
    if (_selection.size() > 1) {
        buttonRow(y, {{"Stairs up", [this] { stairs(16); }}, {"Stairs down", [this] { stairs(-16); }}});
        buttonRow(y, {{"Join", [this] { joinSelected(); }}});
    }
    heading(y, "Textures moved");
    // Each a number, in texels east or north; the wheel moves it 8 at a time.
    auto moved = [&](const char *label, float value, Vec2 Sector::*which, bool x, float most) {
        textField(
            y, label, number(value),
            [each, which, x, most](const std::string &str) {
                float v = 0;
                if (parseNumber(str, v))
                    each([&](Sector &s) { ((s.*which).*(x ? &Vec2::x : &Vec2::y)) = std::clamp(v, -most, most); });
            },
            [each, which, x, most](int d) {
                each([&](Sector &s) {
                    float &v = (s.*which).*(x ? &Vec2::x : &Vec2::y);
                    v = std::clamp(v + float(d * 8), -most, most);
                });
            });
    };
    const float scrollMost = float(kMaxFlatScroll);
    moved("Floor east", s.floorOffset.x, &Sector::floorOffset, true, kMaxFlatOffset);
    moved("Floor north", s.floorOffset.y, &Sector::floorOffset, false, kMaxFlatOffset);
    moved("Ceiling east", s.ceilOffset.x, &Sector::ceilOffset, true, kMaxFlatOffset);
    moved("Ceiling north", s.ceilOffset.y, &Sector::ceilOffset, false, kMaxFlatOffset);
    moved("Floor scrolls east", s.floorScroll.x, &Sector::floorScroll, true, scrollMost);
    moved("Floor scrolls north", s.floorScroll.y, &Sector::floorScroll, false, scrollMost);
    toggle(y, "Floor carries things", (s.flags & sectorflag::kCarry) != 0,
           [each, on = (s.flags & sectorflag::kCarry) != 0] {
               each([&](Sector &x) { x.flags = on ? x.flags & ~sectorflag::kCarry : x.flags | sectorflag::kCarry; });
           });
    heading(y, "Water");
    const bool water = (s.flags & sectorflag::kWater) != 0;
    // Turned on, it's 64 deep, as the engine's own water, unless it had a height and a texture already.
    toggle(y, "Filled with water", water, [this, each, water] {
        const int tex = _content.textures.find("WATER");
        each([&](Sector &x) {
            x.flags = water ? x.flags & ~sectorflag::kWater : x.flags | sectorflag::kWater;
            if (!water && x.waterZ <= x.floorZ)
                x.waterZ = x.floorZ + 64;
            if (!water && x.waterTex == kNone)
                x.waterTex = tex;
        });
    });
    if (water) {
        textField(
            y, "Water height", number(s.waterZ),
            [each](const std::string &str) {
                float v = 0;
                if (parseNumber(str, v))
                    each([&](Sector &x) { x.waterZ = v; });
            },
            [each](int d) { each([&](Sector &x) { x.waterZ += float(d * 8); }); });
        field(y, "Water texture", _content.textures.name(s.waterTex),
              [this, each] { chooseTexture([each](int t) { each([&](Sector &x) { x.waterTex = t; }); }, true); });
    }
    heading(y, "Colour");
    // A click goes on to the next, the wheel either way.
    auto cycle = [&](const char *label, int Sector::*which, int count, const char *(*name)(int)) {
        const int now = s.*which;
        field(
            y, label, now == 0 ? std::string(which == &Sector::tint ? "White" : "None") : capitalised(name(now)),
            [each, which, count, now] { each([&](Sector &x) { x.*which = (now + 1) % count; }); },
            [each, which, count, now](int d) {
                each([&](Sector &x) { x.*which = (now + d % count + count) % count; });
            });
    };
    cycle("Light colour", &Sector::tint, kTints, tintName);
    cycle("Fog", &Sector::fog, kFogs, fogName);
    // Spread from the first clicked to the last.
    if (_selection.size() > 2) {
        heading(y, "Gradients");
        buttonRow(y, {{"Light gradient", [this] { grade(edit::Graded::kLight); }},
                      {"Floor gradient", [this] { grade(edit::Graded::kFloor); }}});
        buttonRow(y, {{"Ceiling gradient", [this] { grade(edit::Graded::kCeiling); }}});
    }
    heading(y, "Select the same");
    buttonRow(y, {{"Same tag", [this] { selectLike(edit::Same::kTag); }},
                  {"Same light", [this] { selectLike(edit::Same::kLight); }}});
    buttonRow(y, {{"Same heights", [this] { selectLike(edit::Same::kHeights); }},
                  {"Same textures", [this] { selectLike(edit::Same::kLook); }}});
    panelShape(y);
}

void Editor::panelThings(int &y) {
    const int ti = *_selection.begin();
    const Thing &t = _level.things[size_t(ti)];
    heading(y, _selection.size() == 1 ? "Thing " + std::to_string(ti) : std::to_string(_selection.size()) + " things");
    auto each = [this](auto fn) {
        change();
        for (int i : _selection)
            fn(_level.things[size_t(i)]);
        changed();
    };
    const int def = _content.things.find(t.type);
    if (def != kNone) {
        const ThingDef &d = _content.things[def];
        const SpriteFrame &f = _content.sprites.get(d.editorFrame);
        const int boxH = int(96 * _u);
        const float scale =
            std::min(float(boxH) / float(std::max(1, f.h)), float(_panelW / 2) / float(std::max(1, f.w)));
        _canvas.fill(_w - _panelW + int(10 * _u), y, _panelW - int(20 * _u), boxH + int(8 * _u), {14, 16, 20, 255});
        _canvas.sprite(f, _content.palette, _w - _panelW / 2,
                       y + boxH + int(4 * _u) - int(float(f.h - f.originY) * scale), std::min(scale, 3.0f));
        y += boxH + int(14 * _u);
    }
    field(y, "Kind", def == kNone ? t.type : _content.things[def].label, [this, each] {
        chooseThing([this, each](const std::string &type) {
            _thingType = type;
            each([&](Thing &x) { x.type = type; });
        });
    });
    textField(
        y, "Facing", number(t.angle) + " degrees",
        [each](const std::string &s) {
            float v = 0;
            if (parseNumber(s, v))
                each([&](Thing &x) { x.angle = std::fmod(std::fmod(v, 360.0f) + 360.0f, 360.0f); });
        },
        [each](int d) { each([&](Thing &x) { x.angle = std::fmod(x.angle + float(d * 45) + 360.0f, 360.0f); }); });
    auto flag = [&](const char *label, uint32_t bit) {
        toggle(y, label, (t.flags & bit) != 0, [each, bit, on = (t.flags & bit) != 0] {
            each([&](Thing &x) { x.flags = on ? x.flags & ~bit : x.flags | bit; });
        });
    };
    flag("On the easy skills", thingflag::kEasy);
    flag("On Standard issue", thingflag::kMedium);
    flag("On the hard skills", thingflag::kHard);
    flag("Waits to see you", thingflag::kAmbush);
    textField(
        y, "Tag", std::to_string(t.tag),
        [each](const std::string &s) { each([&](Thing &x) { x.tag = std::max(0, std::atoi(s.c_str())); }); },
        [each](int d) { each([&](Thing &x) { x.tag = std::max(0, x.tag + d); }); });
    if (def != kNone && showsMessage(_content.things[def].kind)) {
        const size_t m = size_t(t.tag);
        field(y, _content.things[def].kind == ThingKind::kCharacter ? "Says" : "Shows",
              m >= 1 && m <= _level.info.messages.size() ? _level.info.messages[m - 1] : "(no message)",
              [this] { openMapInfo(); });
    }
    buttonRow(y, {{"Delete", [this] { deleteSelection(); }}});
    heading(y, "Select the same");
    buttonRow(y, {{"Same kind", [this] { selectLike(edit::Same::kKind); }},
                  {"Same tag", [this] { selectLike(edit::Same::kTag); }}});
    panelShape(y);
}

void Editor::drawPopup() {
    if (_popup == Popup::kNone)
        return;
    // Only the popup can be clicked.
    _nextHits.clear();
    Canvas &c = _canvas;
    c.fill(0, 0, _w, _h, {0, 0, 0, 150});
    const int pw = std::min(_w - int(60 * _u), int(980 * _u));
    const int ph = _h - int(80 * _u);
    const int px = (_w - pw) / 2;
    const int py = int(40 * _u);
    c.fill(px, py, pw, ph, kBack);
    c.frame(px, py, pw, ph, kAccent, std::max(1, int(2 * _u)));
    const float size = 16 * _u;
    const int pad = int(16 * _u);
    int y = py + pad;
    auto close = [this] {
        _popup = Popup::kNone;
        _typing.reset();
        _sys.setTextInput(false);
    };
    auto title = [&](const std::string &t) {
        c.text(px + pad, y, t, 24 * _u, kValue, true);
        button(px + pw - pad - int(80 * _u), y, int(80 * _u), int(28 * _u), "Close", close);
        y += int(40 * _u);
    };
    auto filterLine = [&] {
        const std::string f = "Type to narrow the list: " + _filter + ((_now / 500) % 2 ? "_" : " ");
        c.text(px + pad, y, f, size, kDim);
        y += int(30 * _u);
    };
    // A row of a list that can be clicked.
    auto row = [&](const std::string &left, const std::string &right, Rgba colour, std::function<void()> fn) {
        const int h = int(26 * _u);
        if (y + h > py + ph - pad)
            return false;
        const bool hot =
            _mouseX >= float(px) && _mouseY >= float(y) && _mouseX < float(px + pw) && _mouseY < float(y + h);
        if (hot && fn)
            c.fill(px + pad / 2, y, pw - pad, h, kHot);
        c.text(px + pad, y + int(4 * _u), left, size, colour);
        if (!right.empty())
            c.text(px + pw - pad - c.textWidth(right, size), y + int(4 * _u), right, size, kDim);
        if (fn)
            _nextHits.push_back({px, y, pw, h, std::move(fn), {}});
        y += h;
        return true;
    };

    switch (_popup) {
    case Popup::kNone:
        break;
    case Popup::kTextures: {
        title(!_textureTitle.empty() ? _textureTitle : _flatsOnly ? "Floor or ceiling texture" : "Wall texture");
        filterLine();
        // The kind wanted first.
        std::vector<int> order;
        const TextureSet &ts = _content.textures;
        // The set holds the missing names of every map opened, so only this one's are listed.
        const auto listed = [&](int i) {
            return !ts[i].missing ||
                   (_listMissing && (!edit::wallsUsing(_level, i).empty() || !edit::sectorsUsing(_level, i).empty()));
        };
        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < ts.size(); ++i) {
                const TextureUse use = ts.use(i);
                const bool wanted = _flatsOnly ? use != TextureUse::kWall : use == TextureUse::kWall;
                if (wanted == (pass == 0) && matches(ts[i].name, _filter) && listed(i))
                    order.push_back(i);
            }
        order.insert(order.begin(), kNone);
        const int cell = int(112 * _u);
        const int cols = std::max(1, (pw - pad * 2) / cell);
        const int rowsShown = std::max(1, (py + ph - pad - y) / (cell + int(18 * _u)));
        _scroll = std::min(_scroll, std::max(0, (int(order.size()) + cols - 1) / cols - rowsShown));
        for (size_t n = size_t(_scroll * cols); n < order.size(); ++n) {
            const int i = int(n) - _scroll * cols;
            const int cx = px + pad + (i % cols) * cell;
            const int cy = y + (i / cols) * (cell + int(18 * _u));
            if (cy + cell > py + ph - pad)
                break;
            const int tex = order[n];
            const bool hot = _mouseX >= float(cx) && _mouseY >= float(cy) && _mouseX < float(cx + cell) &&
                             _mouseY < float(cy + cell + int(18 * _u));
            c.fill(cx + 2, cy + 2, cell - 4, cell - 4, hot ? kHot : Rgba{12, 14, 18, 255});
            if (tex != kNone)
                c.texture(ts[tex], _content.palette, cx + int(8 * _u), cy + int(6 * _u), cell - int(16 * _u),
                          cell - int(28 * _u), uint32_t(_now * 60 / 1000));
            std::string name = tex == kNone ? "(none)" : ts[tex].name;
            while (name.size() > 1 && c.textWidth(name, 13 * _u) > cell - 6)
                name.pop_back();
            const bool missing = tex != kNone && ts[tex].missing;
            c.centred(cx + cell / 2, cy + cell - int(20 * _u), name, 13 * _u, hot ? kValue : missing ? kError : kText);
            _nextHits.push_back({cx,
                                 cy,
                                 cell,
                                 cell,
                                 [this, tex, close] {
                                     const auto fn = _onTexture;
                                     close();
                                     if (fn)
                                         fn(tex);
                                 },
                                 {}});
        }
        break;
    }
    case Popup::kThings: {
        title("Kind of thing");
        filterLine();
        std::vector<int> shown;
        const auto &defs = _content.things.defs();
        for (size_t i = 0; i < defs.size(); ++i) {
            const ThingDef &d = defs[i];
            if (d.category.empty() || d.kind == ThingKind::kProjectile || d.kind == ThingKind::kEffect)
                continue;
            if (matches(d.label, _filter) || matches(d.category, _filter) || matches(d.name, _filter))
                shown.push_back(int(i));
        }
        // By category, keeping the catalog's order within each.
        std::stable_sort(shown.begin(), shown.end(),
                         [&](int a, int b) { return defs[size_t(a)].category < defs[size_t(b)].category; });
        const int rowH = int(26 * _u);
        const int visible = std::max(1, (py + ph - pad - y) / rowH);
        _scroll = std::min(_scroll, std::max(0, int(shown.size()) - visible));
        for (size_t n = size_t(_scroll); n < shown.size(); ++n) {
            const ThingDef &d = defs[size_t(shown[n])];
            const std::string name = d.name;
            if (!row(d.label, d.category + "   " + d.name, kText, [this, name, close] {
                    const auto fn = _onThing;
                    close();
                    if (fn)
                        fn(name);
                }))
                break;
        }
        break;
    }
    case Popup::kSpecials: {
        title("What the wall does");
        filterLine();
        std::vector<const LineSpecial *> shown;
        for (const LineSpecial &s : lineSpecials())
            if (matches(s.label, _filter) || matches(s.name, _filter))
                shown.push_back(&s);
        auto pick = [this, close](const Special &s) {
            return [this, s, close] {
                const auto fn = _onSpecial;
                close();
                if (fn)
                    fn(s);
            };
        };
        row("Nothing", "", kText, pick({}));
        _scroll = std::min(_scroll, std::max(0, int(shown.size()) - 1));
        for (size_t n = size_t(_scroll); n < shown.size(); ++n)
            if (!row(shown[n]->label, triggerLabel(shown[n]->trigger), kText, pick(shown[n]->special())))
                break;
        break;
    }
    case Popup::kMapInfo: {
        title("The map: " + _mapName);
        MapInfo &info = _level.info;
        auto text = [&](const std::string &label, std::string &value) {
            const bool typing = _typing && _typing->label == label;
            row(label + ":  " +
                    (typing          ? _typing->text + "_"
                     : value.empty() ? "(none)"
                                     : value),
                "", typing ? kAccent : kText, [this, label, &value] {
                    startTyping(label, value, [this, &value](const std::string &s) {
                        change();
                        value = s;
                        changed();
                    });
                });
        };
        text("Title", info.title);
        // Music: a built-in piece, or a file of the music folder by its name.
        std::vector<std::string> music = builtInMusic();
        std::error_code ec;
        for (const auto &f : std::filesystem::directory_iterator(_content.project.folder(kMusicFolder), ec))
            if (f.is_regular_file(ec))
                music.push_back(f.path().filename().string());
        row("Music:  " + (info.music.empty() ? std::string("(none)") : info.music), "click for the next", kText,
            [this, music] {
                std::string &m = _level.info.music;
                auto it = std::find(music.begin(), music.end(), m);
                change();
                m = it == music.end() || it + 1 == music.end() ? (it == music.end() ? music.front() : "") : *(it + 1);
                changed();
            });
        row("Sky:  " + info.sky, "click for the next", kText, [this] {
            const std::string skies[] = {"SKY1", "SKY2", "SKY3"};
            int i = 0;
            for (int n = 0; n < 3; ++n)
                if (skies[n] == _level.info.sky)
                    i = (n + 1) % 3;
            change();
            _level.info.sky = skies[i];
            changed();
        });
        text("Next map", info.next);
        text("Secret exit's map", info.secretNext);
        const bool typingPar = _typing && _typing->label == "Par";
        row("Par time:  " + (typingPar ? _typing->text + "_" : std::to_string(info.par) + " seconds"), "",
            typingPar ? kAccent : kText, [this] {
                startTyping("Par", std::to_string(_level.info.par), [this](const std::string &s) {
                    change();
                    _level.info.par = std::max(0, std::atoi(s.c_str()));
                    changed();
                });
            });
        y += int(10 * _u);
        c.text(px + pad, y, "Messages, shown by terminals and message walls by their tag ('|' starts a line):", size,
               kAccent, true);
        button(px + pw - pad - int(150 * _u), y - int(4 * _u), int(150 * _u), int(28 * _u), "Add a message", [this] {
            change();
            _level.info.messages.emplace_back("A new message.");
            changed();
        });
        y += int(28 * _u);
        // The wheel scrolls the messages: the rows above them stay.
        _scroll = std::min(_scroll, std::max(0, int(info.messages.size()) - 1));
        for (size_t i = size_t(_scroll); i < info.messages.size(); ++i) {
            const std::string label = "Message " + std::to_string(i + 1);
            const bool typing = _typing && _typing->label == label;
            std::string shown = typing ? _typing->text + "_" : info.messages[i];
            while (shown.size() > 1 && c.textWidth(label + ":  " + shown, size) > pw - pad * 2 - int(110 * _u))
                shown.erase(typing ? 0 : shown.size() - 1, 1);
            const bool shownRow = row(label + ":  " + shown, "", typing ? kAccent : kText, [this, i, label] {
                startTyping(label, _level.info.messages[i], [this, i](const std::string &s) {
                    change();
                    if (i < _level.info.messages.size())
                        _level.info.messages[i] = s;
                    changed();
                });
            });
            if (!shownRow)
                break;
            button(px + pw - pad - int(90 * _u), y - int(26 * _u), int(90 * _u), int(24 * _u), "Remove", [this, i] {
                change();
                edit::removeMessage(_level, i, _content.things);
                changed();
            });
        }
        break;
    }
    case Popup::kPrefabs: {
        title("Prefabs");
        c.text(px + pad, y,
               _geometry.sectors.empty() ? std::string("Nothing copied: select sectors and press Ctrl+Shift+C.")
                                         : "Copied: " + _geometryName + ".",
               size, kDim);
        y += int(30 * _u);
        const bool typingName = _typing && _typing->label == "Prefab name";
        row("Save what's copied as a prefab:  " + (typingName ? _typing->text + "_" : std::string("click to name it")),
            "", typingName ? kAccent : kText,
            [this] { startTyping("Prefab name", "", [this](const std::string &name) { savePrefab(name); }); });
        y += int(10 * _u);
        c.text(px + pad, y, "The project's prefabs: click one to insert it at the middle of the view", size, kAccent,
               true);
        y += int(28 * _u);
        filterLine();
        std::vector<std::string> shown;
        for (const std::string &name : _content.project.prefabs())
            if (matches(name, _filter))
                shown.push_back(name);
        if (shown.empty())
            c.text(px + pad, y,
                   _filter.empty() ? "None yet: a prefab saved here goes in the project's prefabs folder."
                                   : "None has that in its name.",
                   size, kDim);
        const int visible = std::max(1, (py + ph - pad - y) / int(26 * _u));
        _scroll = std::min(_scroll, std::max(0, int(shown.size()) - visible));
        for (size_t n = size_t(_scroll); n < shown.size(); ++n) {
            const std::string name = shown[n];
            if (!row(name, "", kText, [this, name] { insertPrefab(name); }))
                break;
            button(px + pw - pad - int(90 * _u), y - int(26 * _u), int(90 * _u), int(24 * _u), "Delete", [this, name] {
                confirm("Delete prefab " + name + "? Its file goes, and can't be brought back.",
                        [this, name] {
                            _popup = Popup::kPrefabs; // again, after asking
                            if (Error e = edit::deletePrefab(_content.project, name))
                                status("Not deleted: " + e.message);
                            else
                                status("Deleted prefab " + name + ".");
                        },
                        {});
            });
        }
        break;
    }
    case Popup::kMaps: {
        title("The project: " + _content.project.title);
        Project &p = _content.project;
        auto text = [&](const std::string &label, std::string &value) {
            const bool typing = _typing && _typing->label == label;
            row(label + ":  " + (typing ? _typing->text + "_" : value), "", typing ? kAccent : kText,
                [this, label, &value] {
                    startTyping(label, value, [this, &value](const std::string &s) {
                        const std::string was = value;
                        value = s;
                        if (Error e = _content.project.save()) {
                            value = was;
                            status("Couldn't save strata.ini: " + e.message);
                        }
                    });
                });
        };
        text("Title", p.title);
        text("Author", p.author);
        text("Version", p.version);
        text("Description", p.description);
        for (size_t i = 0; i < p.episodes.size(); ++i) {
            text("Episode " + std::to_string(i + 1), p.episodes[i].title);
            if (p.episodes.size() > 1)
                button(px + pw - pad - int(90 * _u), y - int(26 * _u), int(90 * _u), int(24 * _u), "Remove", [this, i] {
                    const Episode &e = _content.project.episodes[i];
                    confirm("Remove episode " + std::to_string(i + 1) + ", " + e.title + "? Its maps stay.",
                            [this, i] {
                                _popup = Popup::kMaps; // again, after asking
                                if (Error err = edit::removeEpisode(_content.project, i))
                                    status("Not removed: " + err.message);
                            },
                            {});
                });
            text("Episode " + std::to_string(i + 1) + " starts at", p.episodes[i].start);
            const std::string floorsLabel = "Episode " + std::to_string(i + 1) + " floors";
            const bool typingFloors = _typing && _typing->label == floorsLabel;
            const std::string floors = joinFloors(p.episodes[i].floors);
            row(floorsLabel + ":  " +
                    (typingFloors     ? _typing->text + "_"
                     : floors.empty() ? "none"
                                      : floors),
                "", typingFloors ? kAccent : kText, [this, floorsLabel, floors, i] {
                    startTyping(floorsLabel, floors, [this, i](const std::string &s) {
                        std::vector<std::string> names = splitFloors(s);
                        for (const std::string &n : names)
                            if (!validMapName(n)) {
                                status("\"" + n + "\" can't name a map: letters, digits, _ and - only.");
                                return;
                            }
                        std::vector<std::string> &value = _content.project.episodes[i].floors;
                        const std::vector<std::string> was = value;
                        value = std::move(names);
                        if (Error e = _content.project.save()) {
                            value = was;
                            status("Couldn't save strata.ini: " + e.message);
                        }
                    });
                });
        }
        row("Add an episode, starting at " + _mapName, "", kText, [this] {
            if (Error e = edit::addEpisode(_content.project, _mapName))
                status("Not added: " + e.message);
            else
                status("Added episode " + std::to_string(_content.project.episodes.size()) + ".");
        });
        y += int(10 * _u);
        c.text(px + pad, y, "Maps: click one to open it", size, kAccent, true);
        y += int(28 * _u);
        const bool typingNew = _typing && _typing->label == "New map";
        row("New map:  " + (typingNew ? _typing->text + "_" : std::string("click to name it")), "",
            typingNew ? kAccent : kText, [this] {
                startTyping("New map", "", [this](const std::string &name) {
                    if (!validMapName(name)) {
                        status("A map's name is letters, digits, _ and -.");
                        return;
                    }
                    const auto go = [this, name] {
                        _popup = Popup::kNone;
                        _sys.setTextInput(false);
                        open(name);
                    };
                    if (unsaved())
                        confirm("Leave " + _mapName + " without saving its changes?", go, {});
                    else
                        go();
                });
            });
        for (const std::string &name : p.maps()) {
            if (!matches(name, _filter))
                continue;
            const std::string renaming = "Rename " + name;
            const bool typingName = _typing && _typing->label == renaming;
            const std::string label = typingName         ? name + " to:  " + _typing->text + "_"
                                      : name == _mapName ? name + "  (open now)"
                                                         : name;
            if (!row(label, "", name == _mapName ? kValue : kText, [this, name] {
                    const auto go = [this, name] {
                        _popup = Popup::kNone;
                        _sys.setTextInput(false);
                        open(name);
                    };
                    if (unsaved())
                        confirm("Leave " + _mapName + " without saving its changes?", go, {});
                    else
                        go();
                }))
                break;
            const int by = y - int(26 * _u);
            button(px + pw - pad - int(90 * _u), by, int(90 * _u), int(24 * _u), "Delete", [this, name] {
                if (name == _mapName) {
                    status("That's the map open: open another to delete it.");
                    return;
                }
                const std::vector<std::string> naming = edit::mapsNaming(_content.project, _content.textures, name);
                confirm("Delete map " + name + "? Its file goes, and can't be brought back." +
                            (naming.empty() ? std::string()
                                            : " " + std::to_string(naming.size()) +
                                                  " other maps go on to it, which the checks will say."),
                        [this, name] {
                            _popup = Popup::kMaps; // again, after asking
                            if (Error e = edit::deleteMap(_content.project, name))
                                status("Not deleted: " + e.message);
                            else
                                status("Deleted map " + name + ".");
                        },
                        {});
            });
            button(px + pw - pad - int(186 * _u), by, int(90 * _u), int(24 * _u), "Rename", [this, renaming, name] {
                startTyping(renaming, name, [this, name](const std::string &to) { renameMap(name, to); });
            });
        }
        break;
    }
    case Popup::kChecks: {
        title(_problems.empty() ? "No problems found" : std::to_string(_problems.size()) + " problems");
        _scroll = std::min(_scroll, std::max(0, int(_problems.size()) - 1));
        for (size_t n = size_t(_scroll); n < _problems.size(); ++n) {
            const Problem pr = _problems[n];
            const bool error = pr.severity == Problem::Severity::kError;
            if (!row((error ? "Error: " : "Warning: ") + pr.text, "", error ? kError : kWarning, [this, pr, close] {
                    close();
                    if (pr.where == Problem::Where::kMap)
                        return;
                    jumpTo(pr.at, std::max(_zoom, 1.0f));
                    switch (pr.where) {
                    case Problem::Where::kVertex:
                        setMode(Mode::kVertices);
                        break;
                    case Problem::Where::kWall:
                        setMode(Mode::kWalls);
                        break;
                    case Problem::Where::kSector:
                        setMode(Mode::kSectors);
                        break;
                    case Problem::Where::kThing:
                        setMode(Mode::kThings);
                        break;
                    case Problem::Where::kMap:
                        break;
                    }
                    _selection = {pr.index};
                }))
                break;
        }
        break;
    }
    case Popup::kHelp: {
        title("The editor's keys");
        const std::vector<std::pair<std::string, std::string>> &lines = editorKeys();
        // As many as fit, from the first scrolled to: Up, Down, PageUp and PageDown scroll.
        const int rowH = int(25 * _u);
        const int fit = std::max(1, (py + ph - pad - y) / rowH);
        _scroll = std::clamp(_scroll, 0, std::max(0, int(lines.size()) - fit));
        for (int i = _scroll; i < int(lines.size()) && i < _scroll + fit; ++i) {
            c.text(px + pad, y, lines[size_t(i)].first, size, kValue, true);
            c.text(px + pad + int(300 * _u), y, lines[size_t(i)].second, size, kText);
            y += rowH;
        }
        _helpShown = {_scroll, std::min(int(lines.size()), _scroll + fit)};
        break;
    }
    case Popup::kConfirm: {
        y = py + ph / 2 - int(60 * _u);
        c.centred(_w / 2, y, _confirmText, 22 * _u, kText, true);
        y += int(60 * _u);
        const int bw = int(140 * _u);
        const int bh = int(34 * _u);
        auto choice = [this](const std::function<void()> &fn) {
            return [this, fn] {
                _popup = Popup::kNone;
                if (fn)
                    fn();
            };
        };
        if (_onNo) {
            button(_w / 2 - bw * 3 / 2 - int(10 * _u), y, bw, bh, "Save", choice(_onYes));
            button(_w / 2 - bw / 2, y, bw, bh, "Don't save", choice(_onNo));
            button(_w / 2 + bw / 2 + int(10 * _u), y, bw, bh, "Cancel", choice({}));
        } else {
            button(_w / 2 - bw - int(5 * _u), y, bw, bh, "Yes", choice(_onYes));
            button(_w / 2 + int(5 * _u), y, bw, bh, "No", choice({}));
        }
        break;
    }
    }
}

} // namespace reluva::strata
