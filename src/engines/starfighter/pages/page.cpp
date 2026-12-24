// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/pages/pages.h"

#include "common/events.h"
#include "common/fs.h"
#include "common/text.h"
#include "graphics/font.h"

#include <algorithm>

namespace reluva::starfighter {

namespace {

constexpr int kRowH = 12;
constexpr size_t kListRows = kPageH / kRowH;
constexpr uint64_t kTypingPause = 1000; // milliseconds after which typing starts afresh

} // namespace

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x1 = std::min(s.w, x + w);
    const int y1 = std::min(s.h, y + h);
    for (int py = std::max(0, y); py < y1; ++py)
        for (int px = std::max(0, x); px < x1; ++px) {
            uint8_t *p = s.row(py) + size_t(px) * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
}

void drawCheckerboard(Surface &s) {
    constexpr int kSquare = 8;
    for (int y = 0; y < s.h; y += kSquare)
        for (int x = 0; x < s.w; x += kSquare) {
            const uint8_t v = ((x + y) / kSquare & 1) ? 96 : 72;
            fillRect(s, x, y, kSquare, kSquare, {v, v, v});
        }
}

void drawFitted(Surface &s, const image::Image &img) {
    if (img.w <= 0 || img.h <= 0)
        return;
    float scale = std::min(float(s.w) / float(img.w), float(s.h) / float(img.h));
    if (scale > 1)
        scale = float(std::min(int(scale), 4));
    const int w = std::max(1, int(float(img.w) * scale));
    const int h = std::max(1, int(float(img.h) * scale));
    const int left = (s.w - w) / 2;
    const int top = (s.h - h) / 2;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint8_t *from = img.pixel(x * img.w / w, y * img.h / h);
            uint8_t *to = s.row(top + y) + size_t(left + x) * 4;
            for (int c = 0; c < 3; ++c)
                to[c] = uint8_t((from[c] * from[3] + to[c] * (255 - from[3])) / 255);
            to[3] = 255;
        }
}

size_t linesShown() {
    return size_t(kViewH - 8) / kRowH;
}

void drawLines(Surface &s, const std::vector<std::string> &lines, size_t first) {
    for (size_t i = first; i < lines.size() && i - first < linesShown(); ++i)
        font::drawText(s, 8, 4 + int(i - first) * kRowH, text::windows1252ToUtf8(lines[i]), {220, 220, 220});
}

void Page::activate(uint64_t nowMs) {
    if (_view.pixels.empty())
        _view.create(kViewW, kViewH, PixelFormat::kRGBA32);
    if (!_names.empty())
        show(_chosen, nowMs);
}

void Page::show(size_t index, uint64_t nowMs) {
    _chosen = index;
    _wrong = load(index, nowMs);
    redraw(nowMs);
}

bool Page::choose(std::string_view name, uint64_t nowMs) {
    for (size_t i = 0; i < _names.size(); ++i)
        if (text::equalsIgnoreCase(_names[i], name)) {
            show(i, nowMs);
            return true;
        }
    return false;
}

void Page::handleKey(uint32_t key, uint64_t nowMs) {
    if (_names.empty())
        return;
    const size_t last = _names.size() - 1;
    size_t to = _chosen;
    if (key == key::kUp) {
        to = _chosen > 0 ? _chosen - 1 : 0;
    } else if (key == key::kDown) {
        to = std::min(last, _chosen + 1);
    } else if (key == key::kPageUp) {
        to = _chosen > kListRows ? _chosen - kListRows : 0;
    } else if (key == key::kPageDown) {
        to = std::min(last, _chosen + kListRows);
    } else if (key == key::kHome) {
        to = 0;
    } else if (key == key::kEnd) {
        to = last;
    } else if ((key >= 'a' && key <= 'z') || (key >= '0' && key <= '9') || key == '_') {
        if (nowMs - _typedAt > kTypingPause)
            _typed.clear();
        _typedAt = nowMs;
        _typed += char(key);
        // From the next one on, when it's a first letter: again and again goes through them.
        for (size_t i = _typed.size() == 1 ? 1 : 0; i <= _names.size(); ++i)
            if (const size_t at = (_chosen + i) % _names.size(); fs::toLower(_names[at]).starts_with(_typed)) {
                to = at;
                break;
            }
    } else if (pressed(key, nowMs)) {
        redraw(nowMs);
    }
    if (to != _chosen)
        show(to, nowMs);
}

void Page::update(uint64_t nowMs) {
    if (!_names.empty() && !_wrong && moving())
        redraw(nowMs);
}

std::string Page::title() const {
    return std::string("Star Wars: Starfighter ") + name() + (_names.empty() ? "" : ": " + _names[_chosen]);
}

void Page::redraw(uint64_t nowMs) {
    std::string line1;
    std::string line2;
    fillRect(_view, 0, 0, _view.w, _view.h, {0, 0, 0});
    if (_wrong)
        line1 = _wrong.message;
    else
        draw(_view, nowMs, line1, line2);

    fillRect(_screen, 0, 0, kListW, kPageH, {24, 24, 32});
    const size_t most = _names.size() > kListRows ? _names.size() - kListRows : 0;
    const size_t first = std::min(most, _chosen > kListRows / 2 ? _chosen - kListRows / 2 : 0);
    for (size_t i = 0; i < kListRows && first + i < _names.size(); ++i) {
        const int y = int(i) * kRowH;
        if (first + i == _chosen)
            fillRect(_screen, 0, y, kListW, kRowH, {60, 60, 110});
        font::drawText(_screen, 4, y + 1, _names[first + i], {220, 220, 220});
    }
    // Over the ends of long names, which the list's width cuts off.
    for (int y = 0; y < _view.h; ++y)
        std::copy_n(_view.row(y), size_t(_view.w) * 4, _screen.row(y) + size_t(kListW) * 4);
    fillRect(_screen, kListW, kViewH, kViewW, kInfoH, {16, 16, 24});
    const std::string place = std::to_string(_chosen + 1) + "/" + std::to_string(_names.size()) + "   ";
    font::drawText(_screen, kListW + 4, kViewH + 2, place + line1, {230, 230, 230});
    font::drawText(_screen, kListW + 4, kViewH + 15, line2, {170, 170, 190});
}

std::vector<std::unique_ptr<Page>> makePages(Surface &screen, const GameData &data, audio::Mixer *mixer) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makeModelPage(screen, data));
    pages.push_back(makePicturePage(screen, data));
    pages.push_back(makeFontPage(screen, data));
    pages.push_back(makeSoundPage(screen, data, mixer));
    pages.push_back(makeMoviePage(screen, data, mixer));
    pages.push_back(makeMissionPage(screen, data));
    pages.push_back(makeClassPage(screen, data));
    pages.push_back(makeTextPage(screen, data));
    return pages;
}

} // namespace reluva::starfighter
