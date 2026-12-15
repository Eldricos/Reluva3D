// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's page for the pictures: Windows bitmaps, and Maxis's
// texture files (docs/engines/sparkal/games/streets/formats/textures.md).

#include "common/stream.h"
#include "engines/sparkal/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace reluva::sparkal {

namespace {

constexpr int kListW = 300;
constexpr int kRowH = font::kLineHeight + 1;
constexpr int kTop = 40;
constexpr int kViewX = kListW + 8;
constexpr int kViewW = kViewerW - kViewX - 8;
constexpr int kViewH = kViewerH - kTop - 4;
constexpr Color kBackground = {40, 40, 48};
constexpr Color kText = {230, 230, 230};
constexpr Color kDim = {150, 150, 160};
constexpr Color kSelected = {70, 90, 140};
constexpr Color kError = {255, 120, 120};

// A picture of w by h, its pixels from `colour`, as large as fits: by a
// whole number of times where it's smaller than the view.
template<typename ColourAt>
void drawPicture(Surface &s, int w, int h, ColourAt colour) {
    double scale = std::min(double(kViewW) / w, double(kViewH) / h);
    if (scale >= 1)
        scale = double(int(scale));
    const int dw = std::max(1, int(w * scale));
    const int dh = std::max(1, int(h * scale));
    for (int y = 0; y < dh; y++) {
        uint8_t *p = s.row(kTop + y) + size_t(kViewX) * 4;
        const int sy = std::min(h - 1, int(y / scale));
        for (int x = 0; x < dw; x++, p += 4) {
            const Color c = colour(std::min(w - 1, int(x / scale)), sy);
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
    }
}

} // namespace

BitmapPage::BitmapPage(Surface &screen, std::vector<std::filesystem::path> files, const std::array<Color, 256> &palette)
    : _screen(screen), _files(std::move(files)), _palette(palette) {
}

void BitmapPage::activate() {
    if (!_opened && !_files.empty())
        open(_current);
    redraw();
}

// A texture file if it reads as one, else a Windows bitmap.
void BitmapPage::open(size_t index) {
    _opened = true;
    _current = index;
    _picture = 0;
    _error.clear();
    _bitmap = image::Bitmap();
    std::vector<uint8_t> bytes;
    if (!readFile(_files[index], bytes)) {
        _textures = TextureFile();
        _error = "can't read it";
        return;
    }
    if (!_textures.read(bytes))
        return;
    if (Error e = image::decodeBmp(bytes, _bitmap))
        _error = e.message;
}

void BitmapPage::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown || _files.empty())
        return;
    const size_t n = _files.size();
    const size_t pictures = _textures.textures().size();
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
    case key::kLeft:
        if (pictures == 0)
            return;
        _picture = (_picture + pictures - 1) % pictures;
        redraw();
        return;
    case key::kRight:
        if (pictures == 0)
            return;
        _picture = (_picture + 1) % pictures;
        redraw();
        return;
    default:
        return;
    }
    if (next != _current)
        open(next);
    redraw();
}

void BitmapPage::redraw() {
    fillRect(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    if (_files.empty())
        return;
    font::drawText(_screen, 4, 4,
                   std::to_string(_current + 1) + "/" + std::to_string(_files.size()) +
                       " pictures (Up/Down: another, Left/Right: a texture file's next, Tab: next page)",
                   kDim);
    const int rows = (_screen.h - kTop - 4) / kRowH;
    const size_t first = _current > size_t(rows / 2) ? _current - size_t(rows / 2) : 0;
    for (int i = 0; i < rows && first + size_t(i) < _files.size(); i++) {
        const int y = kTop + i * kRowH;
        if (first + size_t(i) == _current)
            fillRect(_screen, 0, y - 1, kListW, kRowH, kSelected);
        font::drawText(_screen, 4, y, _files[first + size_t(i)].filename().string(), kText);
    }
    char buf[160];
    const int titleY = kTop - kRowH - 4;
    if (!_error.empty()) {
        font::drawText(_screen, kViewX, titleY, _error, kError);
        return;
    }
    if (!_textures.textures().empty()) {
        const Texture &t = _textures.textures()[_picture];
        std::snprintf(buf, sizeof buf, "texture file: picture %zu of %zu, %d x %d", _picture + 1,
                      _textures.textures().size(), t.width, t.height);
        font::drawText(_screen, kViewX, titleY, buf, kText);
        drawPicture(_screen, t.width, t.height, [&](int x, int y) { return _palette[t.at(x, y)]; });
        return;
    }
    const Surface &s = _bitmap.surface;
    std::snprintf(buf, sizeof buf, "Windows bitmap, %d x %d, %s", s.w, s.h,
                  _bitmap.indexed() ? "its own palette" : "true colour");
    font::drawText(_screen, kViewX, titleY, buf, kText);
    if (s.w == 0 || s.h == 0)
        return;
    drawPicture(_screen, s.w, s.h, [&](int x, int y) {
        const uint8_t *p = s.row(y);
        if (_bitmap.indexed()) {
            Color c;
            _bitmap.palette.getColor(p[x], c.r, c.g, c.b);
            return c;
        }
        return Color{p[x * 4], p[x * 4 + 1], p[x * 4 + 2]};
    });
}

} // namespace reluva::sparkal
