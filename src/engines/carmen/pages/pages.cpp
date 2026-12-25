// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/pages/pages.h"

#include "common/events.h"
#include "graphics/font.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

void fillRect(Surface &screen, const Rect &rect, Color color) {
    for (int y = std::max(0, rect.top); y < std::min(screen.h, rect.bottom); ++y)
        for (int x = std::max(0, rect.left); x < std::min(screen.w, rect.right); ++x) {
            uint8_t *p = screen.pixels.data() + (size_t(y) * size_t(screen.w) + size_t(x)) * 4;
            p[0] = color.r;
            p[1] = color.g;
            p[2] = color.b;
            p[3] = 255;
        }
}

void drawInfo(Surface &screen, const std::string &line1, const std::string &line2) {
    fillRect(screen, {0, kViewH, screen.w, screen.h}, {16, 16, 24});
    font::drawText(screen, 4, kViewH + 2, line1, {230, 230, 230});
    font::drawText(screen, 4, kViewH + 14, line2, {170, 170, 190});
}

void drawImage(Surface &screen, const image::Image &image, int x, int y, int scale) {
    for (int sy = 0; sy < image.h; ++sy)
        for (int sx = 0; sx < image.w; ++sx) {
            const uint8_t *p = image.pixel(sx, sy);
            const int left = x + sx * scale;
            const int top = y + sy * scale;
            if (p[3])
                fillRect(screen, {left, top, left + scale, top + scale}, {p[0], p[1], p[2]});
        }
}

std::vector<std::string> wrapText(const std::string &text, int columns) {
    std::vector<std::string> lines(1);
    size_t length = 0; // of the last line, in characters
    size_t space = 0;  // the place in it of its last space
    for (const char c : text) {
        if (c == '\r') {
            lines.emplace_back();
            length = space = 0;
            continue;
        }
        if (c == ' ')
            space = lines.back().size();
        // The game's own code for it, which its font has.
        lines.back() += c == '\x1f' ? "\u00f8" : std::string(1, c);
        if (++length <= size_t(columns))
            continue;
        const size_t cut = space ? space : lines.back().size() - 1;
        std::string rest = lines.back().substr(space ? cut + 1 : cut);
        lines.back().resize(cut);
        length = font::length(rest);
        space = 0;
        lines.push_back(std::move(rest));
    }
    return lines;
}

int TextPanel::columns() const {
    return _area.width() / font::kAdvance;
}

int TextPanel::rows() const {
    return _area.height() / font::kLineHeight;
}

void TextPanel::show(std::vector<std::string> lines) {
    _lines = std::move(lines);
    _top = 0;
}

bool TextPanel::handleKey(uint32_t key) {
    switch (key) {
    case key::kUp:
        --_top;
        break;
    case key::kDown:
        ++_top;
        break;
    case key::kPageUp:
        _top -= rows();
        break;
    case key::kPageDown:
        _top += rows();
        break;
    default:
        return false;
    }
    _top = std::clamp(_top, 0, std::max(0, int(_lines.size()) - rows()));
    return true;
}

void TextPanel::draw(Surface &screen, int marked) {
    if (marked >= 0)
        _top = std::clamp(_top, std::max(0, marked - rows() + 1), marked);
    fillRect(screen, _area, {24, 24, 32});
    for (int row = 0; row < rows() && _top + row < int(_lines.size()); ++row) {
        const int y = _area.top + row * font::kLineHeight;
        if (_top + row == marked)
            fillRect(screen, {_area.left, y, _area.right, y + font::kLineHeight}, {60, 60, 100});
        font::drawText(screen, _area.left, y, _lines[size_t(_top + row)], {230, 230, 230});
    }
}

Names nameMarks() {
    return {{1, "{He} "}, {2, " {he} "}, {3, " {his} "}, {4, " {him}"}, {5, " {man}"}, {11, "{country}"}};
}

bool stepThrough(uint32_t key, int count, int &current) {
    switch (key) {
    case key::kLeft:
        --current;
        break;
    case key::kRight:
        ++current;
        break;
    case key::kHome:
        current = 0;
        break;
    case key::kEnd:
        current = count - 1;
        break;
    default:
        return false;
    }
    current = std::clamp(current, 0, std::max(0, count - 1));
    return true;
}

std::vector<std::unique_ptr<Page>> makePages(const GameData &data, audio::Mixer *mixer) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makePlacePage(data));
    pages.push_back(makePicturePage(data));
    pages.push_back(makeTextPage(data));
    pages.push_back(makeSoundPage(data, mixer));
    return pages;
}

} // namespace reluva::carmen
