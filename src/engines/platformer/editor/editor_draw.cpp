// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's screen: its toolbar, the level, the panel at the right and
// the status line; and what the mouse can click on each, set up as they're drawn.

#include "common/text.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/canvas.h"
#include "graphics/font.h"

#include <algorithm>

namespace reluva::platformer {

namespace {

constexpr int kRowH = 11;
constexpr int kLabelW = 78;
// A tile's time in an animation, in ticks: given when Turns Into is set first, and the most tiles.ini takes.
constexpr int kAnimTicks = 10;
constexpr int kMaxAnimTicks = 6000;

const Color kBackground = {28, 28, 40};
const Color kPanelColour = {44, 44, 60};
const Color kButtonColour = {70, 70, 96};
const Color kButtonOn = {96, 112, 184};
const Color kTextColour = {235, 235, 235};
const Color kLabelColour = {160, 160, 184};
const Color kYellow = {255, 255, 85};
const Color kWhite = {255, 255, 255};
const Color kBlack = {0, 0, 0};
const Color kRed = {255, 96, 96};

std::vector<std::string> wrapText(const std::string &text, int columns) {
    std::vector<std::string> lines;
    for (const std::string &paragraph : text::split(text, '\n')) {
        std::string line;
        for (const std::string &word : text::split(paragraph, ' ')) {
            if (word.empty())
                continue;
            if (!line.empty() && int(line.size() + 1 + word.size()) > columns) {
                lines.push_back(line);
                line.clear();
            }
            line += (line.empty() ? "" : " ") + word;
        }
        lines.push_back(line);
    }
    return lines;
}

std::string clip(const std::string &text, int width) {
    const int columns = std::max(1, width / font::kAdvance);
    return int(text.size()) <= columns ? text : text.substr(0, size_t(std::max(1, columns - 1))) + "~";
}

// The sprite frame the editor shows an object with, and where its handle goes, in the level's pixels.
std::string objectIcon(const LevelObject &o, const ObjectSpec &spec, int &px, int &py) {
    int w = 0;
    int h = 0;
    objectSize(o, w, h);
    px = o.x * kTileSize + w * kTileSize / 2;
    py = (o.y + h) * kTileSize;
    std::string icon = spec.icon;
    if (o.type == "points")
        icon = "item." + objectProp(o, "value");
    else if (o.type == "key")
        icon = "item.key." + objectProp(o, "color");
    else if (o.type == "holder")
        icon = "holder." + objectProp(o, "color");
    else if (o.type == "shooter" && (objectProp(o, "dir") == "up" || objectProp(o, "dir") == "down"))
        icon = "shooter." + objectProp(o, "dir");
    if (o.type == "platform" || o.type == "fallplat")
        py = o.y * kTileSize + kTileSize / 2;
    else if (o.type == "points" || o.type == "drop" || o.type == "life" || o.type == "ammo" || o.type == "key" ||
             o.type == "goal")
        py -= 2;
    return icon;
}

const char *arrowGlyph(const std::string &dir) {
    if (dir == "left")
        return "<";
    if (dir == "right")
        return ">";
    if (dir == "up")
        return "^";
    if (dir == "down")
        return "v";
    if (dir == "stop")
        return "x";
    return dir == "up-left" || dir == "down-right" ? "\\" : "/";
}

Color areaColour(const LevelObject &o) {
    if (o.type == "door") {
        const int c = keyColor(objectProp(o, "color"));
        const Color colours[kKeyColors] = {{255, 85, 85}, {85, 85, 255}, {85, 255, 85}, {255, 255, 85}};
        return c >= 0 ? colours[c] : Color{170, 170, 170};
    }
    if (o.type == "zapper")
        return {255, 85, 255};
    if (o.type == "bridge")
        return {170, 85, 0};
    if (o.type == "arrow")
        return {255, 170, 0};
    return {170, 170, 170};
}

} // namespace

void Editor::button(int x, int y, int w, const std::string &label, bool on, std::function<void()> left,
                    std::function<void()> right) {
    const int h = kRowH + 3;
    const bool hover = _mouseX >= x && _mouseY >= y && _mouseX < x + w && _mouseY < y + h;
    canvas::fill(_screen, x, y, w, h, on ? kButtonOn : kButtonColour);
    if (hover)
        canvas::frame(_screen, x, y, w, h, kLabelColour);
    canvas::text(_screen, x + (w - canvas::textWidth(label)) / 2, y + 3, label, kTextColour);
    _buttons.push_back({x, y, w, h, std::move(left), std::move(right)});
}

int Editor::row(int x, int y, int w, const std::string &label, const std::string &value, std::function<void()> left,
                std::function<void()> right) {
    const bool hover = _mouseX >= x && _mouseY >= y && _mouseX < x + w && _mouseY < y + kRowH;
    if (hover && left)
        canvas::fill(_screen, x, y, w, kRowH, kButtonColour);
    canvas::text(_screen, x + 2, y + 1, clip(label, kLabelW - 4), kLabelColour);
    canvas::text(_screen, x + kLabelW, y + 1, clip(value, w - kLabelW - 2), kTextColour);
    if (left || right)
        _buttons.push_back({x, y, w, kRowH, std::move(left), std::move(right)});
    return y + kRowH;
}

void Editor::draw() {
    _buttons.clear();
    canvas::fill(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    drawMap();
    drawToolbar();
    drawPanel();
    drawStatus();
    if (_help || !_choices.empty())
        _buttons.clear(); // only the box over the rest can be clicked
    if (_help)
        drawHelp();
    else if (!_choices.empty())
        drawConfirm();
}

void Editor::drawToolbar() {
    canvas::fill(_screen, 0, 0, kEditorW, kToolbarH, kPanelColour);
    int x = 3;
    const auto add = [&](const std::string &label, bool on, std::function<void()> left) {
        const int w = canvas::textWidth(label) + 4;
        button(x, 3, w, label, on, std::move(left));
        x += w + 1;
    };
    add("Back", _layer == Layer::kBack, [this] { setLayer(Layer::kBack); });
    add("Front", _layer == Layer::kFront, [this] { setLayer(Layer::kFront); });
    add("Objects", _layer == Layer::kObjects, [this] { setLayer(Layer::kObjects); });
    x += 4;
    const struct {
        const char *label;
        Tool tool;
    } tools[] = {{"Draw", Tool::kDraw}, {"Box", Tool::kRect},    {"Fill", Tool::kFill},
                 {"Pick", Tool::kPick}, {"Erase", Tool::kErase}, {"Select", Tool::kSelect}};
    for (const auto &t : tools)
        add(t.label, _tool == t.tool && _layer != Layer::kObjects, [this, tool = t.tool] {
            if (_layer == Layer::kObjects)
                setLayer(Layer::kFront);
            setTool(tool);
        });
    x += 4;
    add("Grid", _grid, [this] { _grid = !_grid; });
    add("Undo", false, [this] { undo(); });
    add("Redo", false, [this] { redo(); });
    x += 4;
    add("Level", _panel == Panel::kLevel, [this] { showPanel(Panel::kLevel); });
    add("Game", _panel == Panel::kGame, [this] { showPanel(Panel::kGame); });
    add("Open", _panel == Panel::kOpen, [this] { showPanel(Panel::kOpen); });
    add("Check", _panel == Panel::kCheck, [this] { showPanel(Panel::kCheck); });
    add("Save", false, [this] { save(); });
    add("Play", false, [this] { playtest(false); });
    add("Help", _help, [this] { _help = true; });
}

void Editor::drawMap() {
    Surface &m = _mapSurface;
    const TileSet &tiles = _art.tiles();
    const int z = _zoom;
    const int ts = kTileSize * z;
    const int ox = -_viewX * z;
    const int oy = -_viewY * z;
    const uint64_t ticks = _sys.getMillis() * kTicksPerSecond / 1000;
    canvas::fill(m, 0, 0, m.w, m.h, kBackground);
    canvas::fill(m, ox, oy, _level.width * ts, _level.height * ts, _level.sky);
    const int x0 = std::max(0, _viewX / kTileSize - 1);
    const int y0 = std::max(0, _viewY / kTileSize - 1);
    const int x1 = std::min(_level.width, (_viewX + kMapW / z) / kTileSize + 2);
    const int y1 = std::min(_level.height, (_viewY + kMapH / z) / kTileSize + 2);
    for (int p = 0; p < kPlanes; ++p)
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const uint16_t t = _level.tile(Plane(p), x, y);
                if (t == 0)
                    continue;
                drawTile(m, tiles, animatedTile(tiles, t, ticks), ox + x * ts, oy + y * ts, z);
                // The plane not being drawn on is dimmed, to tell the two apart.
                if (p == kFrontPlane && _layer == Layer::kBack)
                    canvas::shade(m, ox + x * ts, oy + y * ts, ts, ts, kBlack, 140);
            }
    if (_grid && z >= 2)
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                canvas::shade(m, ox + x * ts, oy + y * ts, ts, 1, kBlack, 50);
                canvas::shade(m, ox + x * ts, oy + y * ts + 1, 1, ts - 1, kBlack, 50);
            }
    canvas::frame(m, ox - 1, oy - 1, _level.width * ts + 2, _level.height * ts + 2, kWhite);

