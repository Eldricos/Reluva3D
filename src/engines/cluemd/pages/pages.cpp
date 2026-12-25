// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/pages/pages.h"

#include "graphics/font.h"

#include <algorithm>
#include <utility>

namespace reluva::cluemd {

Error ViewerData::load(const std::filesystem::path &dir) {
    if (Error err = loadPictures(dir, Display::kEga, ega))
        return err;
    hasCga = !loadPictures(dir, Display::kCga, cga);
    if (Error err = loadFont(dir, font))
        return err;
    ProgramData program;
    if (Error err = loadProgramData(dir, Display::kEga, program))
        return err;
    text = std::move(program.text);
    board = std::move(program.board);
    return Error::success();
}

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x0 = std::max(0, x);
    const int x1 = std::min(s.w, x + w);
    const int y1 = std::min(s.h, y + h);
    for (int py = std::max(0, y); py < y1; ++py)
        for (int px = x0; px < x1; ++px) {
            uint8_t *p = s.row(py) + ptrdiff_t(px) * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
}

void drawFrame(Surface &s, int x, int y, int w, int h, Color c, int thick) {
    fillRect(s, x, y, w, thick, c);
    fillRect(s, x, y + h - thick, w, thick, c);
    fillRect(s, x, y, thick, h, c);
    fillRect(s, x + w - thick, y, thick, h, c);
}

void drawPicture(Surface &s, const Surface &picture, std::span<const Color> colours, int x, int y, int scale) {
    for (int py = 0; py < picture.h; ++py)
        for (int px = 0; px < picture.w; ++px)
            if (const uint8_t colour = picture.row(py)[px]; colour < colours.size())
                fillRect(s, x + px * scale, y + py * scale, scale, scale, colours[colour]);
}

void drawSheet(Surface &s, const std::vector<Surface> &pictures, std::span<const Color> colours, int columns, int x,
               int y, int scale) {
    for (int i = 0; i < int(pictures.size()); ++i) {
        const Surface &p = pictures[size_t(i)];
        drawPicture(s, p, colours, x + i % columns * p.w * scale, y + i / columns * p.h * scale, scale);
    }
}

void beginPage(Surface &s, const std::string &line1, const std::string &line2) {
    fillRect(s, 0, 0, s.w, kPictureH, {40, 40, 48});
    fillRect(s, 0, kPictureH, s.w, s.h - kPictureH, {16, 16, 24});
    font::drawText(s, 4, kPictureH + 2, line1, {230, 230, 230});
    font::drawText(s, 4, kPictureH + 14, line2, {170, 170, 190});
}

std::string cardName(const GameText &text, int card) {
    if (card >= kFirstWeaponCard)
        return text.weapons.at(size_t(card - kFirstWeaponCard));
    if (card >= kFirstSuspectCard)
        return text.suspects.at(size_t(card - kFirstSuspectCard));
    if (card >= kFirstRoomCard)
        return text.rooms.at(size_t(card - kFirstRoomCard));
    return "Card back";
}

std::string placeName(const GameText &text, int place) {
    if (place < Board::kFirstSnoop)
        return "Square";
    if (place < Board::kFirstRoom)
        return "Snoop square";
    if (place < Board::kFirstOther)
        return text.rooms.at(size_t(place - Board::kFirstRoom));
    constexpr const char *kOthers[] = {"Gate", "Stairs", "Dice", "Suggestion"};
    return kOthers[place - Board::kFirstOther];
}

std::vector<std::unique_ptr<Page>> makePages(Surface &screen, const ViewerData &data) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makeScreensPage(screen, data));
    pages.push_back(makeCardsPage(screen, data));
    pages.push_back(makeFiguresPage(screen, data));
    pages.push_back(makeFontPage(screen, data));
    pages.push_back(makeTextPage(screen, data));
    pages.push_back(makeBoardPage(screen, data));
    return pages;
}

} // namespace reluva::cluemd
