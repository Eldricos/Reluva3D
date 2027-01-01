// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's views: the map from above on its grid, and in 3D.

#include "engines/strata/editor/editor.h"

#include "engines/strata/editor/checks.h"

#include "engines/strata/game/things.h"
#include "engines/strata/world/specials.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

namespace reluva::strata {

namespace {

constexpr Rgba kSolid{230, 232, 236, 255};
constexpr Rgba kOpening{110, 120, 132, 255};
constexpr Rgba kSpecialWall{80, 220, 255, 255};
constexpr Rgba kSelected{255, 150, 40, 255};
constexpr Rgba kHover{255, 235, 90, 255};
constexpr Rgba kLinked{255, 110, 200, 255};
// The selection's first this many show their links: past it, a frame would take each one's search of the map.
constexpr size_t kMostLinked = 16;
// A drag shows the lengths of this many of the walls it stretches at most: past it they'd hide the map.
constexpr size_t kMostMeasured = 24;

// A length, to a tenth where it isn't whole.
std::string lengthText(float v) {
    char buf[32];
    if (std::fabs(v - std::round(v)) < 0.05f)
        std::snprintf(buf, sizeof buf, "%d", int(std::round(v)));
    else
        std::snprintf(buf, sizeof buf, "%.1f", double(v));
    return buf;
}

// How long a to b is, and its direction in whole degrees: 0 east, 90 north, as the map's axes go.
std::string measured(Vec2 a, Vec2 b) {
    int degrees = int(std::round(angleOf(b - a) * 180.0f / kPi));
    degrees = (degrees % 360 + 360) % 360;
    return lengthText(length(b - a)) + " at " + std::to_string(degrees) + " degrees";
}

std::string describe(const Pick &p, const Level &level, const TextureSet &textures, const ThingCatalog &things) {
    switch (p.kind) {
    case Pick::kNothing:
        return "";
    case Pick::kFloor:
    case Pick::kCeiling: {
        const Sector &s = level.sectors[size_t(p.index)];
        const bool floor = p.kind == Pick::kFloor;
        return "Sector " + std::to_string(p.index) + (floor ? " floor " : " ceiling ") +
               std::to_string(int(floor ? s.floorZ : s.ceilZ)) + ", " + textures.name(floor ? s.floorTex : s.ceilTex) +
               ", light " + std::to_string(s.light);
    }
    case Pick::kSprite: {
        const Thing &t = level.things[size_t(p.index - 1)];
        const int d = things.find(t.type);
        return "Thing " + std::to_string(p.index - 1) + ", " + (d == kNone ? t.type : things[d].label);
    }
    default: {
        const Wall &w = level.walls[size_t(p.index)];
        const Side &side = p.backSide ? w.backSide : w.frontSide;
        const char *part = p.kind == Pick::kUpper ? "upper" : p.kind == Pick::kLower ? "lower" : "middle";
        const int tex = p.kind == Pick::kUpper ? side.upper : p.kind == Pick::kLower ? side.lower : side.middle;
        return "Wall " + std::to_string(p.index) + (p.backSide ? " back " : " ") + part + ", " + textures.name(tex) +
               ", offset " + std::to_string(int(side.offsetX)) + ", " + std::to_string(int(side.offsetY));
    }
    }
}

} // namespace

void Editor::draw(Surface &screen) {
    _canvas.target(screen);
    _w = screen.w;
    _h = screen.h;
    _u = float(_h) / 800.0f;
    _toolbarH = int(40 * _u);
    _panelW = int(340 * _u);
    _statusH = int(28 * _u);
    _nextHits.clear();
    if (_scripting) {
        // Popups turn typing off as they close: the page turns it on again.
        if (_popup != Popup::kNone) {
            _scriptInput = false;
        } else if (!_scriptInput && !_typing) {
            _sys.setTextInput(true);
            _scriptInput = true;
        }
        drawScript();
        drawToolbar();
        drawStatus();
        drawPopup();
        _hits = std::move(_nextHits);
        return;
    }
    if (_3d)
        draw3D();
    else
        drawMap();
    const size_t panelFrom = _nextHits.size();
    drawPanel();
    // The panel's lines scrolled out of it can't be clicked.
    _nextHits.erase(std::remove_if(_nextHits.begin() + long(panelFrom), _nextHits.end(),
                                   [this](const Hit &h) { return h.y < _toolbarH || h.y + h.h > _h - _statusH; }),
                    _nextHits.end());
    drawToolbar();
    drawStatus();
    drawPopup();
    _hits = std::move(_nextHits);
}

void Editor::drawGrid() {
    Canvas &c = _canvas;
    const int right = _w - _panelW;
    const int bottom = _h - _statusH;
    // The grid as fine as it's drawn: never closer than 6 pixels.
    float step = float(_grid);
    while (step * _zoom < 6)
        step *= 2;
    const Vec2 a = toMap(0, float(bottom));
    const Vec2 b = toMap(float(right), float(_toolbarH));
    for (float x = std::floor(a.x / step) * step; x <= b.x; x += step) {
        const float sx = toScreen({x, 0}).x;
        const bool major = std::fmod(std::fabs(x), step * 8) < 0.5f;
        c.fill(int(sx), _toolbarH, 1, bottom - _toolbarH,
               x == 0  ? Rgba{60, 90, 110, 255}
               : major ? Rgba{38, 46, 56, 255}
                       : Rgba{26, 31, 38, 255});
    }
    for (float y = std::floor(a.y / step) * step; y <= b.y; y += step) {
        const float sy = toScreen({0, y}).y;
        const bool major = std::fmod(std::fabs(y), step * 8) < 0.5f;
        c.fill(0, int(sy), right, 1,
               y == 0  ? Rgba{60, 90, 110, 255}
               : major ? Rgba{38, 46, 56, 255}
                       : Rgba{26, 31, 38, 255});
    }
}

void Editor::drawTracing() {
    if (!_tracing.shown || _tracingImage.w == 0)
        return;
    const Vec2 corner = toScreen({_tracing.left, _tracing.top});
    _canvas.image(_tracingImage, corner.x, corner.y, _tracing.scale * _zoom, _tracing.opacity * 255 / 100, 0, _toolbarH,
                  _w - _panelW, _h - _statusH - _toolbarH);
}

void Editor::drawThing(const Thing &t, bool selected, bool hover) {
    Canvas &c = _canvas;
    const int def = _content.things.find(t.type);
    const Vec2 p = toScreen(t.pos);
    float r = 16;
    Rgba colour{170, 170, 170, 255};
    if (def != kNone) {
        const ThingDef &d = _content.things[def];
        r = d.radius;
        switch (d.kind) {
        case ThingKind::kPlayerStart:
            colour = {80, 255, 110, 255};
            break;
        case ThingKind::kTeleportDest:
            colour = {200, 110, 255, 255};
            break;
        case ThingKind::kMonster:
            colour = {255, 80, 70, 255};
            break;
        case ThingKind::kPickup:
            colour = d.pickup == Pickup::kKey ? Rgba{255, 230, 80, 255} : Rgba{90, 170, 255, 255};
            break;
        case ThingKind::kTerminal:
        case ThingKind::kCharacter:
            colour = {90, 255, 200, 255};
            break;
        case ThingKind::kStation:
            colour = {90, 170, 255, 255};
            break;
        default:
            break;
        }
    } else {
        colour = {255, 0, 255, 255};
    }
    const float sr = std::max(4.0f, r * _zoom);
    if (p.x < -sr || p.y < -sr || p.x > float(_w) + sr || p.y > float(_h) + sr)
        return;
    if (def != kNone && sr >= 14) {
        const SpriteFrame &f = _content.sprites.get(_content.things[def].editorFrame);
        const float scale = std::min(sr * 1.8f / float(std::max(1, f.h)), sr * 1.8f / float(std::max(1, f.w)));
        c.sprite(f, _content.palette, int(p.x), int(p.y + float(f.h) * scale / 2 - float(f.h - f.originY) * scale),
                 scale);
    }
    const Rgba ring = selected ? kSelected : hover ? kHover : colour;
    c.disc(p.x, p.y, sr, ring, true);
    if (selected || hover)
        c.disc(p.x, p.y, sr - 1, ring, true);
    if (sr < 14)
        c.disc(p.x, p.y, std::max(2.0f, sr * 0.45f), colour, false);
    const Vec2 dir = direction(radians(t.angle));
    c.line(p.x, p.y, p.x + dir.x * sr * 1.3f, p.y - dir.y * sr * 1.3f, ring);
}

void Editor::drawMap() {
    Canvas &c = _canvas;
    const int right = _w - _panelW;
    const int bottom = _h - _statusH;
    c.fill(0, _toolbarH, right, bottom - _toolbarH, {14, 17, 21, 255});
    drawGrid();
    drawTracing();
    const int hover = _drag.active || _popup != Popup::kNone ? kNone : hovered();

    // Sectors selected or under the mouse, filled a row at a time between their walls' crossings.
    auto fillSector = [&](int s, Rgba colour) {
        const Sector &sec = _level.sectors[size_t(s)];
        if (sec.bounds.empty())
            return;
        const Vec2 top = toScreen({sec.bounds.min.x, sec.bounds.max.y});
        const Vec2 bot = toScreen({sec.bounds.max.x, sec.bounds.min.y});
        const int y0 = std::max(_toolbarH, int(top.y));
        const int y1 = std::min(bottom, int(bot.y) + 1);
        std::vector<float> xs;
        for (int sy = y0; sy < y1; ++sy) {
            const float my = toMap(0, float(sy) + 0.5f).y;
            xs.clear();
            for (int wi : sec.walls) {
                const Wall &w = _level.walls[size_t(wi)];
                if (w.front == s && w.back == s)
                    continue;
                const Vec2 a = _level.start(w);
                const Vec2 b = _level.end(w);
                if ((a.y <= my) == (b.y <= my))
                    continue;
                xs.push_back(a.x + (my - a.y) / (b.y - a.y) * (b.x - a.x));
            }
            std::stable_sort(xs.begin(), xs.end());
            for (size_t i = 0; i + 1 < xs.size(); i += 2) {
                const int sx0 = std::max(0, int(toScreen({xs[i], 0}).x));
                const int sx1 = std::min(right, int(toScreen({xs[i + 1], 0}).x));
                if (sx1 > sx0)
                    c.fill(sx0, sy, sx1 - sx0, 1, colour);
            }
        }
    };
    if (_mode == Mode::kSectors) {
        for (int s : _selection)
            fillSector(s, {255, 150, 40, 60});
        if (hover != kNone && !_selection.contains(hover))
            fillSector(hover, {255, 235, 90, 40});
    }

    // Walls, and in Walls mode which way each faces.
    for (size_t i = 0; i < _level.walls.size(); ++i) {
        const Wall &w = _level.walls[i];
        const Vec2 a = toScreen(_level.start(w));
        const Vec2 b = toScreen(_level.end(w));
        Rgba colour = w.twoSided() ? kOpening : kSolid;
        if (w.special)
            colour = kSpecialWall;
        bool thick = false;
        if (_mode == Mode::kWalls && _selection.contains(int(i))) {
            colour = kSelected;
            thick = true;
        } else if (_mode == Mode::kWalls && hover == int(i)) {
            colour = kHover;
            thick = true;
        } else if (_mode == Mode::kSectors && (_selection.contains(w.front) || _selection.contains(w.back))) {
            colour = kSelected;
        }
        c.line(a.x, a.y, b.x, b.y, colour);
        if (thick) {
            c.line(a.x + 1, a.y, b.x + 1, b.y, colour);
            c.line(a.x, a.y + 1, b.x, b.y + 1, colour);
        }
        if (_mode == Mode::kWalls && _zoom > 0.15f) {
            // The front is on the left, going from the first vertex to the second.
            const Vec2 mid = (a + b) * 0.5f;
            const Vec2 d = normalized(b - a);
            const Vec2 n{d.y, -d.x}; // left of the wall, with the screen's y downward
            c.line(mid.x, mid.y, mid.x + n.x * 7 * _u, mid.y + n.y * 7 * _u, colour);
        }
    }

    // Vertices.
    if (_mode == Mode::kVertices || _zoom > 0.4f) {
        const int size = _mode == Mode::kVertices ? int(3 * _u) + 1 : 1;
        for (size_t i = 0; i < _level.vertices.size(); ++i) {
            const Vec2 p = toScreen(_level.vertices[i]);
            Rgba colour{140, 200, 255, 255};
            int s = size;
            if (_mode == Mode::kVertices && _selection.contains(int(i))) {
                colour = kSelected;
                s += 1;
            } else if (_mode == Mode::kVertices && hover == int(i)) {
                colour = kHover;
                s += 1;
            }
            c.fill(int(p.x) - s, int(p.y) - s, s * 2 + 1, s * 2 + 1, colour);
        }
    }

    // Things.
    for (size_t i = 0; i < _level.things.size(); ++i)
        if (shown(_level.things[i]))
            drawThing(_level.things[i], _mode == Mode::kThings && _selection.contains(int(i)),
                      _mode == Mode::kThings && hover == int(i));

    // What the selection and what's under the mouse reach by their tags, or are reached by, a line to each.
    const Problem::Where linkFrom = _mode == Mode::kWalls     ? Problem::Where::kWall
                                    : _mode == Mode::kSectors ? Problem::Where::kSector
                                    : _mode == Mode::kThings  ? Problem::Where::kThing
                                                              : Problem::Where::kMap;
    if (linkFrom != Problem::Where::kMap) {
        std::vector<int> from;
        for (int i : _selection)
            if (from.size() < kMostLinked)
                from.push_back(i);
        if (hover != kNone && !_selection.contains(hover))
            from.push_back(hover);
        const auto sectorAt = [&](int s) {
            const Box &b = _level.sectors[size_t(s)].bounds;
            return (b.min + b.max) * 0.5f;
        };
        const auto wallAt = [&](int w) {
            return (_level.start(_level.walls[size_t(w)]) + _level.end(_level.walls[size_t(w)])) * 0.5f;
        };
        for (int i : from) {
            const TagLinks links = tagLinks(_level, _content.things, linkFrom, i);
            const Vec2 a = toScreen(linkFrom == Problem::Where::kWall     ? wallAt(i)
                                    : linkFrom == Problem::Where::kSector ? sectorAt(i)
                                                                          : _level.things[size_t(i)].pos);
            const auto lineTo = [&](Vec2 p) {
                const Vec2 b = toScreen(p);
                c.line(a.x, a.y, b.x, b.y, kLinked);
            };
            for (int s : links.sectors) {
                fillSector(s, {kLinked.r, kLinked.g, kLinked.b, 50});
                lineTo(sectorAt(s));
            }
            for (int w : links.walls) {
                const Vec2 p = toScreen(_level.start(_level.walls[size_t(w)]));
                const Vec2 q = toScreen(_level.end(_level.walls[size_t(w)]));
                c.line(p.x, p.y, q.x, q.y, kLinked);
                c.line(p.x + 1, p.y, q.x + 1, q.y, kLinked);
                c.line(p.x, p.y + 1, q.x, q.y + 1, kLinked);
                lineTo(wallAt(w));
            }
            for (int t : links.things) {
                if (!shown(_level.things[size_t(t)]))
                    continue;
                const Vec2 p = toScreen(_level.things[size_t(t)].pos);
                const int r = int(10 * _u) + 2;
                c.frame(int(p.x) - r, int(p.y) - r, r * 2 + 1, r * 2 + 1, kLinked, 1);
                lineTo(_level.things[size_t(t)].pos);
            }
        }
    }

    // The 3D view's camera.
    {
        const Vec2 p = toScreen(_camera.pos);
        const Vec2 d = direction(_camera.angle);
        const Vec2 l = direction(_camera.angle + 0.6f);
        const Vec2 r = direction(_camera.angle - 0.6f);
        const float len = 22 * _u;
        const Rgba col{255, 120, 255, 200};
        c.line(p.x, p.y, p.x + l.x * len, p.y - l.y * len, col);
        c.line(p.x, p.y, p.x + r.x * len, p.y - r.y * len, col);
        c.line(p.x, p.y, p.x + d.x * len * 0.6f, p.y - d.y * len * 0.6f, col);
    }

    // What's being drawn.
    const Vec2 cur = toScreen(snapped(_cursor));
    if (_tool == Tool::kPolygon) {
        for (size_t i = 0; i < _polygon.size(); ++i) {
            const Vec2 a = toScreen(_polygon[i]);
            const Vec2 b = i + 1 < _polygon.size() ? toScreen(_polygon[i + 1]) : cur;
            c.line(a.x, a.y, b.x, b.y, {120, 255, 140, 255});
            c.fill(int(a.x) - 3, int(a.y) - 3, 7, 7, {120, 255, 140, 255});
        }
        if (_polygon.size() >= 3) {
            const Vec2 a = toScreen(_polygon[0]);
            c.line(cur.x, cur.y, a.x, a.y, {120, 255, 140, 90});
        }
        if (!_polygon.empty()) {
            const Vec2 a = toScreen(_polygon.back());
            c.shadowed(int((a.x + cur.x) / 2) + 6, int((a.y + cur.y) / 2) + 6,
                       measured(_polygon.back(), snapped(_cursor)), 14 * _u, {255, 255, 255, 255});
        }
    }
    if ((_tool == Tool::kMeasure || _tool == Tool::kCut) && _measure) {
        const Vec2 a = toScreen(_measure->first);
        const Vec2 b = toScreen(_measure->second);
        const Rgba col = _tool == Tool::kCut ? Rgba{255, 110, 200, 255} : Rgba{255, 200, 90, 255};
        c.line(a.x, a.y, b.x, b.y, col);
        c.fill(int(a.x) - 2, int(a.y) - 2, 5, 5, col);
        c.fill(int(b.x) - 2, int(b.y) - 2, 5, 5, col);
        c.shadowed(int(b.x) + 8, int(b.y) + 8, measured(_measure->first, _measure->second), 14 * _u,
                   {255, 255, 255, 255});
    }
    // The walls a drag stretches, each with its length: those with one end moved, as the others keep theirs.
    if (_drag.active && !_drag.box && _drag.moved && !_drag.vertices.empty()) {
        const std::set<int> moved(_drag.vertices.begin(), _drag.vertices.end());
        size_t shownLengths = 0;
        for (const Wall &w : _level.walls) {
            if (moved.contains(w.v1) == moved.contains(w.v2))
                continue;
            if (shownLengths++ == kMostMeasured)
                break;
            const Vec2 a = _level.start(w);
            const Vec2 b = _level.end(w);
            const Vec2 m = toScreen((a + b) * 0.5f);
            c.shadowed(int(m.x) + 4, int(m.y) + 4, lengthText(length(b - a)), 13 * _u, {255, 255, 255, 255});
        }
    }
    if (_drag.active && _drag.box && _tool == Tool::kShape) {
        std::string error;
        const std::vector<Vec2> corners = edit::regularShape(_drag.start, _drag.now, _shapeSides, error);
        for (size_t i = 0; i < corners.size(); ++i) {
            const Vec2 a = toScreen(corners[i]);
            const Vec2 b = toScreen(corners[(i + 1) % corners.size()]);
            c.line(a.x, a.y, b.x, b.y, {120, 255, 140, 255});
        }
        const Vec2 m = toScreen(_drag.start);
        c.fill(int(m.x) - 2, int(m.y) - 2, 5, 5, {120, 255, 140, 255});
        const std::string text = corners.empty() ? error
                                                 : std::to_string(_shapeSides) + " sides, " +
                                                       lengthText(length(_drag.now - _drag.start)) + " to a corner";
        c.shadowed(int(m.x) + 8, int(m.y) + 8, text, 14 * _u, {255, 255, 255, 255});
    } else if (_drag.active && _drag.box) {
        const Vec2 a = toScreen(_drag.start);
        const Vec2 b = toScreen(_drag.now);
        const int x0 = int(std::min(a.x, b.x));
        const int y0 = int(std::min(a.y, b.y));
        const int w = int(std::fabs(b.x - a.x));
        const int h = int(std::fabs(b.y - a.y));
        const bool rect = _tool == Tool::kRectangle;
        c.fill(x0, y0, w, h, rect ? Rgba{120, 255, 140, 40} : Rgba{90, 200, 190, 30});
        c.frame(x0, y0, std::max(1, w), std::max(1, h), rect ? Rgba{120, 255, 140, 255} : Rgba{90, 200, 190, 255}, 1);
        if (rect) {
            const std::string size = std::to_string(int(std::fabs(_drag.now.x - _drag.start.x))) + " x " +
                                     std::to_string(int(std::fabs(_drag.now.y - _drag.start.y)));
            c.shadowed(x0 + 4, y0 + h + 4, size, 14 * _u, {255, 255, 255, 255});
        }
    }
    if (inMapView(int(_mouseX), int(_mouseY)) && _popup == Popup::kNone) {
        const Rgba col{255, 255, 255, 120};
        c.line(cur.x - 6, cur.y, cur.x + 6, cur.y, col);
        c.line(cur.x, cur.y - 6, cur.x, cur.y + 6, col);
    }

    // Under the mouse, in words.
    if (hover != kNone && !_drag.active) {
        std::string what;
        switch (_mode) {
        case Mode::kVertices:
            what = "Vertex " + std::to_string(hover);
            break;
        case Mode::kWalls: {
            const Wall &w = _level.walls[size_t(hover)];
            what = "Wall " + std::to_string(hover) + (w.twoSided() ? ", an opening" : "") +
                   (w.special ? ", " + specialLabel(w.special) : "") + (w.tag ? ", tag " + std::to_string(w.tag) : "");
            break;
        }
        case Mode::kSectors: {
            const Sector &s = _level.sectors[size_t(hover)];
            what = "Sector " + std::to_string(hover) + ": floor " + std::to_string(int(s.floorZ)) + ", ceiling " +
                   std::to_string(int(s.ceilZ)) + ", light " + std::to_string(s.light) +
                   (s.tag ? ", tag " + std::to_string(s.tag) : "");
            break;
        }
        case Mode::kThings: {
            const Thing &t = _level.things[size_t(hover)];
            const int d = _content.things.find(t.type);
            what = (d == kNone ? t.type : _content.things[d].label) + (t.tag ? ", tag " + std::to_string(t.tag) : "");
            break;
        }
        }
        c.shadowed(int(_mouseX) + 16, int(_mouseY) + 14, what, 14 * _u, {255, 255, 255, 255});
    }
}

void Editor::draw3D() {
    Canvas &c = _canvas;
    const int vw = _w - _panelW;
    const int vh = _h - _toolbarH - _statusH;
    const int scale = 2;
    const int fw = vw / scale;
    const int fh = vh / scale;
    if (_frame.w != fw || _frame.h != fh)
        _frame.create(fw, fh, 0);

    // Doors and lifts set off move in a copy of the map, drawn in its place: its things are the map's.
    const Level &shownLevel = _moving ? _moving->level : _level;
    std::vector<SpriteInstance> sprites;
    _thingSectors.resize(_level.things.size(), kNone);
    for (size_t i = 0; i < _level.things.size(); ++i) {
        const Thing &t = _level.things[i];
        const int def = _content.things.find(t.type);
        const int sector = _thingSectors[i] = shownLevel.sectorAt(t.pos, _thingSectors[i]);
        if (sector == kNone || !shown(t))
            continue;
        SpriteInstance s;
        s.pos = t.pos;
        s.sector = sector;
        s.id = uint32_t(i + 1);
        const Sector &sec = shownLevel.sectors[size_t(sector)];
        if (def != kNone) {
            const ThingDef &d = _content.things[def];
            s.frame = &_content.sprites.view(d.editorFrame, viewFrom(t.pos, radians(t.angle), _camera.pos), s.flip);
            s.z = (d.flags & defflag::kHanging) ? sec.ceilZ - d.height : sec.floorZ;
            s.shadow = (d.flags & defflag::kShadow) != 0;
            s.translucent = (d.flags & defflag::kTranslucent) != 0;
        } else {
            s.frame = &_content.sprites.get(t.type);
            s.z = sec.floorZ;
        }
        sprites.push_back(s);
    }
    _camera.sector = shownLevel.sectorAt(_camera.pos, _camera.sector);
    _renderer.render(shownLevel, _camera, sprites, uint32_t(_now * 60 / 1000), _frame);
    c.picture(_frame, _content.palette, 0, _toolbarH, scale, {0, 0, 0, 0});

    // What the mouse (or, looking about, the middle) is over.
    int mx = int(_mouseX);
    int my = int(_mouseY);
    if (_looking) {
        mx = vw / 2;
        my = _toolbarH + vh / 2;
    }
    _pick = {};
    if (inMapView(mx, my) && _popup == Popup::kNone)
        _pick = _renderer.pick(mx / scale, (my - _toolbarH) / scale);
    if (_looking) {
        const Rgba col{255, 255, 255, 200};
        c.line(float(mx - 8), float(my), float(mx + 8), float(my), col);
        c.line(float(mx), float(my - 8), float(mx), float(my + 8), col);
    }
    const std::string under = describe(_pick, _level, _content.textures, _content.things);
    if (!under.empty())
        c.shadowed(int(12 * _u), _toolbarH + int(10 * _u), under, 16 * _u, {255, 255, 255, 255});
    const std::string picked = describe(_picked, _level, _content.textures, _content.things);
    if (!picked.empty())
        c.shadowed(int(12 * _u), _toolbarH + int(32 * _u), "Picked: " + picked, 16 * _u, kSelected);
    if (_camera.sector == kNone)
        c.shadowed(int(12 * _u), _toolbarH + int(54 * _u), "The camera is outside the map.", 16 * _u,
                   {255, 120, 100, 255});
    if (_moving)
        c.shadowed(int(12 * _u), _toolbarH + vh - int(28 * _u),
                   std::string(_moving->world->moving() ? "Moving" : "Moved") +
                       " as in play: Shift+E puts the map back as it is, and so does any change.",
                   16 * _u, {140, 230, 255, 255});
}

} // namespace reluva::strata