    if (_objectsShown || _layer == Layer::kObjects) {
        // An icon's pixels are within the art's reach of its handle, which is in the object's box.
        const int reach = _art.reach() * z + 1;
        for (size_t i = 0; i < _level.objects.size(); ++i) {
            const LevelObject &o = _level.objects[i];
            const ObjectSpec *spec = findObjectSpec(o.type);
            int w = 0;
            int h = 0;
            objectSize(o, w, h);
            const int sx = ox + o.x * ts;
            const int sy = oy + o.y * ts;
            if (sx + w * ts + reach < 0 || sx - reach >= m.w || sy + h * ts + reach < 0 || sy - reach >= m.h)
                continue;
            int px = 0;
            int py = 0;
            const std::string icon = spec ? objectIcon(o, *spec, px, py) : std::string();
            const bool flip = spec && findPropSpec(*spec, "dir") && objectProp(o, "dir") == "left";
            if (!icon.empty() && drawSprite(m, _art, icon, ox + px * z, oy + py * z, flip, z)) {
                if (!objectAtSkill(o, kNormal))
                    canvas::text(m, sx + 1, sy + 1, "H", kRed);
                else if (!objectAtSkill(o, kEasy))
                    canvas::text(m, sx + 1, sy + 1, "N", kYellow);
            } else {
                const Color c = areaColour(o);
                canvas::shade(m, sx, sy, w * ts, h * ts, c, 90);
                canvas::frame(m, sx, sy, w * ts, h * ts, c);
                const std::string label = o.type == "arrow" ? arrowGlyph(objectProp(o, "dir"))
                                          : spec            ? spec->label
                                                            : o.type;
                canvas::shadowText(m, sx + 2, sy + 2, clip(label, w * ts - 2), kWhite);
            }
            if (_layer == Layer::kObjects && isChosen(int(i)))
                canvas::frame(m, sx - 1, sy - 1, w * ts + 2, h * ts + 2, kYellow);
        }
        // What the chosen objects are linked to.
        for (const int chosen : _chosen) {
            const LevelObject &o = _level.objects[size_t(chosen)];
            const ObjectSpec *spec = findObjectSpec(o.type);
            int w = 0;
            int h = 0;
            objectSize(o, w, h);
            for (const PropSpec &prop : spec ? spec->props : std::vector<PropSpec>{}) {
                if (prop.kind != PropKind::kLink || o.prop(prop.key).empty())
                    continue;
                for (const LevelObject &t : _level.objects) {
                    if (t.prop("id") != o.prop(prop.key))
                        continue;
                    int tw = 0;
                    int th = 0;
                    objectSize(t, tw, th);
                    canvas::line(m, ox + o.x * ts + w * ts / 2, oy + o.y * ts + h * ts / 2, ox + t.x * ts + tw * ts / 2,
                                 oy + t.y * ts + th * ts / 2, kYellow);
                }
            }
        }
    }

    // The region: shaded, its edge yellow between black lines to show on any tiles, and the objects that go with it.
    if (_region) {
        const Region &r = *_region;
        canvas::shade(m, ox + r.x * ts, oy + r.y * ts, r.w * ts, r.h * ts, kYellow, 48);
        for (const int i : regionObjects()) {
            const LevelObject &o = _level.objects[size_t(i)];
            int w = 0;
            int h = 0;
            objectSize(o, w, h);
            canvas::frame(m, ox + o.x * ts, oy + o.y * ts, w * ts, h * ts, kYellow);
        }
        canvas::frame(m, ox + r.x * ts - 2, oy + r.y * ts - 2, r.w * ts + 4, r.h * ts + 4, kBlack);
        canvas::frame(m, ox + r.x * ts - 1, oy + r.y * ts - 1, r.w * ts + 2, r.h * ts + 2, kYellow);
        canvas::frame(m, ox + r.x * ts, oy + r.y * ts, r.w * ts, r.h * ts, kBlack);
    }

    // Where a click would go.
    int tx = 0;
    int ty = 0;
    if (toTile(_mouseX, _mouseY, tx, ty)) {
        const bool rect = _layer != Layer::kObjects && (_tool == Tool::kRect || _tool == Tool::kPick);
        if ((_leftDown || _rightDown) && (_marking || rect)) {
            const int left = std::min(tx, _dragX);
            const int top = std::min(ty, _dragY);
            canvas::frame(m, ox + left * ts, oy + top * ts, (std::abs(tx - _dragX) + 1) * ts,
                          (std::abs(ty - _dragY) + 1) * ts, _tool == Tool::kRect && !_marking ? kWhite : kYellow);
        } else if (_layer != Layer::kObjects && _tool == Tool::kDraw) {
            canvas::frame(m, ox + tx * ts, oy + ty * ts, _brushW * ts, _brushH * ts, kWhite);
        } else {
            canvas::frame(m, ox + tx * ts, oy + ty * ts, ts, ts, kWhite);
        }
    }
    for (int y = 0; y < kMapH; ++y)
        std::copy_n(m.row(y), size_t(kMapW) * 4, _screen.row(kMapTop + y));
}

