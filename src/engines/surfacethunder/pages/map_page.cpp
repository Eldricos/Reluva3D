// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of maps: a mission's .gmb drawn from above over its
// .geo ground, or a BShip library's templates listed.

#include "common/text.h"
#include "engines/surfacethunder/formats/map.h"
#include "engines/surfacethunder/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <string>

namespace reluva::surfacethunder {

namespace {

constexpr Color kBackground{16, 16, 24};
constexpr Color kText{220, 220, 220};
constexpr Color kShip{255, 70, 60};
constexpr Color kStatic{250, 210, 60};
constexpr Color kTrigger{230, 80, 230};
constexpr Color kWaypoint{240, 240, 240};

// The ground is 256 units across, its centre at 0 (geo.md).
constexpr float kHalf = 128;
constexpr float kScale = 2.25f;
constexpr int kLeft = 8;
constexpr int kTop = 5;
constexpr int kRowH = 12;

/** A tile's colour by the kinds of the program's terrain table (geo.md). */
Color tileColor(uint16_t kind) {
    if (kind == 0)
        return {20, 40, 110};
    if (kind == 1)
        return {35, 70, 150};
    if (kind == 2)
        return {60, 120, 180};
    if (kind == 3)
        return {70, 140, 60};
    if (kind == 4)
        return {30, 90, 40};
    if (kind <= 13)
        return {45, 90, 160};
    if (kind <= 41)
        return {130, 105, 70};
    if (kind <= 44)
        return {50, 115, 50};
    return {255, 0, 255};
}

int toX(float x) {
    return kLeft + int(std::lround((x + kHalf) * kScale));
}
int toY(float z) {
    return kTop + int(std::lround((kHalf - z) * kScale));
}

void plot(Surface &s, int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= s.w || y >= s.h - 14)
        return;
    uint8_t *p = s.row(y) + x * 4;
    p[0] = c.r;
    p[1] = c.g;
    p[2] = c.b;
    p[3] = 255;
}

void line(Surface &s, int x0, int y0, int x1, int y1, Color c) {
    const int steps = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
    for (int i = 0; i <= steps; ++i)
        plot(s, x0 + (steps ? (x1 - x0) * i / steps : 0), y0 + (steps ? (y1 - y0) * i / steps : 0), c);
}

void frame(Surface &s, int x0, int y0, int x1, int y1, Color c) {
    line(s, x0, y0, x1, y0, c);
    line(s, x1, y0, x1, y1, c);
    line(s, x1, y1, x0, y1, c);
    line(s, x0, y1, x0, y0, c);
}

/** The .gmb maps and libraries. */
class MapPage : public Page {
public:
    explicit MapPage(const ViewerData &data) : _files(data.filesEnding({".gmb"})), _grids(data.filesEnding({".geo"})) {}

