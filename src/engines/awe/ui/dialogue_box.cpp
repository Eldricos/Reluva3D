// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/ui/dialogue_box.h"

#include <algorithm>
#include <string>

namespace reluva::awe {

std::vector<DialogueChoiceArea> drawDialogueBox(Surface &dst, const GameFonts &fonts,
                                                const DialogueBoxPictures &pictures, int top, const std::string &text,
                                                Color colour, const std::vector<std::string> &choices, int highlighted,
                                                const std::vector<const image::Image *> &choicePictures, int wrap,
                                                const DialogueBoxLayout &layout, const char *lineUse) {
    std::vector<DialogueChoiceArea> areas;
    const int boxH = pictures.window && pictures.window->h > 0 ? pictures.window->h : 160;
    if (pictures.window && pictures.window->w > 0)
        image::blitOver(dst, *pictures.window, (dst.w - pictures.window->w) / 2, top);
    const TextStyle *style = fonts.style("dialogue");
    if (!style || !style->font)
        return areas;
    ttf::Font &font = *style->font;
    const int lh = font.lineHeight(style->pixels);
    const int width = wrap; // the game's (DialogueTables::wrap)
    if (choices.empty()) {
        // The line, centred both ways in the box.
        const TextStyle *own = fonts.style(lineUse);
        const TextStyle &ls = own && own->font ? *own : *style;
        const int rowH = ls.font->lineHeight(ls.pixels);
        const std::vector<std::string> lines = lineRows(*ls.font, ls.pixels, text, width);
        int y = top + (boxH - int(lines.size()) * rowH) / 2;
        for (const std::string &l : lines) {
            fonts.draw(dst, ls, (dst.w - ls.font->width(l, ls.pixels)) / 2, y, l, colour);
            y += rowH;
        }
        return areas;
    }
    // The pictures: n in a row from x = (744 - (112n - 16)) / 2 + 280, at
    // 42 down the box (0x43d104, 0x43d16c); each hit from 8 before it to
    // 8 after its 96 pixels (0x43cdc3).
    int pictureCount = 0;
    for (size_t i = 0; i < choices.size() && i < choicePictures.size(); i++)
        pictureCount += choicePictures[i] != nullptr;
    if (pictureCount > 0) {
        int x = (744 - (112 * pictureCount - 16)) / 2 + 280;
        for (size_t i = 0; i < choices.size() && i < choicePictures.size(); i++) {
            const image::Image *pic = choicePictures[i];
            if (!pic)
                continue;
            if (pic->w > 0)
                image::blitOver(dst, *pic, x, top + 42);
            areas.push_back({x - 8, top + 42, 112, 96, int(i), true});
            x += 112;
        }
    }
    // The choices, one under another, each after its bullet.
    const bool own = layout.colours[0] != 0;
    const Color plain =
        own ? dialogueColour(layout.colours[0]) : fonts.colour("dialogue text when choosing", {255, 255, 130});
    const Color lit = own ? dialogueColour(layout.colours[1])
                          : fonts.colour("highlighted dialogue text when choosing", {255, 255, 180});
    const int kLeft = layout.left;
    int y = top + layout.first;
    for (size_t i = 0; i < choices.size(); i++) {
        if (layout.below != 0 && y >= layout.below)
            break;
        const std::vector<std::string> lines = lineRows(font, style->pixels, choices[i], width);
        const bool on = int(i) == highlighted;
        const image::Image *bullet = on && pictures.bulletOn ? pictures.bulletOn : pictures.bullet;
        if (bullet && bullet->w > 0)
            image::blitOver(dst, *bullet, kLeft - 14, y + 5);
        DialogueChoiceArea area{0, y, dst.w, int(lines.size()) * lh + 4, int(i), false};
        for (const std::string &l : lines) {
            fonts.draw(dst, *style, kLeft, y, l, on ? lit : plain);
            y += lh;
        }
        areas.push_back(area);
        y += 4;
    }
    return areas;
}

Color dialogueColour(uint32_t argb) {
    return {uint8_t(argb >> 16), uint8_t(argb >> 8), uint8_t(argb)};
}

} // namespace reluva::awe