void Editor::drawPanel() {
    const int x = kPanelX;
    const int y = kMapTop;
    const int w = kPanelW;
    const int h = kMapH;
    canvas::fill(_screen, x, y, w, h, kPanelColour);
    switch (_panel) {
    case Panel::kPalette:
        if (_layer == Layer::kObjects) {
            const int below = drawObjectTypes(x + 4, y + 4, w - 8);
            drawObjectProps(x + 4, below + 6, w - 8);
        } else {
            drawPalette();
            drawTileInfo(x + 4, kPaletteY + kPaletteRows * kCell + 6, w - 8);
            if (_tool == Tool::kSelect)
                drawRegionPanel(x + 4, y + h - 9 * kRowH, w - 8);
        }
        break;
    case Panel::kLevel:
        drawLevelProps(x + 4, y + 4, w - 8);
        break;
    case Panel::kGame:
        drawGameProps(x + 4, y + 4, w - 8);
        break;
    case Panel::kOpen:
        drawOpen(x + 4, y + 4, w - 8, h - 8);
        break;
    case Panel::kCheck:
        drawCheck(x + 4, y + 4, w - 8, h - 8);
        break;
    }
}

void Editor::drawPalette() {
    const TileSet &tiles = _art.tiles();
    for (int r = 0; r < kPaletteRows; ++r)
        for (int c = 0; c < kPaletteColumns; ++c) {
            const int t = (r + _paletteTop) * kPaletteColumns + c;
            if (t >= tiles.count())
                continue;
            const int px = kPaletteX + c * kCell;
            const int py = kPaletteY + r * kCell;
            canvas::fill(_screen, px, py, kTileSize, kTileSize, kBlack);
            drawTile(_screen, tiles, uint16_t(t), px, py);
            const bool inBrush = std::find(_brush.begin(), _brush.end(), uint16_t(t)) != _brush.end();
            if (_paletteFrom >= 0) {
                const int c0 = std::min(_paletteFrom % kPaletteColumns, _paletteTo % kPaletteColumns);
                const int c1 = std::max(_paletteFrom % kPaletteColumns, _paletteTo % kPaletteColumns);
                const int r0 = std::min(_paletteFrom / kPaletteColumns, _paletteTo / kPaletteColumns);
                const int r1 = std::max(_paletteFrom / kPaletteColumns, _paletteTo / kPaletteColumns);
                const int tr = t / kPaletteColumns;
                if (c >= c0 && c <= c1 && tr >= r0 && tr <= r1)
                    canvas::frame(_screen, px - 1, py - 1, kTileSize + 2, kTileSize + 2, kYellow);
            } else if (inBrush) {
                canvas::frame(_screen, px - 1, py - 1, kTileSize + 2, kTileSize + 2, kYellow);
            } else if (t == _tileShown) {
                canvas::frame(_screen, px - 1, py - 1, kTileSize + 2, kTileSize + 2, kLabelColour);
            }
        }
    if (paletteRows() > kPaletteRows) {
        const int barH = kPaletteRows * kCell;
        const int thumb = std::max(6, barH * kPaletteRows / paletteRows());
        const int top = (barH - thumb) * _paletteTop / std::max(1, paletteRows() - 1);
        canvas::fill(_screen, kPaletteX + kPaletteColumns * kCell + 1, kPaletteY + top, 3, thumb, kLabelColour);
    }
}

void Editor::drawTileInfo(int x, int y, int w) {
    TileSet &tiles = _art.tiles();
    const int t = std::clamp(_tileShown, 0, tiles.count() - 1);
    canvas::text(_screen, x, y, text::format("Tile %d", t), kYellow);
    if (!_art.ownTiles())
        canvas::text(_screen, x + 54, y, "(the engine's)", kLabelColour);
    y += kRowH + 2;
    if (t == 0) {
        canvas::text(_screen, x, y, "Tile 0 is always empty.", kLabelColour);
        return;
    }
    TileInfo &info = tiles.info[size_t(t)];
    const auto changing = [this] { edit(Part::kTiles); };
    canvas::text(_screen, x + 2, y + 3, "Solid", kLabelColour);
    const struct {
        const char *label;
        uint8_t bit;
    } sides[] = {{"Top", side::kTop}, {"Bot", side::kBottom}, {"Lft", side::kLeft}, {"Rgt", side::kRight}};
    int bx = x + 40;
    for (const auto &s : sides) {
        button(bx, y, 30, s.label, (info.solid & s.bit) != 0, [&info, bit = s.bit, changing] {
            changing();
            info.solid ^= bit;
        });
        bx += 32;
    }
    y += kRowH + 6;
    const auto cycle = [](int value, int count, int by) { return (value + by + count) % count; };
    y = row(
        x, y, w, "Slope", slopeName(info.slope),
        [&info, cycle, changing] {
            changing();
            info.slope = Slope(cycle(int(info.slope), 7, 1));
        },
        [&info, cycle, changing] {
            changing();
            info.slope = Slope(cycle(int(info.slope), 7, -1));
        });
    y = row(
        x, y, w, "Kind", tileKindName(info.kind),
        [&info, cycle, changing] {
            changing();
            info.kind = TileKind(cycle(int(info.kind), kTileKinds, 1));
        },
        [&info, cycle, changing] {
            changing();
            info.kind = TileKind(cycle(int(info.kind), kTileKinds, -1));
        });
    y = row(x, y, w, "In Front", info.front ? "Yes" : "No", [&info, changing] {
        changing();
        info.front = !info.front;
    });
    // What's typed is taken after this frame: by the tile's number, not its settings' place in memory.
    y = row(x, y, w, "Turns Into", info.animNext < 0 ? "None" : std::to_string(info.animNext), [this, &info, t] {
        typeInto("Tile it turns into (empty for none)", info.animNext < 0 ? "" : std::to_string(info.animNext),
                 [this, t](const std::string &text) {
                     int n = -1;
                     if (!text.empty() && !parseNumber(text, n, 0, _art.tiles().count() - 1)) {
                         message("That isn't one of the tiles");
                         return;
                     }
                     edit(Part::kTiles);
                     // An animation has a time, as tiles.ini needs; no animation has none.
                     TileInfo &set = _art.tiles().info[size_t(t)];
                     set.animNext = n;
                     if (n < 0)
                         set.animTicks = 0;
                     else if (set.animTicks <= 0)
                         set.animTicks = kAnimTicks;
                 });
    });
    y = row(x, y, w, "After Ticks", std::to_string(info.animTicks), [this, &info, t] {
        if (info.animNext < 0) {
            message("Set the tile it turns into first");
            return;
        }
        typeInto("Ticks (60 a second) before it turns", std::to_string(info.animTicks),
                 [this, t](const std::string &text) {
                     int n = 0;
                     if (!parseNumber(text, n, 1, kMaxAnimTicks)) {
                         message(text::format("A number from 1 to %d", kMaxAnimTicks));
                         return;
                     }
                     edit(Part::kTiles);
                     _art.tiles().info[size_t(t)].animTicks = n;
                 });
    });
    y += 4;
    canvas::text(_screen, x, y, "Right-click a tile to see it", kLabelColour);
    canvas::text(_screen, x, y + kRowH, "without drawing with it.", kLabelColour);
}

