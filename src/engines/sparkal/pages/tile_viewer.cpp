// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's page for SCURK's tile set
// (docs/engines/sparkal/games/streets/formats/tiles.md).

#include "common/stream.h"
#include "engines/sparkal/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>

namespace reluva::sparkal {

namespace {

constexpr int kTop = 24;
constexpr int kBottom = kViewerH - 2 * (font::kLineHeight + 1) - 8; // the lines about the tile below it
constexpr int kScale = 2;
constexpr int kGap = 6;
constexpr Color kBackground = {40, 40, 48};
constexpr Color kText = {230, 230, 230};
constexpr Color kDim = {150, 150, 160};
constexpr Color kSelected = {255, 220, 90};
constexpr Color kError = {255, 120, 120};

int drawnW(const Tile &t) {
    return std::max(t.picture.width, 1) * kScale;
}

int drawnH(const Tile &t) {
    return std::max(t.picture.height, 1) * kScale;
}

} // namespace

TilePage::TilePage(Surface &screen, const std::filesystem::path &tiles, const std::filesystem::path &exe)
    : _screen(screen) {
    if (tiles.empty())
        return;
    if (Error e = _set.open(tiles)) {
        _error = tiles.filename().string() + ": " + e.message;
        return;
    }
    // Greys, until WinSCURK's palette is read.
    for (int i = 0; i < 256; i++)
        _palette[size_t(i)] = {uint8_t(i), uint8_t(i), uint8_t(i)};
    std::vector<uint8_t> bytes;
    if (exe.empty() || !readFile(exe, bytes))
        _error = "no WINSCURK.EXE for the tiles' palette: drawn in greys";
    else if (Error e = readScurkPalette(bytes, _palette))
        _error = e.message + ": drawn in greys";
    // Where each screenful starts, the tiles laid in rows as they come.
    int x = 0;
    int y = kTop;
    int rowH = 0;
    _pageStarts.push_back(0);
    for (size_t i = 0; i < _set.tiles().size(); i++) {
        const Tile &t = _set.tiles()[i];
        if (x > 0 && x + drawnW(t) > kViewerW) {
            x = 0;
            y += rowH + kGap;
            rowH = 0;
        }
        if (y > kTop && y + drawnH(t) > kBottom) {
            _pageStarts.push_back(i);
            x = 0;
            y = kTop;
            rowH = 0;
        }
        x += drawnW(t) + kGap;
        rowH = std::max(rowH, drawnH(t));
    }
}

void TilePage::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown || _set.tiles().empty())
        return;
    const size_t n = _set.tiles().size();
    const size_t page =
        size_t(std::upper_bound(_pageStarts.begin(), _pageStarts.end(), _current) - _pageStarts.begin() - 1);
    switch (ev.key) {
    case key::kLeft:
        _current = _current > 0 ? _current - 1 : 0;
        break;
    case key::kRight:
        _current = std::min(_current + 1, n - 1);
        break;
    case key::kUp:
    case key::kPageUp:
        _current = _pageStarts[page > 0 ? page - 1 : 0];
        break;
    case key::kDown:
    case key::kPageDown:
        _current = _pageStarts[std::min(page + 1, _pageStarts.size() - 1)];
        break;
    case key::kHome:
        _current = 0;
        break;
    case key::kEnd:
        _current = n - 1;
        break;
    default:
        return;
    }
    redraw();
}

void TilePage::redraw() {
    fillRect(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    const std::vector<Tile> &tiles = _set.tiles();
    if (tiles.empty()) {
        font::drawText(_screen, 4, 4, _error, kError);
        return;
    }
    const size_t page =
        size_t(std::upper_bound(_pageStarts.begin(), _pageStarts.end(), _current) - _pageStarts.begin() - 1);
    const size_t end = page + 1 < _pageStarts.size() ? _pageStarts[page + 1] : tiles.size();
    char buf[200];
    std::snprintf(buf, sizeof buf,
                  "SCURK's tiles: screen %zu of %zu (Left/Right: a tile, Up/Down: a screen, Tab: next page)", page + 1,
                  _pageStarts.size());
    font::drawText(_screen, 4, 4, buf, kDim);
    int x = 0;
    int y = kTop;
    int rowH = 0;
    for (size_t i = _pageStarts[page]; i < end; i++) {
        const Tile &t = tiles[i];
        if (x > 0 && x + drawnW(t) > kViewerW) {
            x = 0;
            y += rowH + kGap;
            rowH = 0;
        }
        if (i == _current)
            fillRect(_screen, x - 2, y - 2, drawnW(t) + 4, drawnH(t) + 4, kSelected);
        if (i == _current)
            fillRect(_screen, x, y, drawnW(t), drawnH(t), kBackground);
        for (int py = 0; py < t.picture.height * kScale; py++)
            for (int px = 0; px < t.picture.width * kScale; px++)
                if (const uint8_t index = t.picture.at(px / kScale, py / kScale))
                    fillRect(_screen, x + px, y + py, 1, 1, _palette[index]);
        x += drawnW(t) + kGap;
        rowH = std::max(rowH, drawnH(t));
    }
    const Tile &t = tiles[_current];
    const int line = kBottom + 4;
    std::snprintf(buf, sizeof buf, "tile %zu of %zu: number %u, %d x %d as listed, %d rows; its 4 unread bytes %08x",
                  _current + 1, tiles.size(), t.id, t.width, t.height, t.picture.height, t.unknown);
    font::drawText(_screen, 4, line, buf, kText);
    if (!_error.empty())
        font::drawText(_screen, 4, line + font::kLineHeight + 1, _error, kError);
}

} // namespace reluva::sparkal
