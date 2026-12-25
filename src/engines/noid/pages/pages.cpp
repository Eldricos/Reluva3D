// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/pages/pages.h"

#include "graphics/font.h"

#include <algorithm>

namespace reluva::noid {

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    for (int py = std::max(0, y); py < std::min(s.h, y + h); ++py)
        for (int px = std::max(0, x); px < std::min(s.w, x + w); ++px) {
            uint8_t *p = s.row(py) + size_t(px) * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
}

void frameRect(Surface &s, int x, int y, int w, int h, Color c) {
    fillRect(s, x, y, w, 1, c);
    fillRect(s, x, y + h - 1, w, 1, c);
    fillRect(s, x, y, 1, h, c);
    fillRect(s, x + w - 1, y, 1, h, c);
}

void drawPicture(Surface &s, const Picture &picture, int x, int y, int scale) {
    for (int py = 0; py < picture.h; ++py)
        for (int px = 0; px < picture.w; ++px)
            fillRect(s, x + px * scale, y + py * scale, scale, scale, kColors[picture.at(px, py) & 15]);
}

void drawSprite(Surface &s, const Sprite &sprite, int x, int y, int scale) {
    const Picture &picture = sprite.picture;
    for (int py = 0; py < picture.h; ++py)
        for (int px = 0; px < picture.w; ++px)
            if (!sprite.clear[size_t(py) * size_t(picture.w) + size_t(px)])
                fillRect(s, x + px * scale, y + py * scale, scale, scale, kColors[picture.at(px, py) & 15]);
}

void drawInfo(Surface &s, const std::string &line1, const std::string &line2) {
    fillRect(s, 0, kViewH, s.w, s.h - kViewH, {16, 16, 24});
    font::drawText(s, 4, kViewH + 3, line1, {230, 230, 230});
    font::drawText(s, 4, kViewH + 15, line2, {170, 170, 190});
}

std::vector<std::unique_ptr<Page>> makePages(Surface &screen, const GameData &data, audio::Mixer *mixer) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makePicturePage(screen, data));
    pages.push_back(makeAnimationPage(screen, data));
    pages.push_back(makeFloorPage(screen, data));
    pages.push_back(makeSoundPage(screen, data, mixer));
    return pages;
}

} // namespace reluva::noid
