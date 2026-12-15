// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's page for the bitmap fonts
// (docs/engines/sparkal/games/streets/formats/fonts.md).

#include "engines/sparkal/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace reluva::sparkal {

namespace {

constexpr int kListW = 200;
constexpr int kRowH = font::kLineHeight + 1;
constexpr int kTop = 40;
constexpr int kViewX = kListW + 8;
constexpr int kViewW = kViewerW - kViewX - 8;
constexpr Color kBackground = {40, 40, 48};
constexpr Color kPaper = {200, 200, 190}; // under the text set in the font
constexpr Color kText = {230, 230, 230};
constexpr Color kDim = {150, 150, 160};
constexpr Color kSelected = {70, 90, 140};
constexpr Color kError = {255, 120, 120};
constexpr Color kRect = {255, 60, 60};

void put(Surface &s, int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= s.w || y >= s.h)
        return;
    uint8_t *p = s.row(y) + size_t(x) * 4;
    p[0] = c.r;
    p[1] = c.g;
    p[2] = c.b;
    p[3] = 255;
}

Color colourAt(const image::Bitmap &b, int x, int y) {
    const uint8_t *row = b.surface.row(y);
    if (!b.indexed())
        return {row[x * 4], row[x * 4 + 1], row[x * 4 + 2]};
    Color c;
    b.palette.getColor(row[x], c.r, c.g, c.b);
    return c;
}

} // namespace

FontPage::FontPage(Surface &screen, std::vector<std::filesystem::path> files)
    : _screen(screen), _files(std::move(files)) {
}

void FontPage::activate() {
    if (!_opened && !_files.empty())
        open(_current);
    redraw();
}

void FontPage::open(size_t index) {
    _opened = true;
    _current = index;
    _error.clear();
    if (Error e = _font.open(_files[index]))
        _error = e.message;
}

void FontPage::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown || _files.empty())
        return;
    size_t next = _current;
    switch (ev.key) {
    case key::kUp:
        next = _current > 0 ? _current - 1 : 0;
        break;
    case key::kDown:
        next = std::min(_current + 1, _files.size() - 1);
        break;
    case 'r':
        _rects = !_rects;
        redraw();
        return;
    default:
        return;
    }
    if (next != _current)
        open(next);
    redraw();
}

// Each character's rectangle copied, but for the pixels of the colour at
// the bitmap's top left, which is round every character in the sans
// fonts: what's left out (formats/fonts.md).
int FontPage::drawText(int x, int y, std::string_view text) {
    const image::Bitmap &b = _font.bitmap();
    const bool keyed = b.indexed() && b.surface.w > 0;
    const uint8_t key = keyed ? b.surface.row(0)[0] : 0;
    int at = x;
    for (const char ch : text) {
        const FontGlyph *g = _font.glyph(static_cast<unsigned char>(ch));
        if (!g)
            continue;
        for (int gy = g->top; gy < g->bottom; gy++)
            for (int gx = g->left; gx < g->right; gx++)
                if (!keyed || b.surface.row(gy)[gx] != key)
                    put(_screen, at + gx - g->left, y + gy - g->top, colourAt(b, gx, gy));
        at += g->width();
    }
    return at - x;
}

void FontPage::redraw() {
    fillRect(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    if (_files.empty())
        return;
    font::drawText(_screen, 4, 4,
                   std::to_string(_current + 1) + "/" + std::to_string(_files.size()) +
                       " fonts (Up/Down: another, R: rectangles, Tab: next page)",
                   kDim);
    for (size_t i = 0; i < _files.size(); i++) {
        const int y = kTop + int(i) * kRowH;
        if (i == _current)
            fillRect(_screen, 0, y - 1, kListW, kRowH, kSelected);
        font::drawText(_screen, 4, y, _files[i].filename().string(), kText);
    }
    const int titleY = kTop - kRowH - 4;
    if (!_error.empty()) {
        font::drawText(_screen, kViewX, titleY, _error, kError);
        return;
    }
    char buf[200];
    std::snprintf(buf, sizeof buf, "%s: %zu characters from %d, height %d, pitch %d (%s)", _font.name().c_str(),
                  _font.glyphs().size(), _font.first(), _font.height(), _font.pitch(), _font.bitmapName().c_str());
    font::drawText(_screen, kViewX, titleY, buf, kText);

    // The bitmap twice its size, or as large as fits across.
    const image::Bitmap &b = _font.bitmap();
    const int scale = std::max(1, std::min(2, kViewW / std::max(1, b.surface.w)));
    for (int y = 0; y < b.surface.h * scale; y++)
        for (int x = 0; x < b.surface.w * scale && x < kViewW; x++)
            put(_screen, kViewX + x, kTop + y, colourAt(b, x / scale, y / scale));
    if (_rects)
        for (const FontGlyph &g : _font.glyphs()) {
            const int l = kViewX + g.left * scale;
            const int t = kTop + g.top * scale;
            const int r = kViewX + g.right * scale - 1;
            const int bt = kTop + g.bottom * scale - 1;
            for (int x = l; x <= r; x++) {
                put(_screen, x, t, kRect);
                put(_screen, x, bt, kRect);
            }
            for (int y = t; y <= bt; y++) {
                put(_screen, l, y, kRect);
                put(_screen, r, y, kRect);
            }
        }

    // Lines set in the font, Height apart, on a plain ground.
    const int top = kTop + b.surface.h * scale + 16;
    static const char *const kLines[] = {
        "Streets of SimCity 0123456789",
        "The quick brown fox jumps over the lazy dog.",
        "\xc0 bient\xf4t, caf\xe9 cr\xe8me \xa9 1997 \xbd \xb5",
    };
    const int lines = int(std::size(kLines));
    fillRect(_screen, kViewX, top, kViewW, lines * std::max(_font.height(), 1) + 16, kPaper);
    for (int i = 0; i < lines; i++)
        drawText(kViewX + 8, top + 8 + i * _font.height(), kLines[i]);
}

} // namespace reluva::sparkal
