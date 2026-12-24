// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/pages/pages.h"

#include "common/events.h"
#include "graphics/font.h"

#include <algorithm>

namespace reluva::stacademy {

namespace {

constexpr int kRowH = 12;
constexpr int kNameLength = 41; // characters that fit in the list

} // namespace

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x1 = std::min(s.w, x + w);
    for (int py = std::max(0, y); py < std::min(s.h, y + h); ++py)
        for (int px = std::max(0, x); px < x1; ++px) {
            uint8_t *p = s.row(py) + px * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
}

void drawPicture(Surface &s, const image::Image &img) {
    if (img.w <= 0 || img.h <= 0)
        return;
    const int scale = std::max(1, std::min(kViewW / img.w, kViewH / img.h));
    const int left = kListW + std::max(0, (kViewW - img.w * scale) / 2);
    const int top = std::max(0, (kViewH - img.h * scale) / 2);
    const int h = std::min(kViewH - top, img.h * scale);
    const int w = std::min(kPageW - left, img.w * scale);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            std::copy_n(img.pixel(x / scale, y / scale), 3, s.row(top + y) + (left + x) * 4);
}

void drawRows(Surface &s, const std::vector<std::string> &rows, size_t first) {
    for (size_t i = 0; i < kRowsShown && first + i < rows.size(); ++i)
        font::drawText(s, kListW + 8, 6 + int(i) * kRowH, rows[first + i], {230, 230, 230});
}

std::string Page::title() const {
    return std::string("Starfleet Academy ") + name() + ": " + file();
}

void Page::activate(uint64_t nowMs) {
    if (_opened)
        draw();
    else
        open(0, nowMs);
}

void Page::open(size_t index, uint64_t nowMs) {
    _current = index;
    _opened = true;
    std::vector<uint8_t> data;
    _error = _files.read(file(), data);
    if (!_error)
        _error = load(data, nowMs);
    draw();
}

bool Page::choose(const std::string &part, uint64_t nowMs) {
    const std::string wanted = normalizeArchiveName(part);
    for (size_t i = 0; i < _names.size(); ++i)
        if (normalizeArchiveName(_names[i]).find(wanted) != std::string::npos) {
            open(i, nowMs);
            return true;
        }
    return false;
}

void Page::handleKey(uint32_t key, uint64_t nowMs) {
    const size_t last = _names.size() - 1;
    const auto back = [&](size_t by) { return _current > by ? _current - by : 0; };
    size_t to = _current;
    switch (key) {
    case key::kUp:
        to = back(1);
        break;
    case key::kDown:
        to = std::min(last, _current + 1);
        break;
    case key::kPageUp:
        to = back(kRowsShown);
        break;
    case key::kPageDown:
        to = std::min(last, _current + kRowsShown);
        break;
    case key::kHome:
        to = 0;
        break;
    case key::kEnd:
        to = last;
        break;
    default:
        if (pageKey(key, nowMs))
            draw();
        return;
    }
    if (to != _current)
        open(to, nowMs);
}

void Page::draw() {
    fillRect(_screen, 0, 0, kListW, kViewH, {24, 24, 32});
    fillRect(_screen, kListW, 0, kViewW, kViewH, {0, 0, 0});
    fillRect(_screen, 0, kViewH, kPageW, kPageH - kViewH, {16, 16, 24});
    const size_t half = kRowsShown / 2;
    const size_t furthest = _names.size() > kRowsShown ? _names.size() - kRowsShown : 0;
    const size_t first = std::min(furthest, _current > half ? _current - half : 0);
    for (size_t i = 0; i < kRowsShown && first + i < _names.size(); ++i) {
        const int y = 6 + int(i) * kRowH;
        if (first + i == _current)
            fillRect(_screen, 0, y - 1, kListW, kRowH, {60, 60, 100});
        // A long name's end tells more than its start.
        std::string name = _names[first + i];
        if (name.size() > kNameLength)
            name = "..." + name.substr(name.size() - kNameLength + 3);
        font::drawText(_screen, 6, y, name, {230, 230, 230});
    }
    std::vector<std::string> lines{_error.message};
    if (!_error) {
        drawView();
        lines = info();
    }
    for (size_t i = 0; i < std::min<size_t>(2, lines.size()); ++i)
        font::drawText(_screen, 6, kViewH + 3 + int(i) * kRowH, lines[i], {230, 230, 230});
}

std::vector<std::unique_ptr<Page>> makePages(Surface &screen, const GameFiles &files, audio::Mixer *mixer) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makeObjectPage(screen, files));
    pages.push_back(makeFilmPage(screen, files, mixer));
    pages.push_back(makePicturePage(screen, files));
    pages.push_back(makeSoundPage(screen, files, mixer));
    pages.push_back(makeTextPage(screen, files));
    return pages;
}

} // namespace reluva::stacademy
