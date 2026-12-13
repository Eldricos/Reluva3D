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
                                                const DialogueBoxLayout &layout, const char *lineUse,
                                                const std::vector<ChoiceKind> &kinds) {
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
    auto bulletAt = [&](int x, int y, bool on) {
        const image::Image *bullet = on && pictures.bulletOn ? pictures.bulletOn : pictures.bullet;
        if (bullet && bullet->w > 0)
            image::blitOver(dst, *bullet, x - 14, y + 5);
    };
    if (layout.columns) {
        // Evil Under the Sun's (0x43e380): each choice its rows and 4
        // pixels (0x43e690). One reaching y 745 with a goodbye to come, or
        // starting there, goes to a new column, the widest choice's width
        // and 100 on, if a column as wide fits before x 984; else it's left
        // out. Not while the box slides (+0x548). A character's extras stay
        // at the first column's x, left out rather than moved; the goodbye,
        // last, is drawn even if no column takes it.
        auto kindOf = [&](size_t i) { return i < kinds.size() ? kinds[i] : ChoiceKind::kThread; };
        auto widthOf = [&](const std::vector<std::string> &lines) {
            int w = 0;
            for (const std::string &l : lines)
                w = std::max(w, font.width(l, style->pixels));
            return w;
        };
        int widest = 0;
        bool goodbye = false;
        for (size_t i = 0; i < choices.size(); i++)
            if (kindOf(i) != ChoiceKind::kExtra) {
                widest = std::max(widest, widthOf(lineRows(font, style->pixels, choices[i], width)));
                goodbye = goodbye || kindOf(i) == ChoiceKind::kGoodbye;
            }
        const bool settled = top <= dst.h - boxH;
        const int foot = 745;
        int x = kLeft;
        int y = top + layout.first;
        int columns = 1;
        struct Placed {
            int x, y, w, h, choice;
            bool extra;
        };
        std::vector<Placed> placed;
        for (size_t i = 0; i < choices.size(); i++) {
            const std::vector<std::string> lines = lineRows(font, style->pixels, choices[i], width);
            const int h = int(lines.size()) * lh + 4;
            const ChoiceKind kind = kindOf(i);
            int at = x;
            if (kind == ChoiceKind::kExtra) {
                // 0x43b5b3
                if (goodbye && y + h >= foot)
                    continue;
                at = kLeft;
            } else if (y >= foot || (kind == ChoiceKind::kThread && goodbye && y + h >= foot)) {
                const bool fits = settled && x + 2 * widest + 100 < 984;
                if (!fits && kind == ChoiceKind::kThread)
                    continue;
                if (fits && y >= foot) {
                    x += widest + 100;
                    y = top + layout.first;
                    columns++;
                }
                at = x;
            }
            const bool on = int(i) == highlighted;
            bulletAt(at, y, on);
            int row = y;
            for (const std::string &l : lines) {
                fonts.draw(dst, *style, at, row, l, on ? lit : plain);
                row += lh;
            }
            placed.push_back({at, y, widthOf(lines), h, int(i), kind == ChoiceKind::kExtra});
            y += h;
        }
        // Hit across the box with one column, else from 15 before a
        // choice to its end (0x43da20); an extra across the frame
        // (0x43b3d0).
        for (const Placed &p : placed) {
            if (p.extra)
                areas.push_back({0, p.y, 1024, p.h, p.choice, false});
            else if (columns == 1)
                areas.push_back({0, p.y, 984, p.h, p.choice, false});
            else
                areas.push_back({p.x - 15, p.y, p.w + 15, p.h, p.choice, false});
        }
        return areas;
    }
    int y = top + layout.first;
    for (size_t i = 0; i < choices.size(); i++) {
        if (layout.below != 0 && y >= layout.below)
            break;
        const std::vector<std::string> lines = lineRows(font, style->pixels, choices[i], width);
        const bool on = int(i) == highlighted;
        bulletAt(kLeft, y, on);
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

Color dialogueColour(const GameFonts &fonts, const DialogueBoxLayout &layout, int place) {
    static const char *const kColours[] = {
        "dialogue text when choosing", "highlighted dialogue text when choosing", "dialogue for main character",
        "dialogue text for second character in conversation", "dialogue text for third character in conversation"};
    const size_t c = size_t(std::clamp(place - 6, 0, 4));
    return layout.colours[0] != 0 ? dialogueColour(layout.colours[c]) : fonts.colour(kColours[c]);
}

} // namespace reluva::awe
