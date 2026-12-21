// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/pages/pages.h"

#include "graphics/font.h"

#include <algorithm>

namespace reluva::scoobydoo {

namespace {

constexpr int kRowH = 12;

} // namespace

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(s.w, x + w);
    const int y1 = std::min(s.h, y + h);
    for (int py = y0; py < y1; ++py)
        for (int px = x0; px < x1; ++px) {
            uint8_t *p = s.pixels.data() + (size_t(py) * size_t(s.w) + size_t(px)) * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
}

void drawCheckerboard(Surface &s, int h) {
    for (int y = 0; y < h; y += 8)
        for (int x = 0; x < s.w; x += 8) {
            const uint8_t v = ((x / 8 + y / 8) & 1) ? 96 : 72;
            fillRect(s, x, y, 8, std::min(8, h - y), {v, v, v});
        }
}

void drawInfo(Surface &s, const std::string &line1, const std::string &line2) {
    fillRect(s, 0, kPictureH, s.w, s.h - kPictureH, {16, 16, 24});
    font::drawText(s, 4, kPictureH + 2, line1, {230, 230, 230});
    if (!line2.empty())
        font::drawText(s, 4, kPictureH + 14, line2, {170, 170, 190});
}

void drawImage(Surface &s, const image::Image &img, int x, int y, int scale) {
    if (scale <= 1) {
        image::blit(s, img, x, y);
        return;
    }
    for (int sy = 0; sy < img.h; ++sy)
        for (int sx = 0; sx < img.w; ++sx) {
            const uint8_t *p = img.pixel(sx, sy);
            if (p[3])
                fillRect(s, x + sx * scale, y + sy * scale, scale, scale, {p[0], p[1], p[2]});
        }
}

void drawList(Surface &s, const std::vector<std::string> &rows, int current, int h) {
    fillRect(s, 0, 0, s.w, h, {24, 24, 32});
    const int shown = (h - 8) / kRowH;
    const int first = std::clamp(current - shown / 2, 0, std::max(0, int(rows.size()) - shown));
    for (int i = 0; i < shown && first + i < int(rows.size()); ++i) {
        const int r = first + i;
        if (r == current)
            fillRect(s, 0, 4 + i * kRowH - 1, s.w, kRowH, {60, 60, 100});
        font::drawText(s, 8, 4 + i * kRowH, rows[size_t(r)], {230, 230, 230});
    }
}

std::vector<std::unique_ptr<Page>> makePages(Surface &screen, GameData &data, audio::Mixer *mixer,
                                             const std::filesystem::path &saves) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makeScenePage(screen, data, mixer, saves));
    pages.push_back(makeFilmPage(screen, data, mixer));
    pages.push_back(makePicturePage(screen, data));
    pages.push_back(makeSoundPage(screen, data, mixer));
    pages.push_back(makeScriptPage(screen, data));
    return pages;
}

} // namespace reluva::scoobydoo
