// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/ui/window.h"

#include "engines/carmen/render/lettering.h"

namespace reluva::carmen {

namespace {

// Of the program's colours.
constexpr uint8_t kBlack = 0;
constexpr uint8_t kShadow = 8;
constexpr uint8_t kRed = 12;
constexpr uint8_t kWhite = 15;

constexpr int kMargin = 4;
constexpr int kShadowDown = 3;
constexpr int kShadowRight = 4;

constexpr uint8_t kButtonShape = 0x86; // the button itself is a character of the game's font

} // namespace

// By 0857:0eea and 0857:100d, with the style at DS:42de.
Window::Window(Canvas &canvas, const Rect &inside)
    : _canvas(canvas), _under(canvas),
      _outside(inside.left - kMargin, inside.top - kMargin, inside.right + kMargin + kShadowRight,
               inside.bottom + kMargin + kShadowDown) {
    const Rect &out = _outside;
    canvas.fill({out.left, out.top, out.right - kShadowRight, out.bottom - kShadowDown}, kBlack);
    canvas.fill({out.right - kShadowRight, inside.top, out.right, out.bottom}, kShadow);
    canvas.fill({inside.left, out.bottom - kShadowDown, out.right, out.bottom}, kShadow);
    // A white band, a pixel in from the edge.
    const Rect band = grown(inside, kMargin - 1, kMargin - 1);
    canvas.fill({band.left, band.top, inside.left, band.bottom}, kWhite);
    canvas.fill({inside.right, band.top, band.right, band.bottom}, kWhite);
    canvas.fill({inside.left, band.top, inside.right, inside.top}, kWhite);
    canvas.fill({inside.left, inside.bottom, inside.right, band.bottom}, kWhite);
}

// By 0857:3440.
void drawButton(Canvas &canvas, const Font &font, const Rect &area, const std::string &label, bool pressed) {
    Rect at = area;
    at.translate(pressed, pressed);
    if (pressed)
        canvas.fill(area, kBlack);
    if (const Font::Character *shape = font.find(kButtonShape)) {
        if (!pressed)
            canvas.letter(area.left + 1, area.top + 1, *shape, kShadow);
        canvas.letter(at.left, at.top, *shape, kWhite);
    }
    write(canvas, font, label, at, Along::kCenter, Along::kCenter, pressed ? kRed : kBlack);
}

} // namespace reluva::carmen
