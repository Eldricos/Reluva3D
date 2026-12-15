// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's page for the cities, SimCity 2000's .sc2 files
// (docs/engines/sparkal/games/streets/formats/sc2.md).

#include "engines/sparkal/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace reluva::sparkal {

namespace {

constexpr int kListW = 300;
constexpr int kRowH = font::kLineHeight + 1;
constexpr int kTileSize = 5; // 128 tiles in 640 pixels
constexpr int kMapX = kViewerW - kCityTiles * kTileSize - 8;
constexpr int kMapY = 40;
constexpr Color kBackground = {40, 40, 48};
constexpr Color kText = {230, 230, 230};
constexpr Color kDim = {150, 150, 160};
constexpr Color kSelected = {70, 90, 140};
constexpr Color kError = {255, 120, 120};

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x0 = std::max(x, 0);
    const int y0 = std::max(y, 0);
    const int x1 = std::min(x + w, s.w);
    const int y1 = std::min(y + h, s.h);
    for (int py = y0; py < y1; ++py) {
        uint8_t *p = s.row(py) + size_t(x0) * 4;
        for (int px = x0; px < x1; ++px, p += 4) {
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
    }
}

// The ground from low to high: from dark green to light brown, over the
// 0 to 31 an altitude can be.
Color groundColor(int altitude) {
    const int t = std::clamp(altitude, 0, 31);
    return {uint8_t(60 + t * 5), uint8_t(110 + t * 3), uint8_t(50 + t * 3)};
}

// A colour for each of a grid's 256 values, which aren't all known: the
// same value always the same colour, neighbouring values far apart.
Color valueColor(uint8_t v) {
    const uint32_t h = uint32_t(v) * 2654435761u;
    return {uint8_t(80 + (h >> 24) % 176), uint8_t(80 + (h >> 16) % 176), uint8_t(80 + (h >> 8) % 176)};
}

Color mix(Color a, Color b) {
    return {uint8_t((a.r + b.r) / 2), uint8_t((a.g + b.g) / 2), uint8_t((a.b + b.b) / 2)};
}

const char *layerName(int layer) {
    static const char *const kNames[] = {"ground", "buildings", "zones"};
    return kNames[layer];
}

} // namespace

CityPage::CityPage(Surface &screen, std::vector<std::filesystem::path> files)
    : _screen(screen), _files(std::move(files)) {
}

void CityPage::activate() {
    if (_city.chunks().empty() && _error.empty() && !_files.empty())
        open(_current);
    redraw();
}

void CityPage::open(size_t index) {
    _current = index;
    _error.clear();
    if (Error e = _city.open(_files[index]))
        _error = e.message;
}

void CityPage::handleEvent(const Event &ev) {
    if (_files.empty())
        return;
    if (ev.type == EventType::kMouseMove) {
        const int column = (ev.mouseX - kMapX) / kTileSize;
        const int row = (ev.mouseY - kMapY) / kTileSize;
        const bool inside = ev.mouseX >= kMapX && ev.mouseY >= kMapY && column < kCityTiles && row < kCityTiles;
        const int newRow = inside ? row : -1;
        const int newColumn = inside ? column : -1;
        if (newRow != _row || newColumn != _column) {
            _row = newRow;
            _column = newColumn;
            drawTile();
        }
        return;
    }
    if (ev.type != EventType::kKeyDown)
        return;
    const size_t n = _files.size();
    size_t next = _current;
    switch (ev.key) {
    case key::kUp:
        next = _current > 0 ? _current - 1 : 0;
        break;
    case key::kDown:
        next = std::min(_current + 1, n - 1);
        break;
    case key::kPageUp:
        next = _current > 10 ? _current - 10 : 0;
        break;
    case key::kPageDown:
        next = std::min(_current + 10, n - 1);
        break;
    case key::kHome:
        next = 0;
        break;
    case key::kEnd:
        next = n - 1;
        break;
    case 'l':
        _layer = Layer((int(_layer) + 1) % 3);
        redraw();
        return;
    default:
        return;
    }
    if (next != _current)
        open(next);
    redraw();
}

void CityPage::redraw() {
    fillRect(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    if (_files.empty())
        return;
    font::drawText(_screen, 4, 4,
                   std::to_string(_current + 1) + "/" + std::to_string(_files.size()) +
                       " cities (Up/Down: another, L: the layer, Tab: next page)",
                   kDim);
    const int top = kMapY;
    const int rows = (_screen.h - top - 4) / kRowH;
    const size_t first = _current > size_t(rows / 2) ? _current - size_t(rows / 2) : 0;
    for (int i = 0; i < rows && first + size_t(i) < _files.size(); i++) {
        const int y = top + i * kRowH;
        if (first + size_t(i) == _current)
            fillRect(_screen, 0, y - 1, kListW, kRowH, kSelected);
        font::drawText(_screen, 4, y, _files[first + size_t(i)].filename().string(), kText);
    }
    font::drawText(_screen, kMapX, 4, _error.empty() ? _city.name() + "  (" + layerName(int(_layer)) + ")" : _error,
                   _error.empty() ? kText : kError);
    if (_error.empty())
        drawMap();
    drawTile();
}

// Row by row down the page, columns across, in the file's order.
void CityPage::drawMap() {
    for (int r = 0; r < kCityTiles; r++)
        for (int c = 0; c < kCityTiles; c++) {
            Color color = groundColor(_city.altitude(r, c));
            // Darker where the ground is under the water, lighter where water is on it.
            if (_city.water(r, c))
                color = {40, 80, uint8_t(150 + 20 * std::min(_city.terrain(r, c) >> 4, 4))};
            if (_layer == Layer::kBuildings && _city.building(r, c) != 0)
                color = valueColor(_city.building(r, c));
            if (_layer == Layer::kZones && (_city.zone(r, c) & 15) != 0)
                color = mix(color, valueColor(_city.zone(r, c) & 15));
            fillRect(_screen, kMapX + c * kTileSize, kMapY + r * kTileSize, kTileSize, kTileSize, color);
        }
}

// The tile under the mouse, below the map.
void CityPage::drawTile() {
    const int y = kMapY + kCityTiles * kTileSize + 6;
    fillRect(_screen, kMapX, y, kCityTiles * kTileSize, 2 * kRowH, kBackground);
    if (_row < 0 || !_error.empty())
        return;
    char buf[160];
    std::snprintf(buf, sizeof buf, "row %d, column %d: altitude %d; XTER %02x, XBLD %02x, XZON %02x", _row, _column,
                  _city.altitude(_row, _column), _city.terrain(_row, _column), _city.building(_row, _column),
                  _city.zone(_row, _column));
    font::drawText(_screen, kMapX, y, buf, kText);
}

} // namespace reluva::sparkal
