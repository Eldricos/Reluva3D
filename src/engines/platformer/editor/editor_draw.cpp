// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's screen: its toolbar, the level, the panel at the right and
// the status line; and what the mouse can click on each, set up as they're drawn.

#include "common/text.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "graphics/font.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <set>
#include <vector>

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
const Color kSelectColour = {48, 80, 160}; // behind text selected

// A rule's neighbours as a 3 x 3 grid, row by row, its place in the middle (0).
constexpr uint8_t kRuleCells[9] = {
    neighbour::kUpLeft, neighbour::kUp,       neighbour::kUpRight, neighbour::kLeft,     0,
    neighbour::kRight,  neighbour::kDownLeft, neighbour::kDown,    neighbour::kDownRight};

// Where a neighbour:: bit is in a TileRule's asks.
int bitIndex(uint8_t bit) {
    int i = 0;
    while (i < 7 && (bit >> i) != 1)
        ++i;
    return i;
}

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
std::string objectIcon(const LevelObject &o, const ObjectSpec &spec, const Project &project, const Art &art, int &px,
                       int &py) {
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
    else if (o.type == "ability")
        icon = "item.ability." + objectProp(o, "ability");
    else if (o.type == "holder")
        icon = "holder." + objectProp(o, "color");
    else if (o.type == "wanderer" && !objectProp(o, "level").empty())
        icon = "wanderer.level0";
    else if (o.type == "shooter" && (objectProp(o, "dir") == "up" || objectProp(o, "dir") == "down"))
        icon = "shooter." + objectProp(o, "dir");
    else if (const int kind = enemyTypeIndex(project, objectProp(o, "kind")); o.type == "enemy" && kind >= 0)
        icon = enemyIcon(project.enemies[size_t(kind)], art);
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
    if (o.type == "flood")
        return objectProp(o, "liquid") == "lava" ? Color{255, 85, 0} : Color{85, 85, 255};
    if (o.type == "crusher")
        return {120, 120, 140};
    if (o.type == "trigger")
        return {85, 255, 85};
    if (o.type == "scroll")
        return {85, 255, 255};
    if (o.type == "rope")
        return {170, 85, 0};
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
    _art.setEnemyTypes(_project.enemies);
    canvas::fill(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    if (_panel == Panel::kPixels)
        drawPixels();
    else if (_panel == Panel::kTexts)
        drawTexts();
    else
        drawMap();
    drawToolbar();
    drawPanel();
    drawStatus();
    if (_help || !_choices.empty() || (_field.active && _field.box))
        _buttons.clear(); // only the box over the rest can be clicked
    if (_help)
        drawHelp();
    else if (!_choices.empty())
        drawConfirm();
    else if (_field.active && _field.box)
        drawTextBox();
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
            closePixels();
            if (_layer == Layer::kObjects)
                setLayer(Layer::kFront);
            setTool(tool);
        });
    x += 4;
    add("View", _panel == Panel::kView, [this] { showPanel(Panel::kView); });
    add("Undo", false, [this] { _panel == Panel::kPixels ? undoPixels() : undo(); });
    add("Redo", false, [this] { _panel == Panel::kPixels ? redoPixels() : redo(); });
    x += 4;
    add("Level", _panel == Panel::kLevel, [this] { showPanel(Panel::kLevel); });
    add("Game", _panel == Panel::kGame, [this] { showPanel(Panel::kGame); });
    add("Open", _panel == Panel::kOpen, [this] { showPanel(Panel::kOpen); });
    add("Check", _panel == Panel::kCheck, [this] { showPanel(Panel::kCheck); });
    add("Save", false, [this] { save(); });
    add("Play", false, [this] { playtest(false); });
    add("Help", _help, [this] { _help = true; });
    add("Art", _panel == Panel::kArt, [this] { showPanel(Panel::kArt); });
}

