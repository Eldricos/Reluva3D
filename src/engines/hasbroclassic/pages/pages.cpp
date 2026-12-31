// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/pages/pages.h"

#include "common/events.h"
#include "graphics/font.h"

#include <algorithm>

namespace reluva::hasbroclassic {

namespace {

constexpr int kRowH = 12;

} // namespace

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x0 = std::max(0, x);
    const int x1 = std::min(s.w, x + w);
    for (int py = std::max(0, y); py < std::min(s.h, y + h); ++py)
        for (int px = x0; px < x1; ++px) {
            uint8_t *p = s.row(py) + size_t(px) * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
}

void drawInfo(Surface &s, const std::string &line1, const std::string &line2) {
    fillRect(s, 0, kPictureH, s.w, s.h - kPictureH, {16, 16, 24});
    font::drawText(s, 4, kPictureH + 2, line1, {230, 230, 230});
    font::drawText(s, 4, kPictureH + 14, line2, {170, 170, 190});
}

void drawList(Surface &s, const std::vector<std::string> &rows, int current, int x, int w) {
    fillRect(s, x, 0, w, kPictureH, {24, 24, 32});
    const int shown = (kPictureH - 8) / kRowH;
    const int first = std::clamp(current - shown / 2, 0, std::max(0, int(rows.size()) - shown));
    for (int i = 0; i < shown && first + i < int(rows.size()); ++i) {
        const int row = first + i;
        if (row == current)
            fillRect(s, x, 4 + i * kRowH - 1, w, kRowH, {60, 60, 100});
        const std::string &text = rows[size_t(row)];
        font::drawText(s, x + 8, 4 + i * kRowH, text.substr(0, size_t((w - 8) / font::kAdvance)), {230, 230, 230});
    }
}

bool moveBy(uint32_t key, uint32_t back, uint32_t on, int page, int count, int &current) {
    int to = current;
    if (key == back)
        --to;
    else if (key == on)
        ++to;
    else if (key == key::kPageUp)
        to -= page;
    else if (key == key::kPageDown)
        to += page;
    else if (key == key::kHome)
        to = 0;
    else if (key == key::kEnd)
        to = count - 1;
    else
        return false;
    current = std::clamp(to, 0, std::max(0, count - 1));
    return true;
}

std::vector<std::unique_ptr<Page>> makePages(Surface &screen, GameFiles &files, audio::Mixer *mixer) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makeMenuPage(screen, files));
    pages.push_back(makePicturePage(screen, files));
    pages.push_back(makeFontPage(screen, files));
    pages.push_back(makeSoundPage(screen, files, mixer));
    pages.push_back(makeMoviePage(screen, files, mixer));
    pages.push_back(makeTextPage(screen, files));
    return pages;
}

} // namespace reluva::hasbroclassic