int Editor::drawObjectTypes(int x, int y, int w) {
    canvas::text(_screen, x, y, "Objects to Place", kYellow);
    y += kRowH + 2;
    const bool map = _level.kind == LevelKind::kMap;
    int n = 0;
    std::string placingLabel;
    std::string placingHelp;
    for (const ObjectSpec &spec : objectSpecs()) {
        if ((spec.where == Where::kLevel && map) || (spec.where == Where::kMap && !map))
            continue;
        const int cx = x + (n % kTypeColumns) * kTypeW;
        const int cy = y + (n / kTypeColumns) * kTypeH;
        ++n;
        const bool on = _placing == spec.type;
        canvas::fill(_screen, cx, cy, kTypeW - 1, kTypeH - 1, on ? kButtonOn : kButtonColour);
        if (!spec.icon[0] || !drawSprite(_screen, _art, spec.icon, cx + kTypeW / 2, cy + kTypeH - 3)) {
            const std::string glyph = std::string(spec.label).substr(0, 2);
            canvas::text(_screen, cx + 3, cy + 8, glyph, kTextColour);
        }
        if (on) {
            placingLabel = spec.label;
            placingHelp = spec.help;
        }
        _buttons.push_back({cx,
                            cy,
                            kTypeW - 1,
                            kTypeH - 1,
                            [this, type = std::string(spec.type), help = spec.help] {
                                _placing = type;
                                _picking = false;
                                message(help);
                            },
                            {}});
    }
    y += ((n + kTypeColumns - 1) / kTypeColumns) * kTypeH + 2;
    canvas::text(_screen, x, y, "Placing: " + placingLabel, kTextColour);
    (void)w;
    return y + kRowH;
}