void Editor::drawMap() {
    Surface &m = _mapSurface;
    const TileSet &tiles = _art.tiles();
    // Zoomed in, tiles and sprites are drawn `z` times the size; zoomed out, `shrink` times smaller.
    const int z = zoomIn();
    const int shrink = zoomOut();
    const int ts = toScreen(kTileSize);
    const int ox = toScreen(-_viewX);
    const int oy = toScreen(-_viewY);
    const uint64_t ticks = _sys.getMillis() * kTicksPerSecond / 1000;
    canvas::fill(m, 0, 0, m.w, m.h, kBackground);
    canvas::fill(m, ox, oy, _level.width * ts, _level.height * ts, _level.sky);
    if (_backdropShown && !_level.backdrops.empty())
        drawBackdrop(ox, oy, ts);
    // The weather as play draws it on this tick, over the level's pixels in the view, scaled as the tiles are.
    const bool effects = _effectsShown && (_level.effects.weather != Weather::kNone || _level.effects.dark > 0);
    const auto weather = [&] {
        drawWeather(m, _level.effects.weather,
                    weatherIn(_level.effects, levelSeed(_file), ticks, _viewX, _viewY, viewW(), viewH(), Effects::kOn),
                    0, 0, z, shrink);
    };
    if (effects && _level.effects.behind)
        weather();
    const int x0 = std::max(0, _viewX / kTileSize - 1);
    const int y0 = std::max(0, _viewY / kTileSize - 1);
    const int x1 = std::min(_level.width, (_viewX + viewW()) / kTileSize + 2);
    const int y1 = std::min(_level.height, (_viewY + viewH()) / kTileSize + 2);
    for (int p = 0; p < kPlanes; ++p) {
        if (!(p == kBackPlane ? _backShown : _frontShown))
            continue;
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const uint16_t t = _level.tile(Plane(p), x, y);
                if (t == 0)
                    continue;
                drawTile(m, tiles, animatedTile(tiles, t, ticks), ox + x * ts, oy + y * ts, z, shrink);
                // The plane not being drawn on is dimmed, to tell the two apart.
                if (p == kFrontPlane && _layer == Layer::kBack)
                    canvas::shade(m, ox + x * ts, oy + y * ts, ts, ts, kBlack, 140);
            }
    }
    // Zoomed out, a tile's edges would hide it.
    if (_grid && ts >= kTileSize)
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                canvas::shade(m, ox + x * ts, oy + y * ts, ts, 1, kBlack, 50);
                canvas::shade(m, ox + x * ts, oy + y * ts + 1, 1, ts - 1, kBlack, 50);
            }
    canvas::frame(m, ox - 1, oy - 1, _level.width * ts + 2, _level.height * ts + 2, kWhite);

    if (_objectsShown || _layer == Layer::kObjects) {
        // An icon's pixels are within the art's reach of its handle, which is in the object's box.
        const int reach = toScreen(_art.reach()) + 1;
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
            const std::string icon = spec ? objectIcon(o, *spec, _project, _art, px, py) : std::string();
            const bool flip = spec && findPropSpec(*spec, "dir") && objectProp(o, "dir") == "left";
            if (!icon.empty() && drawSprite(m, _art, icon, ox + toScreen(px), oy + toScreen(py), flip, z, shrink)) {
                // A letter's own, as play draws it on its plate; a "?" for one of no word.
                if (o.type == "letter" && ts >= kTileSize) {
                    const std::string letter = letterOf(_level, o);
                    const std::string shown = letter.empty() ? "?" : letter;
                    canvas::text(m, sx + (ts - canvas::textWidth(shown)) / 2, sy + ts - (toScreen(12) + 7) / 2, shown,
                                 kBlack);
                }
                // Not zoomed out, where they'd be too small to read.
                if (ts >= kTileSize && !objectAtSkill(o, kNormal))
                    canvas::text(m, sx + 1, sy + 1, "H", kRed);
                else if (ts >= kTileSize && !objectAtSkill(o, kEasy))
                    canvas::text(m, sx + 1, sy + 1, "N", kYellow);
                // Hidden till something shows it: dimmed, as it isn't there yet in play.
                if (o.type == "exit" && objectProp(o, "hidden") == "yes") {
                    canvas::shade(m, sx, sy, w * ts, h * ts, kBlack, 110);
                    if (ts >= kTileSize)
                        canvas::text(m, sx + 1, sy + 1, "?", kWhite);
                }
            } else {
                const Color c = areaColour(o);
                canvas::shade(m, sx, sy, w * ts, h * ts, c, 90);
                canvas::frame(m, sx, sy, w * ts, h * ts, c);
                const std::string label = o.type == "arrow" ? arrowGlyph(objectProp(o, "dir"))
                                          : spec            ? spec->label
                                                            : o.type;
                if (ts >= kTileSize)
                    canvas::shadowText(m, sx + 2, sy + 2, clip(label, w * ts - 2), kWhite);
                // A rope as it hangs at rest, its Length down from the top of its tile.
                if (o.type == "rope") {
                    const int length = std::clamp(objectNumber(o, "length", 5), 1, 32);
                    canvas::line(m, sx + ts / 2, sy, sx + ts / 2, sy + length * ts - 1, c);
                }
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

    if (effects && !_level.effects.behind)
        weather();
    if (effects && _level.effects.dark > 0)
        drawDarkness(m, _level.effects.dark, mapLights(ox, oy), ox, oy, _level.width * ts, _level.height * ts);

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
    if (toTile(_mouseX, _mouseY, tx, ty) && !_rulerOn) {
        const bool rect = _layer != Layer::kObjects && (_tool == Tool::kRect || _tool == Tool::kPick);
        if ((_leftDown || _rightDown) && (_marking || rect)) {
            const int left = std::min(tx, _dragX);
            const int top = std::min(ty, _dragY);
            canvas::frame(m, ox + left * ts, oy + top * ts, (std::abs(tx - _dragX) + 1) * ts,
                          (std::abs(ty - _dragY) + 1) * ts, _tool == Tool::kRect && !_marking ? kWhite : kYellow);
        } else if (_layer != Layer::kObjects && _tool == Tool::kDraw && !groupBrush()) {
            canvas::frame(m, ox + tx * ts, oy + ty * ts, _brushW * ts, _brushH * ts, kWhite);
        } else {
            canvas::frame(m, ox + tx * ts, oy + ty * ts, ts, ts, kWhite);
        }
    }
    drawOverlays(ox, oy);
    for (int y = 0; y < kMapH; ++y)
        std::copy_n(m.row(y), size_t(kMapW) * 4, _screen.row(kMapTop + y));
    drawMinimap();
}

std::vector<Light> Editor::mapLights(int ox, int oy) const {
    // In the level's pixels: the player at the start, as play begins, then the level's own; then on the screen.
    std::vector<Light> lights;
    const int light = _level.effects.light;
    for (const LevelObject &o : _level.objects)
        if (o.type == "start" && light > 0 && lights.empty())
            lights.push_back(
                {o.x * kTileSize + kTileSize / 2, (o.y + 1) * kTileSize - kPlayerHeight / kUnit / 2, light});
    for (const Light &l : levelLights(_level, _art.tiles(), _viewX, _viewY, viewW(), viewH()))
        if (int(lights.size()) < kMaxLights)
            lights.push_back(l);
    for (Light &l : lights)
        l = {ox + toScreen(l.x), oy + toScreen(l.y), toScreen(l.radius)};
    return lights;
}

void Editor::drawBackdrop(int ox, int oy, int ts) {
    // The layers as the game draws them for the screen in the view's middle, carried on over the whole view, in the
    // level's pixels, then scaled to the view; drawn again only when the view or the level's settings change.
    const int w = viewW();
    const int h = viewH();
    const int sky = (_level.sky.r << 16) | (_level.sky.g << 8) | _level.sky.b;
    const Camera camera = backdropCamera();
    auto key = std::make_tuple(_viewX, _viewY, _zoom, camera.x, camera.y, _level.height, sky, _level.backdrops);
    if (!_backdropFor || *_backdropFor != key) {
        if (_backdropSurface.w != w || _backdropSurface.h != h)
            _backdropSurface.create(w, h, PixelFormat::kRGBA32);
        canvas::fill(_backdropSurface, 0, 0, w, h, _level.sky);
        drawBackdrops(_backdropSurface, _art, _level, camera, camera.x - _viewX, camera.y - _viewY, kScreenH);
        _backdropFor = std::move(key);
    }
    // Only over the level, as the game's view never shows past it.
    Surface &m = _mapSurface;
    const int left = std::max(0, ox);
    const int top = std::max(0, oy);
    const int right = std::min(m.w, ox + _level.width * ts);
    const int bottom = std::min(m.h, oy + _level.height * ts);
    for (int y = top; y < bottom; ++y) {
        const int by = std::clamp(toLevel(y), 0, h - 1);
        const uint32_t *from = reinterpret_cast<const uint32_t *>(_backdropSurface.row(by));
        uint32_t *to = reinterpret_cast<uint32_t *>(m.row(y));
        for (int x = left; x < right; ++x)
            to[x] = from[std::clamp(toLevel(x), 0, w - 1)];
    }
}

void Editor::drawOverlays(int ox, int oy) {
    Surface &m = _mapSurface;
    int tx = 0;
    int ty = 0;
    const bool over = toTile(_mouseX, _mouseY, tx, ty);
    // A world unit's place in the view.
    const auto sx = [&](int units) { return ox + toScreen(units / kUnit); };
    const auto sy = [&](int units) { return oy + toScreen(units / kUnit); };
    if (_reachShown && _level.kind == LevelKind::kLevel) {
        const auto key = std::make_tuple(tx, ty, _revision);
        if (over && _level.inside(tx, ty) && (!_reachFor || *_reachFor != key)) {
            _reachPaths = reachPaths(_level, _file, _art.tiles(), _project, tx, ty);
            _reachFor = key;
        }
        const Color colours[] = {kYellow, {85, 255, 85}, {255, 85, 255}};
        for (const ReachPath &path : _reachPaths) {
            const Color c = colours[int(path.move)];
            // A dot each tick at the middle of the body; the body's box where it's highest and where it ends.
            size_t top = 0;
            for (size_t i = 0; i < path.feet.size(); ++i) {
                const auto [x, y] = path.feet[i];
                canvas::fill(m, sx(x) - 1, sy(y - kPlayerHeight / 2) - 1, 2, 2, c);
                if (y < path.feet[top].second)
                    top = i;
            }
            for (const size_t i : {top, path.feet.size() - 1}) {
                const auto [x, y] = path.feet[i];
                canvas::frame(m, sx(x - kPlayerHalfWidth), sy(y - kPlayerHeight),
                              toScreen(2 * kPlayerHalfWidth / kUnit), toScreen(kPlayerHeight / kUnit),
                              path.died && i + 1 == path.feet.size() ? kRed : c);
            }
        }
    }
    if (_rulerLine) {
        const Region &r = *_rulerLine;
        const int ts = toScreen(kTileSize);
        const int x0 = ox + r.x * ts + ts / 2;
        const int y0 = oy + r.y * ts + ts / 2;
        const int x1 = x0 + r.w * ts;
        const int y1 = y0 + r.h * ts;
        canvas::line(m, x0 + 1, y0 + 1, x1 + 1, y1 + 1, kBlack);
        canvas::line(m, x0, y0, x1, y1, kWhite);
        canvas::frame(m, ox + r.x * ts, oy + r.y * ts, ts, ts, kYellow);
        canvas::frame(m, ox + (r.x + r.w) * ts, oy + (r.y + r.h) * ts, ts, ts, kYellow);
    }
    if (_frame) {
        // The game's screen, both its shapes, its middle at the mouse, or at the view's when the mouse is elsewhere.
        const int cx = over ? _viewX + toLevel(_mouseX) : _viewX + viewW() / 2;
        const int cy = over ? _viewY + toLevel(_mouseY - kMapTop) : _viewY + viewH() / 2;
        const struct {
            int w;
            Color c;
        } shapes[] = {{kWideScreenW, {85, 170, 255}}, {kScreenW, kWhite}};
        for (const auto &shape : shapes) {
            const int x = ox + toScreen(cx - shape.w / 2);
            const int y = oy + toScreen(cy - kScreenH / 2);
            canvas::frame(m, x - 1, y - 1, toScreen(shape.w) + 2, toScreen(kScreenH) + 2, kBlack);
            canvas::frame(m, x, y, toScreen(shape.w), toScreen(kScreenH), shape.c);
        }
    }
}

void Editor::drawMinimap() {
    const std::optional<Region> box = minimapBox();
    if (!box)
        return;
    const Region &b = *box;
    canvas::frame(_screen, b.x - 1, b.y - 1, b.w + 2, b.h + 2, kWhite);
    // A tile for each pixel: the front plane's where it has one, else the back's, else the sky.
    for (int y = 0; y < b.h; ++y) {
        const int ty = y * _level.height / b.h;
        for (int x = 0; x < b.w; ++x) {
            const int tx = x * _level.width / b.w;
            uint16_t t = _frontShown ? _level.tile(kFrontPlane, tx, ty) : uint16_t(0);
            if (t == 0 && _backShown)
                t = _level.tile(kBackPlane, tx, ty);
            const Color c = t > 0 && t < _tileColours.size() ? _tileColours[t] : _level.sky;
            canvas::fill(_screen, b.x + x, b.y + y, 1, 1, c);
        }
    }
    for (const LevelObject &o : _level.objects)
        if (o.type == "start" || o.type == "exit")
            canvas::fill(_screen, b.x + o.x * b.w / _level.width, b.y + o.y * b.h / _level.height, 2, 2,
                         o.type == "start" ? kWhite : kYellow);
    // The view, kept within the minimap.
    const int vx = std::clamp(_viewX * b.w / (_level.width * kTileSize), 0, b.w - 1);
    const int vy = std::clamp(_viewY * b.h / (_level.height * kTileSize), 0, b.h - 1);
    const int vw = std::max(2, std::min(b.w - vx, viewW() * b.w / (_level.width * kTileSize)));
    const int vh = std::max(2, std::min(b.h - vy, viewH() * b.h / (_level.height * kTileSize)));
    canvas::frame(_screen, b.x + vx, b.y + vy, vw, vh, kYellow);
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
    case Panel::kView:
        drawView(x + 4, y + 4, w - 8);
        break;
    case Panel::kArt:
        drawArt(x + 4, y + 4, w - 8, h - 8);
        break;
    case Panel::kGroups:
        drawGroups(x + 4, y + 4, w - 8, h - 8);
        break;
    case Panel::kPixels:
        drawPixelPanel(x + 4, y + 4, w - 8, h - 8);
        break;
    case Panel::kTexts:
        drawTextsPanel(x + 4, y + 4, w - 8, h - 8);
        break;
    case Panel::kStamps:
        drawStamps(x + 4, y + 4, w - 8, h - 8);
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
            const TileGroup *group = groupBrush();
            const bool inBrush = group ? group->isPiece(uint16_t(t))
                                       : std::find(_brush.begin(), _brush.end(), uint16_t(t)) != _brush.end();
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
    const std::vector<TileGroup> &groups = tiles.groups;
    const TileGroup *brush = groupBrush();
    // Left goes on through the groups, then back to tiles; right goes the other way.
    const auto turn = [this, count = int(groups.size())](int by) {
        setBrushGroup((_brushGroup + 1 + by + count + 1) % (count + 1) - 1);
        if (_brushGroup < 0)
            message("Painting with tiles");
    };
    y = row(
        x, y, w, "Group Brush",
        brush            ? brush->name
        : groups.empty() ? "None made"
                         : "Off",
        [turn] { turn(1); }, [turn] { turn(-1); });
    y += 2;
    button(x, y, 64, "Groups", false, [this] { showPanel(Panel::kGroups); });
    button(x + 68, y, 82, "Draw Pixels", false, [this, t] { editTilePixels(t); });
    y += kRowH + 7;
    // Below the rest, which it has nothing to do with in play.
    y = row(x, y, w, "Light", info.light > 0 ? std::to_string(info.light) + " px" : "None", [this, &info, t] {
        typeInto(text::format("How far it lights a dark level, in pixels (0 to %d)", kMaxLight),
                 std::to_string(info.light), [this, t](const std::string &text) {
                     int n = 0;
                     if (!parseNumber(text, n, 0, kMaxLight)) {
                         message(text::format("A number from 0 to %d", kMaxLight));
                         return;
                     }
                     edit(Part::kTiles);
                     _art.tiles().info[size_t(t)].light = n;
                 });
    });
    y += 4;
    if (_tool == Tool::kSelect)
        return;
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
        // A game's enemy is placed by its type, each a button of its own after these.
        if ((spec.where == Where::kLevel && map) || (spec.where == Where::kMap && !map) ||
            spec.type == std::string_view("enemy") || !objectOffered(spec.type, _project))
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
    for (size_t i = 0; i < _project.enemies.size() && !map; ++i) {
        const EnemyType &type = _project.enemies[i];
        const int cx = x + (n % kTypeColumns) * kTypeW;
        const int cy = y + (n / kTypeColumns) * kTypeH;
        ++n;
        const std::string placing = kPlaceEnemy + type.name;
        const bool on = _placing == placing;
        canvas::fill(_screen, cx, cy, kTypeW - 1, kTypeH - 1, on ? kButtonOn : kButtonColour);
        if (!drawSprite(_screen, _art, enemyIcon(type, _art), cx + kTypeW / 2, cy + kTypeH - 3))
            canvas::text(_screen, cx + 3, cy + 8, type.shownName().substr(0, 2), kTextColour);
        // Marked as the game's own, apart from the engine's enemies drawn alike.
        canvas::fill(_screen, cx + kTypeW - 4, cy + 1, 2, 2, kYellow);
        const std::string help = type.shownName() + ": one of the game's own enemy types (Game panel, Enemies)";
        if (on) {
            placingLabel = type.shownName();
            placingHelp = help;
        }
        _buttons.push_back({cx,
                            cy,
                            kTypeW - 1,
                            kTypeH - 1,
                            [this, placing, help] {
                                _placing = placing;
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
    const LevelObject &object = _level.objects[size_t(index)];
    const ObjectSpec *spec = findObjectSpec(object.type);
    const int ownKind = object.type == "enemy" ? enemyTypeIndex(_project, objectProp(object, "kind")) : -1;
    const std::string title = ownKind >= 0 ? _project.enemies[size_t(ownKind)].shownName()
                              : spec       ? spec->label
                                           : object.type;
    canvas::text(_screen, x, y, clip(title, w - 70), kYellow);
    canvas::text(_screen, x + w - 60, y, text::format("%d, %d", object.x, object.y), kLabelColour);
    y += kRowH + 2;
    if (!spec) {
        canvas::text(_screen, x, y, "The engine doesn't know this type.", kRed);
        return;
    }
    if (spec->area)
        y = row(x, y, w, "Size", text::format("%d x %d", object.w, object.h), [this, index, object] {
            typeInto("Size in tiles, as W x H", text::format("%dx%d", object.w, object.h),
                     [this, index](const std::string &t) {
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
    // A box's own properties, then its pickup's, shown and set as that pickup's would be.
    const LevelObject contents = object.type == "box" ? boxContents(object) : LevelObject{};
    const ObjectSpec *held = object.type == "box" ? findObjectSpec(contents.type) : nullptr;
    std::vector<std::pair<const PropSpec *, bool>> shownProps;
    for (const PropSpec &prop : spec->props)
        shownProps.emplace_back(&prop, false);
    for (const PropSpec &prop : held ? held->props : std::vector<PropSpec>{})
        if (std::string_view(prop.key) != "skill" && std::string_view(prop.key) != "set")
            shownProps.emplace_back(&prop, true);
    for (const auto &[shownProp, ofContents] : shownProps) {
        const PropSpec &prop = *shownProp;
        const LevelObject &o = ofContents ? contents : object;
        if (!propHere(prop, _level.kind))
            continue;
        const std::string key = prop.key;
        const std::string value = objectProp(o, key);
        std::string shown = value;
        if ((prop.kind == PropKind::kLink || prop.optional) && value.empty())
            shown = "None";
        else if (value.empty())
            shown = "-";
        std::function<void()> left;
        std::function<void()> right;
        // A game's enemy: its type one of game.ini's, the properties not set its type's.
        const int kind = o.type == "enemy" ? enemyTypeIndex(_project, objectProp(o, "kind")) : -1;
        if (o.type == "enemy" && key == "kind") {
            std::vector<std::string> names;
            for (const EnemyType &type : _project.enemies)
                names.push_back(type.name);
            shown = kind >= 0 ? _project.enemies[size_t(kind)].shownName() : value.empty() ? "None" : value + "?";
            if (!names.empty()) {
                const int count = int(names.size());
                left = [this, index, key, names, kind, count] {
                    setProp(index, key, names[size_t((kind + 1) % count)]);
                };
                right = [this, index, key, names, kind, count] {
                    setProp(index, key, names[size_t(kind < 0 ? count - 1 : (kind - 1 + count) % count)]);
                };
            }
            y = row(x, y, w, prop.label, shown, left, right);
            continue;
        }
        // A weapon: one of game.ini's; its shots unset, the weapon's own.
        const int weapon = o.type == "weapon" ? weaponIndex(_project, objectProp(o, "weapon")) : -1;
        if (o.type == "weapon" && key == "weapon") {
            const int count = int(_project.weapons.size());
            shown = weapon >= 0 ? _project.weapons[size_t(weapon)].shownName() : value.empty() ? "None" : value + "?";
            if (count > 0) {
                left = [this, index, key, weapon, count] {
                    setProp(index, key, _project.weapons[size_t((weapon + 1) % count)].name);
                };
                right = [this, index, key, weapon, count] {
                    setProp(index, key,
                            _project.weapons[size_t(weapon < 0 ? count - 1 : (weapon - 1 + count) % count)].name);
                };
            }
            y = row(x, y, w, prop.label, shown, left, right);
            continue;
        }
        // An item, or the card a door or holder asks for: one of game.ini's, the doors' only in a game with items.
        if (key == "item") {
            const bool asks = o.type != "item";
            if (asks && _project.items.empty() && value.empty())
                continue;
            std::vector<std::string> names;
            if (asks)
                names.emplace_back();
            for (const ItemType &item : _project.items)
                if (!asks || item.use == ItemUse::kCard)
                    names.push_back(item.name);
            const int at = itemIndex(_project, value);
            shown = at >= 0 ? _project.items[size_t(at)].shownName() : value.empty() ? "None" : value + "?";
            const auto found = std::find(names.begin(), names.end(), value);
            const int i = found == names.end() ? -1 : int(found - names.begin());
            const int count = int(names.size());
            if (count > 0) {
                left = [this, index, key, names, i, count] { setProp(index, key, names[size_t((i + 1) % count)]); };
                right = [this, index, key, names, i, count] {
                    setProp(index, key, names[size_t(i < 0 ? count - 1 : (i - 1 + count) % count)]);
                };
            }
            y = row(x, y, w, prop.label, shown, left, right);
            continue;
        }
        if (const int item = o.type == "item" ? itemIndex(_project, objectProp(o, "item")) : -1;
            item >= 0 && key == "amount" && value.empty())
            shown = std::to_string(_project.items[size_t(item)].amount);
        if (weapon >= 0 && key == "amount" && value.empty())
            shown = _project.weapons[size_t(weapon)].unlimited ? "Unlimited"
                                                               : std::to_string(_project.weapons[size_t(weapon)].ammo);
        // Unset, a property shows its type's value; the target, which types haven't, shows as any object's.
        if (kind >= 0 && value.empty()) {
            const EnemyType &type = _project.enemies[size_t(kind)];
            const std::string typeValue =
                key == "shots" && type.shots == 0 ? "Never" : enemyPartValue(type, key.c_str());
            if (!typeValue.empty())
                shown = typeValue;
        }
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
            left = [this, index, key, value, label = std::string(prop.label), box = prop.lines] {
                typeInto(label, value, [this, index, key](const std::string &t) { setProp(index, key, t); }, box);
            };
            break;
        case PropKind::kChoice:
        case PropKind::kLevel: {
            std::vector<std::string> choices;
            // A box holds only the pickups the game offers.
            if (prop.kind == PropKind::kChoice)
                for (const char *choice : prop.choices)
                    if (o.type != "box" || key != "holds" || objectOffered(choice, _project))
                        choices.emplace_back(choice);
            if (prop.kind == PropKind::kLevel)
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
            left = [this, key, value, label = std::string(prop->label), box = prop->lines] {
                typeInto(label, value, [this, key](const std::string &t) { setChosenProp(key, t); }, box);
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
    button(x, y, 36, "Copy", false, [this] { copy(); });
    button(x + 39, y, 32, "Cut", false, [this] { cut(); });
    button(x + 74, y, 46, "Delete", false, [this] { deleteSelection(); });
    button(x + 123, y, 49, "Stamp", false, [this] { askSaveStamp(); });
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
    y += kRowH + 3;
    button(x, y, 84, "Save as Stamp", false, [this] { askSaveStamp(); });
    button(x + 88, y, 84, "Stamps", false, [this] { showPanel(Panel::kStamps); });
    y += kRowH + 6;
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
    const std::vector<std::string> music = files(musicFiles());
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
    y = drawEffectProps(x, y, w);
    y = row(x, y, w, "Objects", std::to_string(_level.objects.size()), {});
    y += 6;
    const char *skills[] = {"Easy", "Normal", "Hard"};
    y = row(
        x, y, w, "Try At", skills[_testSkill], [this] { _testSkill = (_testSkill + 1) % 3; },
        [this] { _testSkill = (_testSkill + 2) % 3; });
    // Only a game that has abilities to find: one found in an earlier level, a gate or a blocker that needs it.
    if (episodeProject(_project, _episode).abilities != kAllAbilities)
        y = row(x, y, w, "Try Abilities", _testFound ? "All Found" : "From the Start",
                [this] { _testFound = !_testFound; });
    y += 6;
    for (const std::string &line : wrapText("Click a value to change it; right-click goes back through a list. "
                                            "Play (F5) tries the level; Shift+F5 from the mouse.",
                                            w / font::kAdvance)) {
        canvas::text(_screen, x, y, line, kLabelColour);
        y += kRowH;
    }
}

int Editor::drawEffectProps(int x, int y, int w) {
    LevelEffects &e = _level.effects;
    const char *const weathers[kWeathers] = {"None", "Rain", "Snow", "Leaves", "Dust"};
    const auto weather = [this](int by) {
        edit();
        _level.effects.weather = Weather((int(_level.effects.weather) + by + kWeathers) % kWeathers);
        if (!_effectsShown)
            message("W shows the weather on the level, as play draws it");
    };
    const auto number = [this](const std::string &label, int LevelEffects::*field, int min, int max) {
        return [this, label, field, min, max] {
            typeInto(label + text::format(" (%d to %d)", min, max), std::to_string(_level.effects.*field),
                     [this, field, min, max](const std::string &t) {
                         int n = 0;
                         if (!parseNumber(t, n, min, max)) {
                             message(text::format("A number from %d to %d", min, max));
                             return;
                         }
                         if (_level.effects.*field == n)
                             return;
                         edit();
                         _level.effects.*field = n;
                     });
        };
    };
    y = row(x, y, w, "Weather", weathers[int(e.weather)], [weather] { weather(1); }, [weather] { weather(-1); });
    if (e.weather != Weather::kNone) {
        y = row(x, y, w, "Density", std::to_string(e.density) + "%",
                number("How thick, in percent of the weather's own", &LevelEffects::density, 1, kMaxDensity));
        y = row(x, y, w, "Drawn", e.behind ? "Behind Tiles" : "Over All", [this] {
            edit();
            _level.effects.behind = !_level.effects.behind;
        });
    }
    y = row(x, y, w, "Dark", e.dark > 0 ? std::to_string(e.dark) + "%" : "No",
            number("How dark where nothing lights it, in percent (100: black)", &LevelEffects::dark, 0, 100));
    if (e.dark > 0)
        y = row(x, y, w, "Light", e.light > 0 ? std::to_string(e.light) + " px round the player" : "None",
                number("How far the player's light reaches, in pixels", &LevelEffects::light, 0, kMaxLight));
    return y;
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
    // The texts beside game.ini, at the panel's foot, under every page of its settings.
    button(x, kMapTop + kMapH - kRowH - 8, w, textsDirty() ? "Story, Ending, Readme* (T)" : "Story, Ending, Readme (T)",
           false, [this] { editText(_textShown); });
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
    const std::vector<std::string> music = musicFiles();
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
    const char *const pages[] = {"Player",  "Tiles",  "Easy",    "Normal",    "Hard",     "Bonuses",
                                 "Title",   "Camera", "Enemies", "Abilities", "Episodes", "Health",
                                 "Weapons", "Boosts", "Items",   "Objects"};
    constexpr int kPages = 16;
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
    } else if (page == 6) {
        y = row(x, y, w, "Demo After", p.demoWait > 0 ? std::to_string(p.demoWait) + " s" : "Never",
                number("Seconds on the title screen before a demo plays (0: never)", &p.demoWait, 0, 3600));
        y = row(x, y, w, "Cheats Allowed", p.cheats ? "Yes" : "No", [this] {
            edit(Part::kGame);
            _project.cheats = !_project.cheats;
        });
        // game.ini's sound_effects: what's played at first, and whether Options offers the other.
        const char *const sounds[] = {"Sound Card", "PC Speaker", "Sound Card Only", "PC Speaker Only"};
        const auto soundEffects = [this](int by) {
            const int at = (_project.speaker ? 1 : 0) + (_project.soundChoice ? 0 : 2);
            const int next = ((at + by) % 4 + 4) % 4;
            edit(Part::kGame);
            _project.speaker = next % 2 == 1;
            _project.soundChoice = next < 2;
        };
        y = row(
            x, y, w, "Sound Effects", sounds[(p.speaker ? 1 : 0) + (p.soundChoice ? 0 : 2)],
            [soundEffects] { soundEffects(1); }, [soundEffects] { soundEffects(-1); });
    } else if (page == 7) {
        ViewTuning &v = p.view;
        // As game.ini's [view] has them, with its ranges.
        const struct {
            const char *label;
            int *field;
            int min;
            int max;
            const char *before;
            const char *unit;
        } view[] = {{"Lead", &v.lead, 0, 160, "", " px"},
                    {"Lead Turn", &v.leadTurn, 0, 240, "", " ticks"},
                    {"Lead Speed", &v.leadSpeed, 1, 32, "", " px a tick"},
                    {"Middle Zone", &v.zone, 0, 100, "", "%"},
                    {"Stand At", &v.standAt, 0, 100, "", "%"},
                    {"Settle", &v.settle, 1, 60, "1/", " a tick"},
                    {"Head Margin", &v.top, 0, 50, "", "%"},
                    {"Feet Margin", &v.bottom, 0, 50, "", "%"},
                    {"Fast Fall", &v.fastFall, 1, 256, "", "/16 px"},
                    {"Fall Shows", &v.fallShows, 0, 200, "", " px"},
                    {"Look After", &v.lookAfter, 1, 240, "", " ticks"},
                    {"Look Up", &v.lookUp, 0, 200, "", " px"},
                    {"Look Down", &v.lookDown, 0, 200, "", " px"},
                    {"Look Speed", &v.lookSpeed, 1, 32, "", " px a tick"}};
        for (const auto &f : view)
            y = row(x, y, w, f.label, f.before + std::to_string(*f.field) + f.unit,
                    number(f.label, f.field, f.min, f.max));
    } else if (page == 8) {
        y = drawEnemyTypes(x, y, w);
    } else if (page == 10) {
        y = drawEpisodes(x, y, w);
    } else if (page == 11) {
        // game.ini's health, and what goes with it: 0 is every hit killing, as in a game without.
        y = row(x, y, w, "Health", p.health > 0 ? std::to_string(p.health) : "None, One Hit",
                number("Health at each level's start (0: every hit kills)", &p.health, 0, 99));
        if (p.health > 0) {
            Tuning &t = p.tuning;
            const struct {
                const char *label;
                int *field;
                int min;
                int max;
                const char *unit;
            } health[] = {{"Max Health", &p.maxHealth, 1, 99, ""},
                          {"Hazards Take", &p.hazardDamage, 1, 99, ""},
                          {"Knock Back", &t.knockBack, 0, 256, " /16 px"},
                          {"Knock Up", &t.knockUp, 0, 512, " /16 px"},
                          {"Out of Reach", &t.hurtTicks, 0, 600, " ticks"},
                          {"Easy Extra", &p.skills[0].extraHealth, -98, 98, ""},
                          {"Normal Extra", &p.skills[1].extraHealth, -98, 98, ""},
                          {"Hard Extra", &p.skills[2].extraHealth, -98, 98, ""}};
            for (const auto &f : health)
                y = row(x, y, w, f.label, std::to_string(*f.field) + f.unit, number(f.label, f.field, f.min, f.max));
        }
        y += 2;
        for (const std::string &line :
             wrapText(p.health > 0 ? "A hit takes health and throws the player back; falling out of the level and deep "
                                     "water still kill. An enemy type's Damage is on its Fighting page."
                                   : "Without health, every hit kills.",
                      w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
    } else if (page == 12) {
        y = drawWeapons(x, y, w);
    } else if (page == 14) {
        y = drawItems(x, y, w);
    } else if (page == 13) {
        // game.ini's boosts: each one the game's levels can have, and the numbers of the jump's and the speed's.
        for (int i = 0; i < kBoosts; ++i) {
            const char *const labels[kBoosts] = {"Invincible", "High Jump", "Speed", "Double Score"};
            y = row(x, y, w, labels[i], (p.boosts & (1 << i)) ? "Yes" : "No", [this, i] {
                edit(Part::kGame);
                _project.boosts ^= 1 << i;
            });
        }
        Tuning &t = p.tuning;
        y = row(x, y, w, "Jump Boost", std::to_string(t.boostJump) + "%",
                number("A jump boost's jump, in percent", &t.boostJump, 100, 300));
        y = row(x, y, w, "Speed Boost", std::to_string(t.boostWalk) + "%",
                number("A speed boost's walk, in percent", &t.boostWalk, 100, 300));
        y += 2;
        for (const std::string &line :
             wrapText("A Boost object in a level gives one for its seconds.", w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
    } else if (page == 15) {
        // game.ini's objects: those the game's levels can have beyond every game's.
        const char *const labels[kExtraObjects] = {"Item Boxes",   "Devices",       "Bonus Letters",  "Trigger Areas",
                                                   "Spawners",     "Screen Shakes", "Rising Liquids", "Crushers",
                                                   "Auto-Scrolls", "Crates",        "Ropes"};
        for (int i = 0; i < kExtraObjects; ++i)
            y = row(x, y, w, labels[i], (p.objects & (1 << i)) ? "Yes" : "No", [this, i] {
                edit(Part::kGame);
                _project.objects ^= 1 << i;
            });
        Tuning &t = p.tuning;
        if (p.objects & kExtraCrate)
            y = row(x, y, w, "Crate Push", std::to_string(t.push) + "/16 px", number("Crate Push", &t.push, 1, 128));
        if (p.objects & kExtraRope)
            y = row(x, y, w, "Rope Swing", std::to_string(t.ropePump), number("Rope Swing", &t.ropePump, 0, 512));
        y += 2;
        for (const std::string &line :
             wrapText("Each one the game has is offered in the Objects layer's list.", w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
    } else if (page == 9) {
        // game.ini's abilities: each had from the start, or found in a level by a power-up.
        const char *const labels[kAbilities] = {"Swim", "Pogo Stick", "Shoot"};
        for (int i = 0; i < kAbilities; ++i)
            y = row(x, y, w, labels[i], (p.abilities & (1 << i)) ? "From the Start" : "Found", [this, i] {
                edit(Part::kGame);
                _project.abilities ^= 1 << i;
            });
        y += 2;
        for (const std::string &line : wrapText("One found is given by a Power-Up in a level. Without Swim, deep "
                                                "water drowns the player.",
                                                w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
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
    if (page == 1) {
        rows(tileRows);
        y = row(x, y, w, "Enemy Spring", p.enemySprings ? "Throws Them" : "Not Them", [this] {
            edit(Part::kGame);
            _project.enemySprings = !_project.enemySprings;
        });
        y = row(x, y, w, "Enemy Water", p.enemyWater ? "Slows Them" : "Not Them", [this] {
            edit(Part::kGame);
            _project.enemyWater = !_project.enemyWater;
        });
        // Ladders and vines are tiles' kinds; a wall is clung to only in a game that says so.
        y = row(x, y, w, "Ladder Speed", std::to_string(t.ladder) + "/16 px",
                number("Ladder Speed", &t.ladder, 1, 128));
        y = row(x, y, w, "Wall Cling", t.wallCling ? "On" : "Off", [this] {
            edit(Part::kGame);
            _project.tuning.wallCling = _project.tuning.wallCling ? 0 : 1;
        });
        if (t.wallCling) {
            y = row(x, y, w, "Cling Slide", std::to_string(t.clingSlide) + "/16 px",
                    number("Cling Slide", &t.clingSlide, 0, 64));
            y = row(x, y, w, "Wall Kick", std::to_string(t.wallKick) + "/16 px",
                    number("Wall Kick", &t.wallKick, 0, 256));
        }
    } else {
        rows(player);
    }
    if (_projectDirty)
        canvas::text(_screen, x, y + 4, "Save (Ctrl+S) writes game.ini too.", kLabelColour);
}

int Editor::drawEpisodes(int x, int y, int w) {
    const int count = int(_project.episodes.size());
    if (count > 0)
        y = row(
            x, y, w, "Episode", _project.episodes[size_t(_episode)].shownName(),
            [this, count] { askEpisode((_episode + 1) % count); },
            [this, count] { askEpisode((_episode + count - 1) % count); });
    y += 1;
    button(x, y, 76, "New Episode", false, [this] { askNewEpisode(); });
    if (count > 0)
        button(x + 80, y, 50, "Delete", false, [this] { askDeleteEpisode(); });
    y += kRowH + 5;
    if (count == 0) {
        for (const std::string &line :
             wrapText("The game is one episode. New Episode makes its levels the first of two, and a folder in "
                      "levels/ for the second's.",
                      w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
        return y;
    }
    // The episode's own settings; those left empty are [game]'s, shown as such.
    const int at = _episode;
    Episode &e = _project.episodes[size_t(at)];
    const auto typed = [this, at](const std::string &label, std::string Episode::*field, bool box = false) {
        return [this, at, label, field, box] {
            typeInto(
                label, _project.episodes[size_t(at)].*field,
                [this, at, field](const std::string &t) {
                    if (t == _project.episodes[size_t(at)].*field)
                        return;
                    edit(Part::kGame);
                    _project.episodes[size_t(at)].*field = t;
                },
                box);
        };
    };
    // A number, or nothing for [game]'s.
    const auto number = [this, at](const std::string &label, int Episode::*field, int max) {
        return [this, at, label, field, max] {
            const int now = _project.episodes[size_t(at)].*field;
            typeInto(label + text::format(" (0 to %d; empty: the game's)", max), now < 0 ? "" : std::to_string(now),
                     [this, at, field, max](const std::string &t) {
                         int n = -1;
                         if (!t.empty() && !parseNumber(t, n, 0, max)) {
                             message(text::format("A number from 0 to %d, or nothing", max));
                             return;
                         }
                         edit(Part::kGame);
                         _project.episodes[size_t(at)].*field = n;
                     });
        };
    };
    // Through a list of files, the first "" for [game]'s, or none.
    const auto cycle = [this, at](std::vector<std::string> choices, std::string Episode::*field) {
        choices.insert(choices.begin(), "");
        return [this, at, choices, field](int by) {
            std::string &value = _project.episodes[size_t(at)].*field;
            const auto found = std::find(choices.begin(), choices.end(), value);
            const int n = int(choices.size());
            const int i = found == choices.end() ? 0 : int(found - choices.begin());
            edit(Part::kGame);
            value = choices[size_t(((i + by) % n + n) % n)];
        };
    };
    const auto shown = [](const std::string &value, const char *none) { return value.empty() ? none : value; };
    const auto ownOr = [](int value, int game) {
        return value >= 0 ? std::to_string(value) : std::to_string(game) + " (game's)";
    };
    y = row(x, y, w, "Id", e.id + ", in " + levelsFolderName() + "/", {});
    y = row(x, y, w, "Title", shown(e.title, "(its id)"), typed("The episode's title", &Episode::title));
    y = row(x, y, w, "Blurb", shown(e.blurb, "None"), typed("What it's about, under the list", &Episode::blurb, true));
    const auto picture = cycle(gameFiles("", ".png"), &Episode::picture);
    y = row(x, y, w, "Picture", shown(e.picture, "None"), [picture] { picture(1); }, [picture] { picture(-1); });
    const auto start = cycle(levelFiles(), &Episode::start);
    y = row(
        x, y, w, "First Level", e.start.empty() ? _project.start + " (game's)" : e.start, [start] { start(1); },
        [start] { start(-1); });
    std::vector<std::string> others;
    for (const Episode &other : _project.episodes)
        if (other.id != e.id)
            others.push_back(other.id);
    const auto needs = cycle(others, &Episode::needs);
    y = row(x, y, w, "Needs", shown(e.needs, "None"), [needs] { needs(1); }, [needs] { needs(-1); });
    const std::vector<std::string> texts = gameFiles("", ".txt");
    const auto story = cycle(texts, &Episode::story);
    y = row(x, y, w, "Story", shown(e.story, "story.txt"), [story] { story(1); }, [story] { story(-1); });
    const auto ending = cycle(texts, &Episode::ending);
    y = row(x, y, w, "Ending", shown(e.ending, "ending.txt"), [ending] { ending(1); }, [ending] { ending(-1); });
    y = row(x, y, w, "Lives", ownOr(e.lives, _project.lives), number("Lives at the start", &Episode::lives, 99));
    y = row(x, y, w, "Shots", ownOr(e.ammo, _project.ammo), number("Shots at the start", &Episode::ammo, 99));
    y = row(x, y, w, "Goal Count", ownOr(e.goalCount, _project.goalCount),
            number("Goal items that win it (0: the levels do)", &Episode::goalCount, 1000));
    y = row(x, y, w, "Goal Name", e.goalName.empty() ? _project.goalName + " (game's)" : e.goalName,
            typed("What its goal items are called (empty: the game's)", &Episode::goalName));
    const auto music = cycle(musicFiles(), &Episode::mapMusic);
    y = row(
        x, y, w, "Map Music", e.mapMusic.empty() ? shown(_project.mapMusic, "None") + " (game's)" : e.mapMusic,
        [music] { music(1); }, [music] { music(-1); });
    return y;
}

int Editor::drawEnemyTypes(int x, int y, int w) {
    std::vector<EnemyType> &types = _project.enemies;
    const int count = int(types.size());
    _enemyShown = std::clamp(_enemyShown, 0, std::max(0, count - 1));
    y = row(
        x, y, w, "Enemy Type", count == 0 ? "None made" : types[size_t(_enemyShown)].name,
        [this, count] { _enemyShown = count == 0 ? 0 : (_enemyShown + 1) % count; },
        [this, count] { _enemyShown = count == 0 ? 0 : (_enemyShown + count - 1) % count; });
    y += 1;
    button(x, y, 40, "New", false, [this] {
        typeInto("Name of the new enemy type (letters, digits, - and _)", "",
                 [this](const std::string &t) { addEnemyType(t); });
    });
    if (count > 0)
        button(x + 44, y, 50, "Delete", false, [this] { deleteEnemyType(_enemyShown); });
    y += kRowH + 5;
    if (count == 0) {
        for (const std::string &line : wrapText("A type of the game's own is made of the engine's enemies' parts, "
                                                "and placed from the Objects layer's list.",
                                                w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
        return y;
    }
    const int shown = _enemyShown;
    const EnemyType &type = types[size_t(shown)];
    const char *const pages[] = {"Moving", "Fighting", "Shooting", "Looks", "Boss"};
    constexpr int kPages = 5;
    const int page = std::clamp(_enemyPage, 0, kPages - 1);
    y = row(
        x, y, w, "Parts", pages[page], [this] { _enemyPage = (_enemyPage + 1) % kPages; },
        [this] { _enemyPage = (_enemyPage + kPages - 1) % kPages; });
    // Each page's parts, those that do nothing for the type as it is left out.
    const std::vector<const char *> keys[kPages] = {{"move", "speed", "edges", "gravity", "hop", "hop_random",
                                                     "hop_every", "hop_every_random", "hop_near", "wave", "wave_ticks",
                                                     "follow", "sight", "charge_speed", "charge_ticks", "drop_across",
                                                     "drop_down", "drop_wait", "climb"},
                                                    {"shots", "pause", "touch", "damage", "stomp", "points", "boss"},
                                                    {"shoot", "shoot_range", "aim", "dart_speed", "dart_damage"},
                                                    {"width", "height", "looks", "scale"},
                                                    {"pattern", "summons", "phase2", "phase2_as", "phase3", "phase3_as",
                                                     "weak_w", "weak_h", "weak_x", "weak_y", "attached", "guarded"}};
    if (page == 3) {
        y = row(x, y, w, "Label", type.label.empty() ? "(" + type.name + ")" : type.label, [this, shown] {
            typeInto("What the editor calls it (empty: its name)", _project.enemies[size_t(shown)].label,
                     [this, shown](const std::string &t) {
                         if (t == _project.enemies[size_t(shown)].label)
                             return;
                         edit(Part::kGame);
                         _project.enemies[size_t(shown)].label = t;
                     });
        });
        y = row(x, y, w, "Sprite", type.sprite.empty() ? "(" + type.name + ")" : type.sprite, [this, shown] {
            typeInto("Its frames' names in sprites.ini start with (empty: its name)",
                     _project.enemies[size_t(shown)].sprite, [this, shown](const std::string &t) {
                         if (!t.empty() && !plainFileName(t)) {
                             message("A sprite's name is letters, digits, -, _ and dots");
                             return;
                         }
                         if (t == _project.enemies[size_t(shown)].sprite)
                             return;
                         edit(Part::kGame);
                         _project.enemies[size_t(shown)].sprite = t;
                     });
        });
        // Its frames drawn in the Pixels panel, begun from its look's where the game hasn't them.
        y += 2;
        const std::string sprite = type.spriteName();
        button(x, y, 52, "Frame 0", false, [this, sprite] { editFramePixels(sprite + "0"); });
        button(x + 56, y, 52, "Frame 1", false, [this, sprite] { editFramePixels(sprite + "1"); });
        button(x + 112, y, 52, "Stunned", false, [this, sprite] { editFramePixels(sprite + ".stun"); });
        y += kRowH + 5;
    }
    for (const char *key : keys[page]) {
        // How much a hit takes means something only in a game with health.
        const std::string_view k = key;
        if (!enemyPartUsed(type, key) || ((k == "damage" || k == "dart_damage") && _project.health <= 0))
            continue;
        const auto part = std::find_if(enemyParts().begin(), enemyParts().end(),
                                       [&](const EnemyPart &p) { return std::string_view(p.key) == key; });
        const std::string value = enemyPartValue(type, key);
        std::function<void()> left;
        std::function<void()> right;
        if (part->text) {
            const std::string_view k = key;
            const std::string ask = k == "pattern" ? "Steps between commas: walk, charge, hop or rest and its ticks, "
                                                     "shoot and its darts, summon and a type"
                                    : k == "attached" ? "Types carried, each with its middle's x and y in pixels from "
                                                        "the top left, between commas: claw 4 10, eye 20 2"
                                                      : std::string(part->label) + ": an enemy type's name";
            left = [this, shown, key, value, ask] {
                typeInto(ask, value, [this, shown, key](const std::string &t) { setEnemyTypePart(shown, key, t); });
            };
            // A text part is cleared with the right button, as a link is.
            right = [this, shown, key] { setEnemyTypePart(shown, key, ""); };
        } else if (part->choices.empty()) {
            left = [this, shown, key, value, label = std::string(part->label), min = part->min, max = part->max] {
                typeInto(label + text::format(" (%d to %d)", min, max), value,
                         [this, shown, key, min, max](const std::string &t) {
                             if (!setEnemyTypePart(shown, key, t))
                                 message(text::format("A number from %d to %d", min, max));
                         });
            };
        } else {
            const std::vector<const char *> &choices = part->choices;
            const auto at = std::find_if(choices.begin(), choices.end(), [&](const char *c) { return value == c; });
            const int i = int(at - choices.begin());
            const int n = int(choices.size());
            left = [this, shown, key, next = std::string(choices[size_t((i + 1) % n)])] {
                setEnemyTypePart(shown, key, next);
            };
            right = [this, shown, key, next = std::string(choices[size_t((i + n - 1) % n)])] {
                setEnemyTypePart(shown, key, next);
            };
        }
        std::string shown = value;
        if (part->text)
            shown = value.empty() ? "None" : value;
        else if (part->choices.empty())
            shown = value == "0" && part->zero ? part->zero : value + part->unit;
        y = row(x, y, w, part->label, shown, left, right);
    }
    return y;
}

int Editor::drawWeapons(int x, int y, int w) {
    std::vector<Weapon> &weapons = _project.weapons;
    const int count = int(weapons.size());
    _weaponShown = std::clamp(_weaponShown, 0, std::max(0, count - 1));
    y = row(
        x, y, w, "Weapon", count == 0 ? "None made" : weapons[size_t(_weaponShown)].name,
        [this, count] { _weaponShown = count == 0 ? 0 : (_weaponShown + 1) % count; },
        [this, count] { _weaponShown = count == 0 ? 0 : (_weaponShown + count - 1) % count; });
    y += 1;
    button(x, y, 40, "New", false, [this] {
        typeInto("Name of the new weapon (letters, digits, - and _)", "",
                 [this](const std::string &t) { addWeapon(t); });
    });
    if (count > 0)
        button(x + 44, y, 50, "Delete", false, [this] { deleteWeapon(_weaponShown); });
    y += kRowH + 5;
    if (count == 0) {
        for (const std::string &line : wrapText("Without weapons of its own, the game has the blaster alone. One "
                                                "made here is found by a Weapon object in a level.",
                                                w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
        return y;
    }
    const int shown = _weaponShown;
    const Weapon &weapon = weapons[size_t(shown)];
    y = row(x, y, w, "Label", weapon.label.empty() ? "(" + weapon.name + ")" : weapon.label, [this, shown] {
        typeInto("What the status window and the editor call it (empty: its name)",
                 _project.weapons[size_t(shown)].label,
                 [this, shown](const std::string &t) { setWeaponPart(shown, "label", t); });
    });
    for (const EnemyPart &part : weaponParts()) {
        const std::string value = weaponPartValue(weapon, part.key);
        std::function<void()> left;
        std::function<void()> right;
        const char *key = part.key;
        if (part.choices.empty()) {
            left = [this, shown, key, value, label = std::string(part.label), min = part.min, max = part.max] {
                typeInto(label + text::format(" (%d to %d)", min, max), value,
                         [this, shown, key, min, max](const std::string &t) {
                             if (!setWeaponPart(shown, key, t))
                                 message(text::format("A number from %d to %d", min, max));
                         });
            };
        } else {
            const std::vector<const char *> &choices = part.choices;
            const auto at = std::find_if(choices.begin(), choices.end(), [&](const char *c) { return value == c; });
            const int i = int(at - choices.begin());
            const int n = int(choices.size());
            left = [this, shown, key, next = std::string(choices[size_t((i + 1) % n)])] {
                setWeaponPart(shown, key, next);
            };
            right = [this, shown, key, next = std::string(choices[size_t((i + n - 1) % n)])] {
                setWeaponPart(shown, key, next);
            };
        }
        y = row(x, y, w, part.label, part.choices.empty() ? value + part.unit : value, left, right);
    }
    return y;
}

int Editor::drawItems(int x, int y, int w) {
    std::vector<ItemType> &items = _project.items;
    const int count = int(items.size());
    _itemShown = std::clamp(_itemShown, 0, std::max(0, count - 1));
    y = row(
        x, y, w, "Item", count == 0 ? "None made" : items[size_t(_itemShown)].name,
        [this, count] { _itemShown = count == 0 ? 0 : (_itemShown + 1) % count; },
        [this, count] { _itemShown = count == 0 ? 0 : (_itemShown + count - 1) % count; });
    y += 1;
    button(x, y, 40, "New", false, [this] {
        typeInto("Name of the new item (letters, digits, - and _)", "", [this](const std::string &t) { addItem(t); });
    });
    if (count > 0)
        button(x + 44, y, 50, "Delete", false, [this] { deleteItem(_itemShown); });
    y += kRowH + 5;
    if (count == 0) {
        for (const std::string &line :
             wrapText("Without items, the players carry nothing to use. One made here is found by an Item to Carry "
                      "object in a level, and used with Use Item: a bomb, a card a door asks for, health or a boost.",
                      w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
        return y;
    }
    const int shown = _itemShown;
    const ItemType &item = items[size_t(shown)];
    y = row(x, y, w, "Label", item.label.empty() ? "(" + item.name + ")" : item.label, [this, shown] {
        typeInto("What the status window and the editor call it (empty: its name)", _project.items[size_t(shown)].label,
                 [this, shown](const std::string &t) { setItemPart(shown, "label", t); });
    });
    // Only the parts its use has.
    for (const EnemyPart &part : itemParts()) {
        if (!itemPartUsed(item, part.key))
            continue;
        const std::string value = itemPartValue(item, part.key);
        std::function<void()> left;
        std::function<void()> right;
        const char *key = part.key;
        if (part.choices.empty()) {
            left = [this, shown, key, value, label = std::string(part.label), min = part.min, max = part.max] {
                typeInto(label + text::format(" (%d to %d)", min, max), value,
                         [this, shown, key, min, max](const std::string &t) {
                             if (!setItemPart(shown, key, t))
                                 message(text::format("A number from %d to %d", min, max));
                         });
            };
        } else {
            const std::vector<const char *> &choices = part.choices;
            const auto at = std::find_if(choices.begin(), choices.end(), [&](const char *c) { return value == c; });
            const int i = int(at - choices.begin());
            const int n = int(choices.size());
            left = [this, shown, key, next = std::string(choices[size_t((i + 1) % n)])] {
                setItemPart(shown, key, next);
            };
            right = [this, shown, key, next = std::string(choices[size_t((i + n - 1) % n)])] {
                setItemPart(shown, key, next);
            };
        }
        const bool none = part.zero && part.choices.empty() && value == "0";
        y = row(x, y, w, part.label, none ? part.zero : part.choices.empty() ? value + part.unit : value, left, right);
    }
    return y;
}

void Editor::drawOpen(int x, int y, int w, int h) {
    canvas::text(_screen, x, y, _episode >= 0 ? "The Episode's Levels" : "The Game's Levels", kYellow);
    y += kRowH + 2;
    // Which episode's, to switch between.
    if (_episode >= 0) {
        const int count = int(_project.episodes.size());
        y = row(
            x, y, w, "Episode", _project.episodes[size_t(_episode)].shownName(),
            [this, count] { askEpisode((_episode + 1) % count); },
            [this, count] { askEpisode((_episode + count - 1) % count); });
        canvas::text(_screen, x, y, clip("In " + levelsFolderName() + "/", w), kLabelColour);
        y += kRowH + 2;
    }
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
    y += kRowH + 6;
    // For the level right-clicked in the list, else the one open.
    const std::string chosen = fileChosen();
    canvas::text(_screen, x, y, clip("For " + chosen + ":", w), kLabelColour);
    y += kRowH;
    button(x, y, 54, "Rename", false, [this, chosen] { askRename(chosen); });
    button(x + 58, y, 58, "Duplicate", false, [this, chosen] { askDuplicate(chosen); });
    button(x + 120, y, 52, "Delete", false, [this, chosen] { askDelete(chosen); });
    y += kRowH + 8;
    // Those whose names the game can't use too, to say so when clicked.
    const std::vector<std::string> files = allFiles(levelsFolderName().c_str(), ".lvl");
    const int shown = (h - (y - kMapTop)) / kRowH;
    _panelPage = std::max(1, shown);
    _openTop = std::clamp(_openTop, 0, std::max(0, int(files.size()) - shown));
    for (int i = _openTop; i < int(files.size()) && i < _openTop + shown; ++i) {
        const std::string &file = files[size_t(i)];
        const bool here = file == _file;
        const std::string mark = !plainFileName(file) ? "(bad name)" : file == firstLevel() ? "first" : "";
        if (file == chosen)
            canvas::fill(_screen, x, y, 2, kRowH, kYellow);
        y = row(
            x, y, w, file, here ? "(open)" : mark, [this, file] { askOpen(file); },
            [this, file] {
                _fileChosen = file;
                message("Rename, Duplicate and Delete are for " + file + " now");
            });
    }
}

void Editor::drawStamps(int x, int y, int w, int h) {
    canvas::text(_screen, x, y, "Stamps", kYellow);
    y += kRowH + 2;
    button(x, y, 84, "Save as Stamp", false, [this] { askSaveStamp(); });
    y += kRowH + 6;
    if (!_stampChosen.empty()) {
        canvas::text(_screen, x, y, clip("For " + _stampChosen + ":", w), kLabelColour);
        y += kRowH;
        const std::string chosen = _stampChosen;
        button(x, y, 54, "Paste", false, [this, chosen] {
            if (takeStamp(chosen))
                pasteHere();
        });
        button(x + 58, y, 54, "Rename", false, [this, chosen] { askRenameStamp(chosen); });
        button(x + 116, y, 56, "Delete", false, [this, chosen] { askDeleteStamp(chosen); });
        y += kRowH + 8;
    }
    if (_stampList.empty()) {
        for (const std::string &line :
             wrapText("None yet. Select a region, or choose objects, and Save as Stamp (Ctrl+Shift+C) to keep it in "
                      "the game's stamps folder; then any level can paste it.",
                      w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
        return;
    }
    // A click takes one onto the clipboard, for Ctrl+V.
    const int shown = (h - (y - kMapTop)) / kRowH;
    _panelPage = std::max(1, shown);
    _openTop = std::clamp(_openTop, 0, std::max(0, int(_stampList.size()) - shown));
    for (int i = _openTop; i < int(_stampList.size()) && i < _openTop + shown; ++i) {
        const auto &[name, said] = _stampList[size_t(i)];
        if (name == _stampChosen)
            canvas::fill(_screen, x, y, 2, kRowH, kYellow);
        y = row(x, y, w, name, said, [this, name] { takeStamp(name); });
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
        // Of another episode, or another level: named so.
        const bool otherEpisode =
            !problem.episode.empty() && (_episode < 0 || problem.episode != _project.episodes[size_t(_episode)].id);
        const bool elsewhere =
            (!problem.level.empty() && problem.level != _file) || (otherEpisode && !problem.level.empty());
        const std::vector<std::string> lines =
            wrapText(elsewhere || otherEpisode ? problem.line() : problem.text, w / font::kAdvance);
        // The first shown is drawn as far as it fits, however long.
        const int ph = std::min(int(lines.size()) * kRowH, foot - y);
        if (ph < int(lines.size()) * kRowH && i > _checkTop)
            break;
        // One with a place in a level, or in another level, or a line of a text, goes there when clicked.
        GameText text = GameText::kStory;
        int line = 0;
        if (problem.x >= 0 || elsewhere || textProblemAt(problem, text, line)) {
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

void Editor::drawView(int x, int y, int w) {
    canvas::text(_screen, x, y, "The View", kYellow);
    y += kRowH + 2;
    y = row(x, y, w, "Zoom", text::format("%d%%  + -", zoomPercent()), [this] { zoomBy(1); }, [this] { zoomBy(-1); });
    const struct {
        const char *label;
        Shown what;
        const char *key;
    } toggles[] = {{"Grid", Shown::kGrid, "G"},
                   {"Back Plane", Shown::kBack, "Shift+1"},
                   {"Front Plane", Shown::kFront, "Shift+2"},
                   {"Objects", Shown::kObjects, "O"},
                   {"Backdrop", Shown::kBackdrop, "K"},
                   {"Minimap", Shown::kMinimap, "N"},
                   {"Screen Frame", Shown::kFrame, "V"},
                   {"Reach", Shown::kReach, "R"},
                   {"Ruler", Shown::kRuler, "M"},
                   {"Weather, Dark", Shown::kEffects, "W"}};
    for (const auto &t : toggles) {
        const bool on = shown(t.what);
        y = row(x, y, w, t.label, std::string(on ? "Shown  " : "Hidden  ") + t.key,
                [this, what = t.what, on] { show(what, !on); });
    }
    y += 6;
    for (const std::string &line : wrapText(
             "Screen Frame: the game's 320 x 200 screen (white) and widescreen's 356 x 200 (blue), at the mouse. "
             "Reach plays the game from the tile under the mouse, its objects moving from where they start, for "
             "two seconds each way: jump held (yellow), tapped (green), the pogo stick bouncing high (pink), a box "
             "where each is highest and ends, red where the player dies. Ruler: a drag measures in tiles, "
             "editing nothing. Weather, Dark: the level's, as play draws them, lit from the player's start.",
             w / font::kAdvance)) {
        canvas::text(_screen, x, y, line, kLabelColour);
        y += kRowH;
    }
}

void Editor::drawArt(int x, int y, int w, int h) {
    const int foot = y + h;
    canvas::text(_screen, x, y, "Art and Sound", kYellow);
    y += kRowH + 2;
    const char *const pages[] = {"Sprite Frames", "Sounds", "Music"};
    y = row(
        x, y, w, "Show", pages[_artPage],
        [this] {
            _artPage = (_artPage + 1) % 3;
            _artTop = 0;
        },
        [this] {
            _artPage = (_artPage + 2) % 3;
            _artTop = 0;
        });
    y += 2;
    // The rows of a list, a panel's worth from _artTop.
    const auto list = [&](int count, const std::function<void(int, int)> &draw) {
        const int shown = std::max(1, (foot - y) / kRowH);
        _panelPage = shown;
        _artTop = std::clamp(_artTop, 0, std::max(0, count - shown));
        for (int i = _artTop; i < count && i < _artTop + shown; ++i) {
            draw(i, y);
            y += kRowH;
        }
    };
    if (_artPage == 0) {
        const std::vector<FrameGroup> groups = frameGroups(builtinSprites().frames, _art.ownFrames());
        int own = 0;
        for (const auto &[name, f] : builtinSprites().frames)
            own += _art.ownFrame(name) ? 1 : 0;
        const size_t unknown = _art.unknownFrames().size();
        canvas::text(_screen, x, y,
                     text::format("%d of %d the game's own", own, int(builtinSprites().frames.size())) +
                         (unknown > 0 ? text::format(", %d unused", int(unknown)) : std::string()),
                     unknown > 0 ? kRed : kLabelColour);
        y += kRowH + 2;
        auto chosen = std::find_if(groups.begin(), groups.end(),
                                   [this](const FrameGroup &g) { return g.frames.front() == _artFrame; });
        if (chosen == groups.end())
            chosen = groups.begin();
        if (chosen != groups.end()) {
            // The frame at twice its size where it fits, its handle a red cross, an animation's frames in turn.
            const FrameGroup &g = *chosen;
            const uint64_t ticks = _sys.getMillis() * kTicksPerSecond / 1000;
            const std::string &name = g.frames[size_t(ticks / 10 % g.frames.size())];
            const image::Image *image = nullptr;
            const SpriteFrame *f = _art.frame(name, &image);
            constexpr int kBoxH = 76;
            canvas::fill(_screen, x, y, w, kBoxH, kBlack);
            if (f) {
                const int scale = f->w * 2 <= w - 8 && f->h * 2 <= kBoxH - 8 ? 2 : 1;
                const int hx = x + w / 2 - (f->w / 2 - f->handleX) * scale;
                const int hy = y + kBoxH / 2 - (f->h / 2 - f->handleY) * scale;
                drawSprite(_screen, _art, name, hx, hy, false, scale);
                canvas::fill(_screen, hx - 3, hy, 7, 1, kRed);
                canvas::fill(_screen, hx, hy - 3, 1, 7, kRed);
            }
            y += kBoxH + 2;
            const bool own = _art.ownFrame(name);
            const bool drawn = builtinSprites().find(name) != nullptr;
            canvas::text(_screen, x, y, clip(name, w), kTextColour);
            y += kRowH;
            canvas::text(_screen, x, y,
                         !drawn ? "The game's; the engine never draws it"
                         : own  ? "The game's own"
                                : "The engine's",
                         drawn ? kLabelColour : kRed);
            y += kRowH;
            if (f)
                canvas::text(_screen, x, y, text::format("%d x %d, handle %d, %d", f->w, f->h, f->handleX, f->handleY),
                             kLabelColour);
            y += kRowH + 2;
            button(x, y, 82, "Draw Pixels", false, [this, first = g.frames.front()] { editFramePixels(first); });
            y += kRowH + 6;
        }
        list(int(groups.size()), [&](int i, int ry) {
            const FrameGroup &g = groups[size_t(i)];
            const bool drawn = builtinSprites().find(g.frames.front()) != nullptr;
            const bool own = _art.ownFrame(g.frames.front());
            if (&g == &*chosen)
                canvas::fill(_screen, x, ry, 2, kRowH, kYellow);
            row(x, ry, w, g.label,
                !drawn ? "Unused"
                : own  ? "The game's"
                       : "The engine's",
                [this, first = g.frames.front()] { _artFrame = first; });
        });
    } else if (_artPage == 1) {
        // Heard as the game plays them at first: the speaker's, or the sound card's.
        _sounds.setSpeaker(_project.speaker);
        const auto isOwn = [this](Sfx sfx) {
            return _sounds.speaker() ? _sounds.ownSpeakerSound(sfx) : hasOwnSound(_dir, sfx);
        };
        int own = 0;
        for (int i = 0; i < int(Sfx::kCount); ++i)
            own += isOwn(Sfx(i)) ? 1 : 0;
        canvas::text(_screen, x, y,
                     text::format(_sounds.speaker() ? "%d of %d the game's own (PC Speaker); click plays"
                                                    : "%d of %d the game's own; click plays",
                                  own, int(Sfx::kCount)),
                     kLabelColour);
        y += kRowH + 2;
        list(int(Sfx::kCount), [&](int i, int ry) {
            const Sfx sfx = Sfx(i);
            row(x, ry, w, sfxName(sfx), isOwn(sfx) ? "The game's" : "The engine's", [this, sfx] {
                _sounds.play(sfx);
                message(std::string("Played ") + sfxName(sfx));
            });
        });
    } else {
        const std::vector<std::string> music = musicFiles();
        canvas::text(_screen, x, y, music.empty() ? "No music in music/" : "Click plays, or stops", kLabelColour);
        y += kRowH + 2;
        list(int(music.size()), [&](int i, int ry) {
            const std::string &file = music[size_t(i)];
            const bool playing = _sounds.playing() == file;
            row(x, ry, w, file, playing ? "Playing" : "", [this, file, playing] {
                _sounds.music(playing ? "" : file);
                message(playing ? "Stopped " + file : "Playing " + file);
            });
        });
    }
}

void Editor::drawGroups(int x, int y, int w, int h) {
    const int foot = y + h;
    const std::vector<TileGroup> &groups = _art.tiles().groups;
    canvas::text(_screen, x, y, "Tile Groups", kYellow);
    canvas::text(_screen, x + 72, y, text::format("%d made", int(groups.size())), kLabelColour);
    y += kRowH + 2;
    const auto askNew = [this] {
        typeInto("The new group's name", "", [this](const std::string &name) {
            if (addGroup(name) >= 0)
                setBrushGroup(_groupShown);
        });
    };
    if (groups.empty()) {
        for (const std::string &line :
             wrapText("A group is tiles that go together, such as a ground's top, edges and inside. Painted with, "
                      "each place is given the tile of the first rule its neighbours fit.",
                      w / font::kAdvance)) {
            canvas::text(_screen, x, y, line, kLabelColour);
            y += kRowH;
        }
        button(x, y + 4, 80, "New Group", false, askNew);
        return;
    }
    _groupShown = std::clamp(_groupShown, 0, int(groups.size()) - 1);
    const int index = _groupShown;
    const TileGroup &group = groups[size_t(index)];
    const int count = int(groups.size());
    y = row(
        x, y, w, "Group", group.name,
        [this, count] {
            _groupShown = (_groupShown + 1) % count;
            _ruleShown = _rulesTop = 0;
        },
        [this, count] {
            _groupShown = (_groupShown + count - 1) % count;
            _ruleShown = _rulesTop = 0;
        });
    y += 2;
    button(x, y, 30, "New", false, askNew);
    button(x + 32, y, 46, "Rename", false, [this, index, name = group.name] {
        typeInto("The group's name", name, [this, index](const std::string &typed) {
            TileGroup changed = _art.tiles().groups[size_t(index)];
            changed.name = text::trim(typed);
            if (setGroup(index, changed))
                message("Renamed the group " + changed.name);
        });
    });
    button(x + 80, y, 46, "Delete", false, [this, index, name = group.name] {
        confirm("Delete the group " + name + "? The level's tiles stay as they are.",
                {{"Delete", [this, index] { deleteGroup(index); }}, {"Keep", [] {}}});
    });
    button(x + 128, y, w - 128, "Paint", _brushGroup == index, [this, index] {
        setBrushGroup(_brushGroup == index ? -1 : index);
        if (_brushGroup < 0)
            message("Painting with tiles");
    });
    y += kRowH + 5;
    std::string joins;
    for (const uint16_t t : group.joins)
        joins += (joins.empty() ? "" : " ") + std::to_string(t);
    y = row(x, y, w, "Joins", joins.empty() ? "None" : joins, [this, index, joins] {
        typeInto("Tiles that count as the group's beside it (numbers, spaces between)", joins,
                 [this, index](const std::string &text) {
                     TileGroup changed = _art.tiles().groups[size_t(index)];
                     if (!parseTileNumbers(text, changed.joins))
                         return;
                     setGroup(index, changed);
                 });
    });
    y = row(x, y, w, "Level's Edge", group.openEdge ? "Open" : "The Group's", [this, index] {
        TileGroup changed = _art.tiles().groups[size_t(index)];
        changed.openEdge = !changed.openEdge;
        setGroup(index, changed);
    });
    std::string letters;
    for (const TileCondition &c : group.conditions)
        letters += (letters.empty() ? "" : "; ") + std::string(1, c.letter) + "=" + writeCondition(c);
    y = row(x, y, w, "Letters", letters.empty() ? "None" : letters, [this, index, letters] {
        typeInto("What the rules' letters ask of a neighbour: A=tile 15; B=group Pole; C=solid; D=empty", letters,
                 [this, index](const std::string &text) {
                     TileGroup changed = _art.tiles().groups[size_t(index)];
                     if (!parseLetters(text, changed.conditions))
                         return;
                     // A letter no longer there asks nothing: its neighbours are either way.
                     bool cleared = false;
                     for (TileRule &rule : changed.rules)
                         for (char &c : rule.asks)
                             if (c != 0 && !changed.condition(c)) {
                                 c = 0;
                                 cleared = true;
                             }
                     if (setGroup(index, changed) && cleared)
                         message("The rules' letters taken away are either way now");
                 });
    });
    y += 3;
    canvas::text(_screen, x, y, "Rules, the first that fits:", kLabelColour);
    y += kRowH + 1;
    // Each rule: its neighbours small, then its tiles; clicked, it's the one edited below.
    constexpr int kRuleH = 18;
    constexpr int kRuleBoxH = 84;
    const int rules = int(group.rules.size());
    const int shown = std::max(1, (foot - kRuleBoxH - y) / kRuleH);
    _panelPage = shown;
    _ruleShown = std::clamp(_ruleShown, 0, std::max(0, rules - 1));
    _rulesTop = std::clamp(_rulesTop, 0, std::max(0, rules - shown));
    for (int r = _rulesTop; r < rules && r < _rulesTop + shown; ++r) {
        const TileRule &rule = group.rules[size_t(r)];
        const bool hover = _mouseX >= x && _mouseY >= y && _mouseX < x + w && _mouseY < y + kRuleH;
        if (r == _ruleShown || hover)
            canvas::fill(_screen, x, y, w, kRuleH - 1, r == _ruleShown ? kButtonOn : kButtonColour);
        for (int cell = 0; cell < 9; ++cell) {
            const int bit = kRuleCells[cell];
            const char letter = bit == 0 ? 0 : rule.asks[size_t(bitIndex(uint8_t(bit)))];
            const Color c = bit == 0                  ? kWhite
                            : letter != 0             ? (letter <= 'Z' ? Color{85, 255, 255} : Color{170, 0, 170})
                            : (rule.same & bit) != 0  ? Color{85, 255, 85}
                            : (rule.other & bit) != 0 ? Color{170, 0, 0}
                                                      : Color{96, 96, 112};
            canvas::fill(_screen, x + 2 + (cell % 3) * 5, y + 1 + (cell / 3) * 5, 4, 4, c);
        }
        int tx = x + 22;
        for (size_t i = 0; i < rule.tiles.size(); ++i) {
            if (tx + kTileSize > x + w - 14) {
                canvas::text(_screen, tx, y + 4, text::format("+%d", int(rule.tiles.size() - i)), kLabelColour);
                break;
            }
            drawTile(_screen, _art.tiles(), rule.tiles[i], tx, y);
            tx += kTileSize + 1;
        }
        _buttons.push_back({x, y, w, kRuleH - 1, [this, r] { _ruleShown = r; }, {}});
        y += kRuleH;
    }
    if (rules > shown)
        canvas::text(_screen, x, y,
                     text::format("Rules %d-%d of %d", _rulesTop + 1, std::min(rules, _rulesTop + shown), rules),
                     kLabelColour);
    drawRule(x, foot - kRuleBoxH, index, _ruleShown);
}

void Editor::drawRule(int x, int y, int index, int r) {
    const TileGroup &group = _art.tiles().groups[size_t(index)];
    const int rules = int(group.rules.size());
    // Changes the rule's copy and gives the group it, as one change.
    const auto change = [this, index](const std::function<void(TileGroup &)> &how) {
        TileGroup changed = _art.tiles().groups[size_t(index)];
        how(changed);
        setGroup(index, changed);
    };
    button(x, y, 40, "Add", false, [this, change, r, index] {
        const uint16_t tile = uint16_t(std::clamp(_tileShown, 1, std::max(1, _art.tiles().count() - 1)));
        change([&](TileGroup &g) {
            const size_t at = g.rules.empty() ? 0 : size_t(r) + 1;
            g.rules.insert(g.rules.begin() + std::ptrdiff_t(at), TileRule{0, 0, {tile}});
        });
        _ruleShown = std::min(r + 1, int(_art.tiles().groups[size_t(index)].rules.size()) - 1);
    });
    if (rules == 0)
        return;
    const TileRule &rule = group.rules[size_t(r)];
    button(x + 42, y, 46, "Delete", false, [this, change, r] {
        change([&](TileGroup &g) { g.rules.erase(g.rules.begin() + r); });
        _ruleShown = std::max(0, r - 1);
    });
    button(x + 90, y, 38, "Up", false, [this, change, r] {
        if (r == 0)
            return;
        change([&](TileGroup &g) { std::swap(g.rules[size_t(r)], g.rules[size_t(r) - 1]); });
        _ruleShown = r - 1;
    });
    button(x + 130, y, 42, "Down", false, [this, change, r, rules] {
        if (r + 1 >= rules)
            return;
        change([&](TileGroup &g) { std::swap(g.rules[size_t(r)], g.rules[size_t(r) + 1]); });
        _ruleShown = r + 1;
    });
    y += kRowH + 6;
    // Its neighbours, round its first tile: a click goes from the group's to not to either, a right-click back.
    constexpr int kCellSize = 17;
    for (int cell = 0; cell < 9; ++cell) {
        const int cx = x + (cell % 3) * kCellSize;
        const int cy = y + (cell / 3) * kCellSize;
        const uint8_t bit = kRuleCells[cell];
        if (bit == 0) {
            canvas::fill(_screen, cx, cy, kTileSize, kTileSize, kBlack);
            drawTile(_screen, _art.tiles(), rule.tiles.empty() ? 0 : rule.tiles.front(), cx, cy);
            continue;
        }
        const bool same = (rule.same & bit) != 0;
        const bool other = (rule.other & bit) != 0;
        const size_t at = size_t(bitIndex(bit));
        const char letter = rule.asks[at];
        canvas::fill(_screen, cx, cy, kTileSize, kTileSize,
                     letter != 0 ? Color{30, 110, 130}
                     : same      ? Color{40, 150, 40}
                     : other     ? Color{120, 30, 30}
                                 : kButtonColour);
        const std::string shown = letter == 0     ? (same    ? "G"
                                                     : other ? "x"
                                                             : "?")
                                  : letter <= 'Z' ? std::string(1, letter)
                                                  : std::string("!") + char(letter - 'a' + 'A');
        canvas::text(_screen, cx + (shown.size() > 1 ? 2 : 5), cy + 4, shown, kTextColour);
        const auto turn = [change, r, bit, at](int by) {
            change([&](TileGroup &g) {
                TileRule &t = g.rules[size_t(r)];
                // Either, the group's, not, then each letter the group has and its not, in turn.
                std::vector<char> states = {0, '1', '0'};
                for (const TileCondition &c : g.conditions) {
                    states.push_back(c.letter);
                    states.push_back(char(c.letter - 'A' + 'a'));
                }
                const char now = t.asks[at] != 0        ? t.asks[at]
                                 : (t.same & bit) != 0  ? '1'
                                 : (t.other & bit) != 0 ? '0'
                                                        : 0;
                const auto it = std::find(states.begin(), states.end(), now);
                const int count = int(states.size());
                const int i = it == states.end() ? 0 : int(it - states.begin());
                const char next = states[size_t(((i + by) % count + count) % count)];
                t.same = uint8_t(next == '1' ? t.same | bit : t.same & ~bit);
                t.other = uint8_t(next == '0' ? t.other | bit : t.other & ~bit);
                t.asks[at] = next == '1' || next == '0' ? 0 : next;
            });
        };
        _buttons.push_back({cx, cy, kTileSize, kTileSize, [turn] { turn(1); }, [turn] { turn(-1); }});
    }
    const int rx = x + 3 * kCellSize + 4;
    const int rw = kPanelW - 8 - (rx - x);
    std::string tiles;
    for (const uint16_t t : rule.tiles)
        tiles += (tiles.empty() ? "" : " ") + std::to_string(t);
    // With letters, A is as the Letters row says and !A not.
    const bool letters = !group.conditions.empty();
    canvas::text(_screen, rx, y, letters ? "G: group's; x: not" : "G: the group's", kLabelColour);
    canvas::text(_screen, rx, y + kRowH, letters ? "?: any; A: Letters" : "x: not; ?: either", kLabelColour);
    row(x, y + 3 * kCellSize + 2, kPanelW - 8, "Tiles", tiles, [this, change, r, tiles] {
        typeInto("The rule's tiles, one picked by the place (numbers, spaces between)", tiles,
                 [this, change, r](const std::string &text) {
                     std::vector<uint16_t> list;
                     if (!parseTileNumbers(text, list))
                         return;
                     if (list.empty()) {
                         message("A rule gives at least one tile");
                         return;
                     }
                     change([&](TileGroup &g) { g.rules[size_t(r)].tiles = list; });
                 });
    });
    button(rx, y + 2 * kRowH + 6, rw, "Brush's Tiles", false, [this, change, r] {
        std::vector<uint16_t> list;
        for (const uint16_t t : _brush)
            if (t != 0)
                list.push_back(t);
        if (list.empty()) {
            message("The brush has no tiles to give the rule");
            return;
        }
        change([&](TileGroup &g) { g.rules[size_t(r)].tiles = list; });
    });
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
        "A              Paint with the tile group shown, or not",
        "I              Draw the tile's pixels (in Art: the frame's)",
        "Arrows         Move the view (Shift: further)",
        "+ -            Zoom in and out, 25% to 400%",
        "G  O  K        Grid; show the objects; the backdrop",
        "T              The story, the ending and the readme",
        "Shift+1, 2     Show the back plane, the front plane",
        "N  V           Minimap; the game's screen at the mouse",
        "R  M           Reach from the mouse; the ruler",
        "Ctrl+Z, Ctrl+Y Undo, redo",
        "Ctrl+C X V     Copy, cut, paste at the mouse",
        "Ctrl+Shift+C V Save as a stamp; the Stamps panel",
        "Ctrl+S         Save the level, and the game's files changed",
        "Ctrl+O         The game's levels",
        "Delete         Delete the region or the chosen objects",
        "F5             Try the level (Shift+F5: from the mouse)",
        "Esc            Back; then leave the editor",
        "",
        "Pixels: D pencil F fill P pick H handle L line B box",
        "O ellipse (Shift: filled) S select T turn, [ ] step.",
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
    // A long question, or one of several lines, wrapped to the screen.
    const std::vector<std::string> lines = wrapText(_confirmText, (kEditorW - 64) / font::kAdvance);
    int widest = 0;
    for (const std::string &line : lines)
        widest = std::max(widest, canvas::textWidth(line));
    const int w = std::max(240, widest + 24);
    const int h = 45 + int(lines.size()) * kRowH;
    const int x = (kEditorW - w) / 2;
    const int y = (kEditorH - h) / 2;
    canvas::panel(_screen, x, y, w, h);
    for (size_t i = 0; i < lines.size(); ++i)
        canvas::text(_screen, x + (w - canvas::textWidth(lines[i])) / 2, y + 10 + int(i) * kRowH, lines[i], kWhite);
    int bx = x + (w - int(_choices.size()) * 74 + 4) / 2;
    for (size_t i = 0; i < _choices.size(); ++i) {
        button(bx, y + h - 26, 70, _choices[i].first, false, [this, i] { choose(i); });
        bx += 74;
    }
}

void Editor::drawTextBox() {
    // Over the level and the panel: the text as typed on the left, and as the game will show it on the right.
    const int x = 4;
    const int y = kMapTop + 2;
    const int w = kEditorW - 8;
    const int h = kMapH - 4;
    canvas::panel(_screen, x, y, w, h);
    const TextEdit &t = _field.edit;
    canvas::text(_screen, x + 8, y + 6, clip(_field.label, kBoxColumns * font::kAdvance), kYellow);
    canvas::text(_screen, x + 8, y + h - kRowH - 4,
                 text::format("%d of %d characters. Enter: new line; Ctrl+Enter: done; Esc: cancel; Ctrl+F: find",
                              int(t.text().size()), int(kMaxTyped)),
                 kLabelColour);
    // The lines typed, scrolled to keep the cursor in sight.
    const Region area = boxText();
    const int textX = area.x;
    const int textY = area.y;
    const int rows = boxRows();
    const std::vector<size_t> starts = t.lineStarts(kBoxColumns);
    int line = 0;
    int column = 0;
    t.cursorAt(kBoxColumns, line, column);
    _field.top = std::clamp(_field.top, std::max(0, line - rows + 1), line);
    canvas::fill(_screen, textX - 3, textY - 2, kBoxColumns * font::kAdvance + 6, rows * kRowH + 3, kBlack);
    for (int i = _field.top; i < int(starts.size()) && i < _field.top + rows; ++i) {
        const size_t from = starts[size_t(i)];
        const size_t to = size_t(i) + 1 < starts.size() ? starts[size_t(i) + 1] : t.text().size();
        std::string shown = t.text().substr(from, to - from);
        if (!shown.empty() && shown.back() == '\n')
            shown.pop_back();
        const int ly = textY + (i - _field.top) * kRowH;
        drawSelected(t, kBoxColumns, i, textX, ly);
        canvas::text(_screen, textX, ly, shown, kWhite);
        // A line that ends in a line break says so, faintly.
        if (to > from && t.text()[to - 1] == '\n')
            canvas::text(_screen, textX + canvas::textWidth(shown), ly, "~", kLabelColour);
    }
    if (_sys.getMillis() / 400 % 2 == 0)
        canvas::fill(_screen, textX + column * font::kAdvance - 1, textY + (line - _field.top) * kRowH - 1, 1, kRowH,
                     kYellow);
    if (int(starts.size()) > rows)
        canvas::text(_screen, textX, textY + rows * kRowH + 2,
                     text::format("Lines %d-%d of %d", _field.top + 1, std::min(int(starts.size()), _field.top + rows),
                                  int(starts.size())),
                     kLabelColour);
    // As the game shows it: wrapped at its columns, the page the cursor is on, as its window draws it.
    const int previewX = textX + kBoxColumns * font::kAdvance + 16;
    const std::vector<std::string> wrapped = wrapWords(t.text(), kMessageColumns);
    const int before = int(wrapWords(t.text().substr(0, t.cursor()) + "x", kMessageColumns).size());
    const int page = std::clamp((before - 1) / kMessageLines, 0, messagePages(wrapped.size()) - 1);
    canvas::text(_screen, previewX, y + 6,
                 text::format("As a sign shows it: page %d of %d", page + 1, messagePages(wrapped.size())), kYellow);
    const std::vector<std::string> shown = messagePage(wrapped, page);
    const int pw = kMessageColumns * font::kAdvance + 20;
    const int ph = int(shown.size()) * font::kLineHeight + 16;
    canvas::panel(_screen, previewX - 4, textY - 2, pw, ph);
    for (size_t i = 0; i < shown.size(); ++i)
        canvas::text(_screen, previewX + 6, textY + 7 + int(i) * font::kLineHeight, shown[i], kWhite);
}

void Editor::drawSelected(const TextEdit &t, int columns, int line, int x, int y) {
    int first = 0;
    int last = 0;
    if (t.selectedColumns(columns, line, first, last))
        canvas::fill(_screen, x + first * font::kAdvance, y - 1, (last - first) * font::kAdvance, kRowH, kSelectColour);
}

Editor::Region Editor::boxText() const {
    // In the box drawTextBox draws over the level and the panel, below its label.
    return {12, kMapTop + 8 + 2 * kRowH, kBoxColumns * font::kAdvance, boxRows() * kRowH};
}

int Editor::boxRows() const {
    return (kMapH - 4 - 5 * kRowH) / kRowH;
}

void Editor::drawStatus() {
    const int y = kEditorH - kStatusH;
    canvas::fill(_screen, 0, y, kEditorW, kStatusH, kPanelColour);
    if (_finding && findIn()) {
        const int tx = canvas::text(_screen, 4, y + 2, "Find: ", kYellow);
        const std::string &text = _findEdit.text();
        int first = 0;
        int last = 0;
        if (_findEdit.selectedColumns(int(kMaxTyped) + 1, 0, first, last))
            canvas::fill(_screen, tx + first * font::kAdvance, y + 1, (last - first) * font::kAdvance, kStatusH - 2,
                         kSelectColour);
        const int end = canvas::text(_screen, tx, y + 2, text, kTextColour);
        canvas::text(_screen, std::max(end + 12, 300), y + 2, "Enter or F3: next; Shift: the one before; Esc: done",
                     kLabelColour);
        int line = 0;
        int column = 0;
        _findEdit.cursorAt(int(kMaxTyped) + 1, line, column);
        if (_sys.getMillis() / 400 % 2 == 0)
            canvas::fill(_screen, tx + column * font::kAdvance - 1, y + 1, 1, kStatusH - 2, kYellow);
        return;
    }
    if (_field.active && !_field.box) {
        // The text scrolled to keep the cursor in sight, '~' at an end where there's more.
        const std::string label = _field.label + ": ";
        const int columns = std::max(4, (kEditorW - 8) / font::kAdvance - int(label.size()) - 1);
        // In characters, as the font draws them, not bytes: where each starts.
        const TextEdit &t = _field.edit;
        const std::string &text = t.text();
        std::vector<size_t> starts;
        for (size_t at = 0; at < text.size(); ++at)
            if ((uint8_t(text[at]) & 0xc0) != 0x80)
                starts.push_back(at);
        const int count = int(starts.size());
        const auto byteOf = [&](int column) { return column < count ? starts[size_t(column)] : text.size(); };
        const int one = int(kMaxTyped) + 1;
        int line = 0;
        int cursor = 0;
        t.cursorAt(one, line, cursor);
        _field.top = std::clamp(_field.top, std::max(0, cursor - columns + 2), std::max(0, cursor - 1));
        const int top = _field.top;
        std::string shown = text.substr(byteOf(top), byteOf(top + columns) - byteOf(top));
        if (top + columns < count)
            shown = shown.substr(0, byteOf(top + columns - 1) - byteOf(top)) + "~";
        if (top > 0)
            shown = "~" + shown.substr(byteOf(top + 1) - byteOf(top));
        const int tx = canvas::text(_screen, 4, y + 2, label, kYellow);
        int first = 0;
        int last = 0;
        if (t.selectedColumns(one, 0, first, last)) {
            first = std::max(first, top) - top;
            last = std::min(last, top + columns) - top;
            if (last > first)
                canvas::fill(_screen, tx + first * font::kAdvance, y + 1, (last - first) * font::kAdvance, kStatusH - 2,
                             kSelectColour);
        }
        canvas::text(_screen, tx, y + 2, shown, kTextColour);
        if (_sys.getMillis() / 400 % 2 == 0)
            canvas::fill(_screen, tx + (cursor - top) * font::kAdvance - 1, y + 1, 1, kStatusH - 2, kYellow);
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
    Camera shaken = _testCamera;
    int dx = 0;
    int dy = 0;
    shakeOffset(*_test, dx, dy);
    shaken.x += dx;
    shaken.y += dy;
    drawWorld(s, *_test, _art, shaken);
    drawScoreBox(s, *_test, _art);
    drawBossBar(s, *_test, _testCamera);
    drawWordStrip(s, *_test);
    if (!_testMessage.empty()) {
        const std::vector<std::string> lines = messagePage(wrapWords(_testMessage, kMessageColumns), _testPage);
        const int w = kMessageColumns * font::kAdvance + 20;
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
    const std::string foot = _recording ? "Recording a demo: F9 saves it, Esc saves it and goes back"
                             : !_testNotice.empty()
                                 ? _testNotice
                                 : "Trying the level: Esc goes back to the editor, F9 records a demo";
    canvas::shadowText(_screen, 4, kEditorH - 12, foot, _recording ? kYellow : kWhite);
}

} // namespace reluva::platformer