    const char *name() const override { return "Maps"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right"; }

    bool handleKey(uint32_t pressed) override {
        if (!stepIndex(pressed, _files.size(), _index))
            return false;
        _loaded = false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        const FileRef &file = _files[_index];
        std::string line = itemLine(_index, _files.size(), file);
        load(file);
        if (!_error.empty()) {
            drawStatus(screen, line + "  " + _error);
            return;
        }
        if (!_map.templates.empty()) {
            drawLibrary(screen);
            line += "  a library of " + std::to_string(_map.templates.size()) + " templates";
        } else {
            drawMap(screen);
            line += "  " + std::to_string(_map.placements.size()) + " placed";
            if (_grid.w == 0)
                line += ", no .geo ground";
        }
        drawStatus(screen, line);
    }

private:
    void load(const FileRef &file) {
        if (_loaded)
            return;
        _loaded = true;
        std::vector<uint8_t> bytes;
        Error err = file.read(bytes);
        if (!err)
            err = parseMap(bytes, _map);
        _error = err ? err.message : "";
        // Its ground is the .geo of the same name.
        _grid = {};
        auto stem = [](const FileRef &f) { return text::toLower(f.entry->name.substr(0, f.entry->name.size() - 4)); };
        for (const FileRef &g : _grids)
            if (stem(g) == stem(file) && !g.read(bytes))
                if (parseGrid(bytes, _grid))
                    _grid = {};
    }

    void drawMap(Surface &s) {
        // The tile in column c and row r covers x from -128 + 4c, z down from 128 - 4r (geo.md).
        const float tile = 2 * kHalf / float(std::max(1, _grid.w));
        for (int r = 0; r < _grid.h; ++r)
            for (int c = 0; c < _grid.w; ++c) {
                const int x0 = toX(-kHalf + tile * float(c));
                const int y0 = toY(kHalf - tile * float(r));
                fillRect(s, x0, y0, toX(-kHalf + tile * float(c + 1)) - x0, toY(kHalf - tile * float(r + 1)) - y0,
                         tileColor(_grid.tiles[size_t(r) * _grid.w + c].kind));
            }
        frame(s, toX(-kHalf), toY(kHalf), toX(kHalf), toY(-kHalf), {90, 90, 110});

        // Each path's waypoints joined in their order.
        std::map<uint32_t, std::map<uint32_t, const MapFile::Placement *>> paths;
        size_t counts[4] = {};
        for (const MapFile::Placement &p : _map.placements) {
            if (p.sort < 4)
                ++counts[p.sort];
            if (p.sort == uint32_t(MapFile::Sort::kWaypoint))
                paths[p.group][p.order.value_or(0)] = &p;
        }
        for (const auto &[group, points] : paths) {
            const MapFile::Placement *last = nullptr;
            for (const auto &[order, p] : points) {
                if (last)
                    line(s, toX(last->position[0]), toY(last->position[2]), toX(p->position[0]), toY(p->position[2]),
                         {150, 150, 150});
                last = p;
            }
        }
        for (const MapFile::Placement &p : _map.placements) {
            const int x = toX(p.position[0]);
            const int y = toY(p.position[2]);
            switch (MapFile::Sort(p.sort)) {
            case MapFile::Sort::kWaypoint:
                fillRect(s, x - 1, y - 1, 3, 3, kWaypoint);
                break;
            case MapFile::Sort::kShip:
                fillRect(s, x - 2, y - 2, 5, 5, kShip);
                break;
            case MapFile::Sort::kStatic:
                fillRect(s, x - 1, y - 1, 3, 3, kStatic);
                break;
            case MapFile::Sort::kTrigger: {
                const std::array<float, 2> box = p.box.value_or(std::array<float, 2>{1, 1});
                frame(s, toX(p.position[0] - box[0] / 2), toY(p.position[2] + box[1] / 2),
                      toX(p.position[0] + box[0] / 2), toY(p.position[2] - box[1] / 2), kTrigger);
                break;
            }
            }
        }

        int y = kTop;
        const int x = toX(kHalf) + 14;
        auto row = [&](Color c, const std::string &text) {
            fillRect(s, x, y + 2, 6, 6, c);
            font::drawText(s, x + 12, y, text, kText);
            y += kRowH;
        };
        row(kShip, std::to_string(counts[1]) + " ships");
        row(kStatic, std::to_string(counts[2]) + " static objects");
        row(kTrigger, std::to_string(counts[3]) + " triggers");
        row(kWaypoint, std::to_string(counts[0]) + " waypoints, " + std::to_string(paths.size()) + " paths");
        if (!_map.script.empty())
            row(kBackground, "script " + _map.script);
        y += kRowH;
        for (const auto &[c, text] : {std::pair<Color, const char *>{tileColor(0), "deep"},
                                      {tileColor(1), "medium"},
                                      {tileColor(2), "shallow"},
                                      {tileColor(5), "water between"},
                                      {tileColor(3), "grass"},
                                      {tileColor(4), "trees"},
                                      {tileColor(14), "cliffs"}})
            row(c, text);
    }

    void drawLibrary(Surface &s) {
        const int rows = (s.h - 14 - 2 * kTop) / kRowH;
        for (size_t i = 0; i < _map.templates.size(); ++i) {
            const MapFile::Template &t = _map.templates[i];
            const int col = int(i) / rows;
            if (col > 1)
                break;
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%4u  %s%s%s", t.id, t.model.c_str(),
                          t.script.empty() || t.model.empty() ? "" : "  ", t.script.c_str());
            font::drawText(s, kLeft + col * 400, kTop + (int(i) % rows) * kRowH, buf, kText);
        }
    }

    std::vector<FileRef> _files;
    std::vector<FileRef> _grids;
    size_t _index = 0;
    bool _loaded = false;
    MapFile _map;
    Grid _grid;
    std::string _error;
};

} // namespace

std::unique_ptr<Page> makeMapPage(const ViewerData &data) {
    return std::make_unique<MapPage>(data);
}

} // namespace reluva::surfacethunder