void Editor::drawObjectProps(int x, int y, int w) {
    if (_chosen.size() > 1) {
        drawChosenProps(x, y, w);
        return;
    }
    if (_chosen.empty()) {
        for (const std::string &line :
             wrapText("Click the level to place the object chosen above, or an object to choose it; drag to move it. "
                      "Shift and drag sizes an area. Right-click deletes. Shift+click chooses more, Shift and a drag "
                      "from no object boxes them.",
                      w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
        return;
    }
    const int index = _chosen.front();
    const LevelObject &o = _level.objects[size_t(index)];
    const ObjectSpec *spec = findObjectSpec(o.type);
    canvas::text(_screen, x, y, clip(spec ? spec->label : o.type, w - 70), kYellow);
    canvas::text(_screen, x + w - 60, y, text::format("%d, %d", o.x, o.y), kLabelColour);
    y += kRowH + 2;
    if (!spec) {
        canvas::text(_screen, x, y, "The engine doesn't know this type.", kRed);
        return;
    }
    if (spec->area)
        y = row(x, y, w, "Size", text::format("%d x %d", o.w, o.h), [this, index, o] {
            typeInto("Size in tiles, as W x H", text::format("%dx%d", o.w, o.h), [this, index](const std::string &t) {
                const std::vector<std::string> parts = text::split(t, 'x');
                int nw = 0;
                int nh = 0;
                if (parts.size() != 2 || !parseNumber(text::trim(parts[0]), nw, 1, kMaxLevelSize) ||
                    !parseNumber(text::trim(parts[1]), nh, 1, kMaxLevelSize)) {
                    message("A size is two numbers, as 4x2");
                    return;
                }
                setArea(index, nw, nh);
            });
        });
    for (const PropSpec &prop : spec->props) {
        const std::string key = prop.key;
        const std::string value = objectProp(o, key);
        std::string shown = value;
        if ((prop.kind == PropKind::kLink || prop.optional) && value.empty())
            shown = "None";
        else if (value.empty())
            shown = "-";
        std::function<void()> left;
        std::function<void()> right;
        switch (prop.kind) {
        case PropKind::kNumber:
            left = [this, index, key, value, min = prop.min, max = prop.max, label = std::string(prop.label)] {
                typeInto(label + text::format(" (%d to %d)", min, max), value,
                         [this, index, key, min, max](const std::string &t) {
                             int n = 0;
                             if (!parseNumber(t, n, min, max)) {
                                 message(text::format("A number from %d to %d", min, max));
                                 return;
                             }
                             setProp(index, key, std::to_string(n));
                         });
            };
            break;
        case PropKind::kText:
            left = [this, index, key, value, label = std::string(prop.label)] {
                typeInto(label, value, [this, index, key](const std::string &t) { setProp(index, key, t); });
            };
            break;
        case PropKind::kChoice:
        case PropKind::kLevel: {
            std::vector<std::string> choices;
            if (prop.kind == PropKind::kChoice)
                choices.assign(prop.choices.begin(), prop.choices.end());
            else
                choices = levelFiles();
            if (prop.optional)
                choices.insert(choices.begin(), "");
            if (choices.empty())
                break;
            const auto at = std::find(choices.begin(), choices.end(), value);
            const int i = at == choices.end() ? -1 : int(at - choices.begin());
            const int count = int(choices.size());
            left = [this, index, key, choices, i, count] { setProp(index, key, choices[size_t((i + 1) % count)]); };
            right = [this, index, key, choices, i, count] {
                setProp(index, key, choices[size_t((i - 1 + 2 * count) % count)]);
            };
            break;
        }
        case PropKind::kLink:
            left = [this, key] {
                _picking = true;
                _pickingKey = key;
                message("Click the object to link to; Esc to stop");
            };
            right = [this, index, key] { setProp(index, key, ""); };
            break;
        }
        y = row(x, y, w, prop.label, shown, left, right);
    }
    y += 4;
    button(x, y, 60, "Delete", false, [this, index] { deleteObject(index); });
    y += kRowH + 8;
    for (const std::string &line : wrapText(spec->help, w / font::kAdvance)) {
        canvas::text(_screen, x, y, line, kLabelColour);
        y += kRowH;
    }
}

void Editor::drawChosenProps(int x, int y, int w) {
    canvas::text(_screen, x, y, text::format("%d Objects", int(_chosen.size())), kYellow);
    y += kRowH + 2;
    const std::vector<const PropSpec *> shared = sharedProps();
    if (shared.empty()) {
        canvas::text(_screen, x, y, "No property they all take.", kLabelColour);
        y += kRowH;
    }
    for (const PropSpec *prop : shared) {
        const std::string key = prop->key;
        // The value they all have, or none when they differ.
        std::string value = objectProp(_level.objects[size_t(_chosen.front())], key);
        const bool mixed = std::any_of(_chosen.begin(), _chosen.end(),
                                       [&](int i) { return objectProp(_level.objects[size_t(i)], key) != value; });
        if (mixed)
            value.clear();
        std::string shown = mixed ? "Mixed" : value;
        if (!mixed && (prop->kind == PropKind::kLink || prop->optional) && value.empty())
            shown = "None";
        else if (!mixed && value.empty())
            shown = "-";
        std::function<void()> left;
        std::function<void()> right;
        switch (prop->kind) {
        case PropKind::kNumber:
            left = [this, key, value, min = prop->min, max = prop->max, label = std::string(prop->label)] {
                typeInto(label + text::format(" (%d to %d)", min, max), value,
                         [this, key, min, max](const std::string &t) {
                             int n = 0;
                             if (!parseNumber(t, n, min, max)) {
                                 message(text::format("A number from %d to %d", min, max));
                                 return;
                             }
                             setChosenProp(key, std::to_string(n));
                         });
            };
            break;
        case PropKind::kText:
            left = [this, key, value, label = std::string(prop->label)] {
                typeInto(label, value, [this, key](const std::string &t) { setChosenProp(key, t); });
            };
            break;
        case PropKind::kChoice:
        case PropKind::kLevel: {
            std::vector<std::string> choices;
            if (prop->kind == PropKind::kChoice)
                choices.assign(prop->choices.begin(), prop->choices.end());
            else
                choices = levelFiles();
            if (prop->optional)
                choices.insert(choices.begin(), "");
            if (choices.empty())
                break;
            const auto at = mixed ? choices.end() : std::find(choices.begin(), choices.end(), value);
            const int i = at == choices.end() ? -1 : int(at - choices.begin());
            const int count = int(choices.size());
            // Mixed, the first click gives them all the first choice, or the right button the last.
            left = [this, key, choices, i, count] { setChosenProp(key, choices[size_t((i + 1) % count)]); };
            right = [this, key, choices, i, count] {
                setChosenProp(key, choices[size_t(i < 0 ? count - 1 : (i - 1 + count) % count)]);
            };
            break;
        }
        case PropKind::kLink:
            left = [this, key] {
                _picking = true;
                _pickingKey = key;
                message("Click the object to link them all to; Esc to stop");
            };
            right = [this, key] { setChosenProp(key, ""); };
            break;
        }
        y = row(x, y, w, prop->label, shown, left, right);
    }
    y += 4;
    button(x, y, 40, "Copy", false, [this] { copy(); });
    button(x + 44, y, 40, "Cut", false, [this] { cut(); });
    button(x + 88, y, 50, "Delete", false, [this] { deleteSelection(); });
    y += kRowH + 8;
    for (const std::string &line : wrapText("Set here, a property is set on all of them. A drag moves them together; "
                                            "Shift+click takes one out.",
                                            w / font::kAdvance)) {
        canvas::text(_screen, x, y, line, kLabelColour);
        y += kRowH;
    }
}

void Editor::drawRegionPanel(int x, int y, int w) {
    canvas::text(_screen, x, y, "Region", kYellow);
    y += kRowH + 2;
    if (_region) {
        canvas::text(_screen, x, y,
                     text::format("%d x %d tiles at %d, %d", _region->w, _region->h, _region->x, _region->y),
                     kTextColour);
        const size_t objects = regionObjects().size();
        canvas::text(_screen, x, y + kRowH,
                     std::to_string(objects) + (objects == 1 ? " object goes with it" : " objects go with it"),
                     kTextColour);
    } else {
        canvas::text(_screen, x, y, "Drag over the level to mark one", kLabelColour);
    }
    y += 2 * kRowH + 2;
    button(x, y, 40, "Copy", false, [this] { copy(); });
    button(x + 43, y, 40, "Cut", false, [this] { cut(); });
    button(x + 86, y, 40, "Paste", false, [this] { pasteHere(); });
    button(x + 129, y, 43, "Delete", false, [this] { deleteSelection(); });
    y += kRowH + 9;
    for (const std::string &line :
         wrapText("Clipboard: " + (_clip.width > 0 ? clipText() : std::string("empty")), w / font::kAdvance)) {
        canvas::text(_screen, x, y, line, kLabelColour);
        y += kRowH;
    }
}

void Editor::drawLevelProps(int x, int y, int w) {
    canvas::text(_screen, x, y, "This Level", kYellow);
    y += kRowH + 2;
    y = row(x, y, w, "File", _file, {});
    y = row(x, y, w, "Name", _level.name, [this] {
        typeInto("The level's name", _level.name, [this](const std::string &t) {
            if (t.empty() || t == _level.name)
                return;
            edit();
            _level.name = t;
        });
    });
    y = row(x, y, w, "Kind", _level.kind == LevelKind::kMap ? "World Map" : "Level", [this] {
        edit();
        _level.kind = _level.kind == LevelKind::kMap ? LevelKind::kLevel : LevelKind::kMap;
        message("Check shows the objects that don't belong in it now");
    });
    const auto number = [this](const std::string &label, int value, int min, int max,
                               const std::function<void(int)> &set) {
        typeInto(label + text::format(" (%d to %d)", min, max), std::to_string(value),
                 [this, min, max, set](const std::string &t) {
                     int n = 0;
                     if (!parseNumber(t, n, min, max)) {
                         message(text::format("A number from %d to %d", min, max));
                         return;
                     }
                     set(n);
                 });
    };
    y = row(x, y, w, "Width", std::to_string(_level.width), [this, number] {
        number("Width in tiles, at the right", _level.width, 1, kMaxLevelSize,
               [this](int n) { resizeLevel(n, _level.height, 0, 0); });
    });
    y = row(x, y, w, "Height", std::to_string(_level.height), [this, number] {
        number("Height in tiles, at the top", _level.height, 1, kMaxLevelSize,
               [this](int n) { resizeLevel(_level.width, n, 0, n - _level.height); });
    });
    // A row or column more or fewer at each side.
    const struct {
        const char *label;
        int dw;
        int dh;
        int dx;
        int dy;
    } edges[] = {{"+Left", 1, 0, 1, 0}, {"-Left", -1, 0, -1, 0}, {"+Right", 1, 0, 0, 0}, {"-Right", -1, 0, 0, 0},
                 {"+Top", 0, 1, 0, 1},  {"-Top", 0, -1, 0, -1},  {"+Bot", 0, 1, 0, 0},   {"-Bot", 0, -1, 0, 0}};
    for (size_t i = 0; i < 8; ++i) {
        const auto &e = edges[i];
        button(x + int(i % 4) * 43, y + int(i / 4) * 16, 41, e.label, false, [this, e] {
            if (_level.width + e.dw >= 1 && _level.height + e.dh >= 1)
                resizeLevel(_level.width + e.dw, _level.height + e.dh, e.dx, e.dy);
        });
    }
    y += 36;
    const auto files = [](std::vector<std::string> list) {
        list.insert(list.begin(), "");
        return list;
    };
    const auto cycler = [this](const std::vector<std::string> &choices, const std::string &value,
                               const std::function<void(const std::string &)> &set, int by) {
        const auto at = std::find(choices.begin(), choices.end(), value);
        const int count = int(choices.size());
        const int i = at == choices.end() ? 0 : int(at - choices.begin());
        set(choices[size_t(((i + by) % count + count) % count)]);
    };
    const auto setter = [this](std::string Level::*field) {
        return [this, field](const std::string &v) {
            if (_level.*field == v)
                return;
            edit();
            _level.*field = v;
        };
    };
    const std::vector<std::string> music = files(gameFiles(kMusicFolder, ".mid"));
    y = row(
        x, y, w, "Music", _level.music.empty() ? "None" : _level.music,
        [=, this] { cycler(music, _level.music, setter(&Level::music), 1); },
        [=, this] { cycler(music, _level.music, setter(&Level::music), -1); });
    y = row(x, y, w, "Sky", formatColor(_level.sky), [this] {
        typeInto("The sky's colour, as #rrggbb", formatColor(_level.sky), [this](const std::string &t) {
            Color c;
            if (!parseColor(t, c)) {
                message("A colour is # and six hex digits, as #55aaff");
                return;
            }
            edit();
            _level.sky = c;
        });
    });
    const std::vector<std::string> pictures = files(gameFiles("", ".png"));
    // The layer the panel shows: a picture chosen with none adds the first, None takes the one shown away.
    const int layers = int(_level.backdrops.size());
    const int layer = std::clamp(_backdrop, 0, std::max(0, layers - 1));
    const std::string shown = layers > 0 ? _level.backdrops[size_t(layer)].file : "";
    const auto setPicture = [this, layer](const std::string &file) {
        if (_level.backdrops.empty() && file.empty())
            return;
        edit();
        if (_level.backdrops.empty())
            _level.backdrops.push_back({file});
        else if (file.empty())
            _level.backdrops.erase(_level.backdrops.begin() + layer);
        else
            _level.backdrops[size_t(layer)].file = file;
        _backdrop = std::clamp(layer, 0, std::max(0, int(_level.backdrops.size()) - 1));
    };
    y = row(
        x, y, w, "Backdrop", shown.empty() ? "None" : shown, [=, this] { cycler(pictures, shown, setPicture, 1); },
        [=, this] { cycler(pictures, shown, setPicture, -1); });
    const std::vector<std::string> levels = files(levelFiles());
    y = row(
        x, y, w, "Next Level", _level.next.empty() ? "None" : _level.next,
        [=, this] { cycler(levels, _level.next, setter(&Level::next), 1); },
        [=, this] { cycler(levels, _level.next, setter(&Level::next), -1); });
    y = row(x, y, w, "Wins Game", _level.final ? "Yes" : "No", [this] {
        edit();
        _level.final = !_level.final;
    });
    // A map has no end to tally.
    if (_level.kind == LevelKind::kLevel)
        y = row(x, y, w, "Par", _level.par > 0 ? std::to_string(_level.par) + " s" : "None", [this, number] {
            number("Seconds for a time bonus (0: none)", _level.par, 0, kMaxPar, [this](int n) {
                if (n == _level.par)
                    return;
                edit();
                _level.par = n;
            });
        });
    if (layers > 0)
        y = drawBackdropProps(x, y + 4, w, layer);
    y = row(x, y, w, "Objects", std::to_string(_level.objects.size()), {});
    y += 6;
    const char *skills[] = {"Easy", "Normal", "Hard"};
    y = row(
        x, y, w, "Try At", skills[_testSkill], [this] { _testSkill = (_testSkill + 1) % 3; },
        [this] { _testSkill = (_testSkill + 2) % 3; });
    y += 6;
    for (const std::string &line : wrapText("Click a value to change it; right-click goes back through a list. "
                                            "Play (F5) tries the level; Shift+F5 from the mouse.",
                                            w / font::kAdvance)) {
        canvas::text(_screen, x, y, line, kLabelColour);
        y += kRowH;
    }
}

int Editor::drawBackdropProps(int x, int y, int w, int layer) {
    const int layers = int(_level.backdrops.size());
    const char *const ends[] = {"", " (farthest)", " (nearest)"};
    const int end = layers < 2 ? 0 : layer == 0 ? 1 : layer == layers - 1 ? 2 : 0;
    y = row(
        x, y, w, "Layer", text::format("%d of %d%s", layer + 1, layers, ends[end]),
        [this, layer, layers] { _backdrop = (layer + 1) % layers; },
        [this, layer, layers] { _backdrop = (layer + layers - 1) % layers; });
    // A new layer is a copy of the one shown, in front of it; Farther and Nearer move it among the rest.
    const auto swap = [this, layer](int with) {
        if (with < 0 || with >= int(_level.backdrops.size()))
            return;
        edit();
        std::swap(_level.backdrops[size_t(layer)], _level.backdrops[size_t(with)]);
        _backdrop = with;
    };
    button(x, y, 41, "Add", false, [this, layer] {
        if (int(_level.backdrops.size()) >= kMaxBackdrops) {
            message(text::format("A level has at most %d backdrops", kMaxBackdrops));
            return;
        }
        edit();
        const Backdrop copy = _level.backdrops[size_t(layer)];
        _level.backdrops.insert(_level.backdrops.begin() + layer + 1, copy);
        _backdrop = layer + 1;
    });
    button(x + 43, y, 41, "Remove", false, [this, layer] {
        edit();
        _level.backdrops.erase(_level.backdrops.begin() + layer);
        _backdrop = std::max(0, layer - 1);
    });
    button(x + 86, y, 41, "Farther", false, [swap, layer] { swap(layer - 1); });
    button(x + 129, y, 41, "Nearer", false, [swap, layer] { swap(layer + 1); });
    y += 16;
    Backdrop &b = _level.backdrops[size_t(layer)];
    const auto number = [this, layer](const std::string &label, int Backdrop::*field, int min, int max) {
        return [this, label, layer, field, min, max] {
            typeInto(label + text::format(" (%d to %d)", min, max),
                     std::to_string(_level.backdrops[size_t(layer)].*field),
                     [this, layer, field, min, max](const std::string &t) {
                         int n = 0;
                         if (!parseNumber(t, n, min, max)) {
                             message(text::format("A number from %d to %d", min, max));
                             return;
                         }
                         if (layer >= int(_level.backdrops.size()) || _level.backdrops[size_t(layer)].*field == n)
                             return;
                         edit();
                         _level.backdrops[size_t(layer)].*field = n;
                     });
        };
    };
    y = row(x, y, w, "Across", std::to_string(b.speed) + "% of tiles'",
            number("Its speed across, in percent of the tiles'", &Backdrop::speed, 0, kMaxBackdropSpeed));
    y = row(x, y, w, "Up and Down", std::to_string(b.vspeed) + "% of tiles'",
            number("Its speed up and down, in percent of the tiles'", &Backdrop::vspeed, 0, kMaxBackdropSpeed));
    y = row(x, y, w, "Anchored At", b.bottom ? "Level's Foot" : "Level's Top", [this, layer] {
        edit();
        _level.backdrops[size_t(layer)].bottom = !_level.backdrops[size_t(layer)].bottom;
    });
    y = row(x, y, w, "Moved Down", std::to_string(b.y) + " px",
            number("Pixels down from its anchor (up if less than 0)", &Backdrop::y, -kMaxBackdropY, kMaxBackdropY));
    const char *const repeats[] = {"Both Ways", "Across Only", "No"};
    const auto repeat = [this, layer](int by) {
        edit();
        Backdrop &d = _level.backdrops[size_t(layer)];
        d.repeat = BackdropRepeat((int(d.repeat) + by + 3) % 3);
    };
    y = row(x, y, w, "Repeats", repeats[int(b.repeat)], [repeat] { repeat(1); }, [repeat] { repeat(-1); });
    return y + 4;
}

void Editor::drawGameProps(int x, int y, int w) {
    canvas::text(_screen, x, y, "The Game (game.ini)", kYellow);
    y += kRowH + 2;
    const auto text = [this](const std::string &label, std::string Project::*field, bool needed) {
        return [this, label, field, needed] {
            typeInto(label, _project.*field, [this, field, needed](const std::string &t) {
                if ((needed && t.empty()) || t == _project.*field)
                    return;
                edit(Part::kGame);
                _project.*field = t;
            });
        };
    };
    const auto number = [this](const std::string &label, int *field, int min, int max) {
        return [this, label, field, min, max] {
            typeInto(label + text::format(" (%d to %d)", min, max), std::to_string(*field),
                     [this, field, min, max](const std::string &t) {
                         int n = 0;
                         if (!parseNumber(t, n, min, max)) {
                             message(text::format("A number from %d to %d", min, max));
                             return;
                         }
                         edit(Part::kGame);
                         *field = n;
                     });
        };
    };
    const auto cycle = [this](std::vector<std::string> choices, std::string *field, bool none) {
        if (none)
            choices.insert(choices.begin(), "");
        return [this, choices, field](int by) {
            if (choices.empty())
                return;
            const auto at = std::find(choices.begin(), choices.end(), *field);
            const int count = int(choices.size());
            const int i = at == choices.end() ? 0 : int(at - choices.begin());
            edit(Part::kGame);
            *field = choices[size_t(((i + by) % count + count) % count)];
        };
    };
    Project &p = _project;
    y = row(x, y, w, "Title", p.title, text("The game's title", &Project::title, true));
    y = row(x, y, w, "Author", p.author, text("Who made it", &Project::author, false));
    const auto start = cycle(levelFiles(), &p.start, false);
    y = row(x, y, w, "First Level", p.start, [start] { start(1); }, [start] { start(-1); });
    y = row(x, y, w, "Lives", std::to_string(p.lives), number("Lives at the start", &p.lives, 1, 99));
    y = row(x, y, w, "Extra Life", std::to_string(p.extraLife),
            number("A life every so many points (0: none)", &p.extraLife, 0, 100000000));
    y = row(x, y, w, "Drops a Life", std::to_string(p.dropsForLife),
            number("A life for so many drops (0: none)", &p.dropsForLife, 0, 10000));
    y = row(x, y, w, "Shots", std::to_string(p.ammo), number("Shots at the start", &p.ammo, 0, 99));
    y = row(x, y, w, "Goal Count", std::to_string(p.goalCount),
            number("Goal items that win the game (0: the levels do)", &p.goalCount, 0, 1000));
    y = row(x, y, w, "Goal Name", p.goalName, text("What the goal items are called", &Project::goalName, true));
    const std::vector<std::string> music = gameFiles(kMusicFolder, ".mid");
    const auto titleMusic = cycle(music, &p.titleMusic, true);
    y = row(
        x, y, w, "Title Music", p.titleMusic.empty() ? "None" : p.titleMusic, [titleMusic] { titleMusic(1); },
        [titleMusic] { titleMusic(-1); });
    const auto mapMusic = cycle(music, &p.mapMusic, true);
    y = row(
        x, y, w, "Map Music", p.mapMusic.empty() ? "None" : p.mapMusic, [mapMusic] { mapMusic(1); },
        [mapMusic] { mapMusic(-1); });
    y = row(x, y, w, "Editor Shown", p.editor ? "Yes" : "No", [this] {
        edit(Part::kGame);
        _project.editor = !_project.editor;
    });
    y += 4;
    // The rest a page at a time: there isn't room for all.
    const char *const pages[] = {"Player", "Tiles", "Easy", "Normal", "Hard", "Bonuses"};
    constexpr int kPages = 6;
    const int page = std::clamp(_gamePage, 0, kPages - 1);
    y = row(
        x, y, w, "Settings", pages[page], [this] { _gamePage = (_gamePage + 1) % kPages; },
        [this] { _gamePage = (_gamePage + kPages - 1) % kPages; });
    y += 2;
    if (page >= 2 && page <= 4) {
        SkillTuning &k = p.skills[size_t(page - 2)];
        const struct {
            const char *label;
            int *field;
            int min;
            int max;
            const char *unit;
        } skill[] = {{"Extra Lives", &k.extraLives, -98, 98, ""},
                     {"Extra Shots", &k.extraAmmo, -99, 99, ""},
                     {"Enemy Speed", &k.enemySpeed, 25, 400, "%"},
                     {"Shots to Stun", &k.extraShots, -49, 49, " more"},
                     {"Dart Interval", &k.dartInterval, 25, 400, "%"}};
        for (const auto &f : skill)
            y = row(x, y, w, f.label, std::to_string(*f.field) + f.unit, number(f.label, f.field, f.min, f.max));
    } else if (page == 5) {
        y = row(x, y, w, "Each Second", std::to_string(p.timeBonus),
                number("Points for each second under a level's par", &p.timeBonus, 0, 10000));
        y = row(x, y, w, "Each Secret", std::to_string(p.secretBonus),
                number("Points for each secret area found", &p.secretBonus, 0, 1000000));
        y = row(x, y, w, "Every Item", std::to_string(p.itemsBonus),
                number("Points for collecting every item in a level (0: none)", &p.itemsBonus, 0, 1000000));
    }
    if (page >= 2) {
        if (_projectDirty)
            canvas::text(_screen, x, y + 4, "Save (Ctrl+S) writes game.ini too.", kLabelColour);
        return;
    }
    Tuning &t = p.tuning;
    // Speeds, and gravity, in 16ths of a pixel a tick; the rest in ticks.
    struct TuningRow {
        const char *label;
        int *field;
        int min;
        int max;
        bool ticks;
    };
    const TuningRow player[] = {{"Walk", &t.walk, 1, 256, false},          {"In the Air", &t.air, 1, 256, false},
                                {"Jump", &t.jump, 1, 512, false},          {"Jump Held", &t.jumpHold, 0, 120, true},
                                {"Coyote Ticks", &t.coyote, 0, 60, true},  {"Jump Buffer", &t.jumpBuffer, 0, 60, true},
                                {"Gravity", &t.gravity, 1, 64, false},     {"Fastest Fall", &t.maxFall, 1, 256, false},
                                {"Pogo", &t.pogo, 1, 512, false},          {"Pogo High", &t.pogoHigh, 1, 512, false},
                                {"Pogo Held", &t.pogoHold, 0, 120, true},  {"Climb", &t.climb, 1, 256, false},
                                {"Slide", &t.slide, 1, 256, false},        {"Shot Speed", &t.shot, 1, 512, false},
                                {"Shot Ticks", &t.shotTicks, 1, 600, true}};
    const TuningRow tileRows[] = {
        {"Conveyor", &t.conveyor, 0, 256, false},         {"Spring", &t.spring, 1, 512, false},
        {"Swim Stroke", &t.swim, 1, 256, false},          {"Water Walk", &t.waterWalk, 1, 256, false},
        {"Water Gravity", &t.waterGravity, 0, 64, false}, {"Water Fall", &t.waterFall, 1, 256, false}};
    const auto rows = [&](const auto &list) {
        for (const TuningRow &f : list)
            y = row(x, y, w, f.label, std::to_string(*f.field) + (f.ticks ? " ticks" : "/16 px"),
                    number(f.label, f.field, f.min, f.max));
    };
    if (page == 1)
        rows(tileRows);
    else
        rows(player);
    if (_projectDirty)
        canvas::text(_screen, x, y + 4, "Save (Ctrl+S) writes game.ini too.", kLabelColour);
}

void Editor::drawOpen(int x, int y, int w, int h) {
    canvas::text(_screen, x, y, "The Game's Levels", kYellow);
    y += kRowH + 2;
    button(x, y, 54, "New Level", false, [this] {
        typeInto("File name of the new level", "", [this](const std::string &t) {
            if (!t.empty())
                askNew(t, LevelKind::kLevel);
        });
    });
    button(x + 58, y, 54, "New Map", false, [this] {
        typeInto("File name of the new world map", "", [this](const std::string &t) {
            if (!t.empty())
                askNew(t, LevelKind::kMap);
        });
    });
    button(x + 116, y, 56, "Save As", false, [this] {
        typeInto("Save this level as", "", [this](const std::string &t) {
            if (!t.empty())
                saveAs(t);
        });
    });
    y += kRowH + 8;
    // Those whose names the game can't use too, to say so when clicked.
    const std::vector<std::string> files = allFiles(kLevelsFolder, ".lvl");
    const int shown = (h - (y - kMapTop)) / kRowH;
    _panelPage = std::max(1, shown);
    _openTop = std::clamp(_openTop, 0, std::max(0, int(files.size()) - shown));
    for (int i = _openTop; i < int(files.size()) && i < _openTop + shown; ++i) {
        const std::string &file = files[size_t(i)];
        const bool here = file == _file;
        const std::string mark = !plainFileName(file) ? "(bad name)" : file == _project.start ? "first" : "";
        y = row(x, y, w, file, here ? "(open)" : mark, [this, file] { askOpen(file); });
    }
}

void Editor::drawCheck(int x, int y, int w, int h) {
    // The foot's line says where in the list the panel is, when it doesn't all fit.
    const int foot = y + h - kRowH;
    canvas::text(_screen, x, y, "Check", kYellow);
    button(x + w - 70, y - 2, 70, "Check Again", false, [this] { checkNow(); });
    y += kRowH + 6;
    if (_problems.empty()) {
        canvas::text(_screen, x, y, "No problems found.", kTextColour);
        return;
    }
    const int count = int(_problems.size());
    _checkTop = std::clamp(_checkTop, 0, count - 1);
    int i = _checkTop;
    for (; i < count; ++i) {
        const Problem &problem = _problems[size_t(i)];
        const bool elsewhere = !problem.level.empty() && problem.level != _file;
        const std::vector<std::string> lines = wrapText(elsewhere ? problem.line() : problem.text, w / font::kAdvance);
        // The first shown is drawn as far as it fits, however long.
        const int ph = std::min(int(lines.size()) * kRowH, foot - y);
        if (ph < int(lines.size()) * kRowH && i > _checkTop)
            break;
        // One with a place in a level, or in another level, goes there when clicked.
        if (problem.x >= 0 || elsewhere) {
            if (_mouseX >= x && _mouseY >= y && _mouseX < x + w && _mouseY < y + ph)
                canvas::fill(_screen, x - 2, y, w + 4, ph, kButtonColour);
            _buttons.push_back({x, y, w, ph, [this, problem] { goToProblem(problem); }, {}});
        }
        for (size_t n = 0; n < lines.size() && int(n + 1) * kRowH <= ph; ++n)
            canvas::text(_screen, x, y + int(n) * kRowH + 1, lines[n], kTextColour);
        y += ph + 3;
    }
    _panelPage = std::max(1, i - _checkTop);
    if (_checkTop > 0 || i < count) {
        const std::string shown = i - _checkTop > 1 ? text::format("%d-%d", _checkTop + 1, i) : std::to_string(i);
        canvas::text(_screen, x, foot + 1, text::format("%s of %d: PgUp, PgDn", shown.c_str(), count), kLabelColour);
    }
}

void Editor::drawHelp() {
    const std::vector<std::string> lines = {
        "Mouse: left draws or places, right erases or deletes,",
        "middle drags the view; the wheel scrolls (Shift: across,",
        "Ctrl: zoom). Drag across the palette for a brush of",
        "several tiles; Pick then drag takes one from the level.",
        "Select: drag a region, of both planes and its objects;",
        "drag inside it to move it. Objects: Shift+click chooses",
        "more, and Shift and a drag from no object boxes them.",
        "",
        "1 2 3 or Tab   Back, Front, Objects",
        "D B F P E S    Draw, Box, Fill, Pick, Erase, Select",
        "Arrows         Move the view (Shift: further)",
        "+ -            Zoom in and out",
        "G  O           Grid; show the objects or not",
        "Ctrl+Z, Ctrl+Y Undo, redo",
        "Ctrl+C X V     Copy, cut, paste at the mouse",
        "Ctrl+S         Save the level (and game.ini, tiles.ini)",
        "Ctrl+O         The game's levels",
        "Delete         Delete the region or the chosen objects",
        "F5             Try the level (Shift+F5: from the mouse)",
        "Esc            Back; then leave the editor",
        "",
        "The back plane is scenery; the front plane is what the",
        "player stands on, and its tiles' settings say how.",
    };
    const int w = 56 * font::kAdvance + 20;
    const int h = int(lines.size() + 2) * kRowH + 16;
    const int x = (kEditorW - w) / 2;
    const int y = (kEditorH - h) / 2;
    canvas::panel(_screen, x, y, w, h);
    canvas::text(_screen, x + 10, y + 8, "Level Editor Keys (any key or click closes)", kYellow);
    for (size_t i = 0; i < lines.size(); ++i)
        canvas::text(_screen, x + 10, y + 8 + int(i + 2) * kRowH, lines[i], kWhite);
}

void Editor::drawConfirm() {
    const int w = std::max(240, canvas::textWidth(_confirmText) + 24);
    const int h = 56;
    const int x = (kEditorW - w) / 2;
    const int y = (kEditorH - h) / 2;
    canvas::panel(_screen, x, y, w, h);
    canvas::text(_screen, x + (w - canvas::textWidth(_confirmText)) / 2, y + 10, _confirmText, kWhite);
    int bx = x + (w - int(_choices.size()) * 74 + 4) / 2;
    for (size_t i = 0; i < _choices.size(); ++i) {
        button(bx, y + 30, 70, _choices[i].first, false, [this, i] { choose(i); });
        bx += 74;
    }
}

void Editor::drawStatus() {
    const int y = kEditorH - kStatusH;
    canvas::fill(_screen, 0, y, kEditorW, kStatusH, kPanelColour);
    if (_field.active) {
        const std::string text = _field.label + ": " + _field.text + (_sys.getMillis() / 400 % 2 ? "_" : " ");
        canvas::text(_screen, 4, y + 2, clip(text, kEditorW - 8), kYellow);
        return;
    }
    std::string right = _file + (dirty() ? "*" : "");
    int tx = 0;
    int ty = 0;
    if (toTile(_mouseX, _mouseY, tx, ty) && _level.inside(tx, ty))
        right = text::format("%d, %d  tile %d  ", tx, ty, _level.tile(plane(), tx, ty)) + right;
    const int rw = canvas::textWidth(right);
    canvas::text(_screen, kEditorW - rw - 4, y + 2, right, kLabelColour);
    canvas::text(_screen, 4, y + 2, clip(_status, kEditorW - rw - 16), kTextColour);
}

void Editor::drawTest() {
    Surface &s = _testScreen;
    drawWorld(s, *_test, _art, _testCamera);
    drawScoreBox(s, *_test, _art);
    drawBossBar(s, *_test, _testCamera);
    if (!_testMessage.empty()) {
        const std::vector<std::string> lines = wrapText(_testMessage, 40);
        const int w = 40 * font::kAdvance + 20;
        const int h = int(lines.size()) * font::kLineHeight + 16;
        const int x = (s.w - w) / 2;
        const int y = (s.h - h) / 2;
        canvas::panel(s, x, y, w, h);
        for (size_t i = 0; i < lines.size(); ++i)
            canvas::text(s, x + 10, y + 8 + int(i) * font::kLineHeight, lines[i], kWhite);
    }
    // As wide as the editor's window, in its shape: twice the size each way at 320 x 200, black above and below a
    // wider one.
    const int shownH = std::min(kEditorH, s.h * kEditorW / s.w);
    const int top = (kEditorH - shownH) / 2;
    canvas::fill(_screen, 0, 0, kEditorW, kEditorH, {0, 0, 0});
    for (int y = 0; y < shownH; ++y) {
        const uint32_t *from = reinterpret_cast<const uint32_t *>(s.row(y * s.w / kEditorW));
        uint32_t *to = reinterpret_cast<uint32_t *>(_screen.row(top + y));
        for (int x = 0; x < kEditorW; ++x)
            to[x] = from[x * s.w / kEditorW];
    }
    canvas::shadowText(_screen, 4, kEditorH - 12, "Trying the level: Esc goes back to the editor", kWhite);
}

} // namespace reluva::platformer
