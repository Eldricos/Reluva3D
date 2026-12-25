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

constexpr int kShadowDown = 3;
constexpr int kShadowRight = 4;

constexpr uint8_t kButtonShape = 0x86; // the button itself is a character of the game's font

} // namespace

// By 0857:0eea and 0857:100d, with styles as those at DS:42de.
Window::Window(Canvas &canvas, const Rect &inside, const WindowFrame &frame)
    : _canvas(canvas), _under(canvas), _outside(inside.left - frame.side, inside.top - frame.side,
                                                inside.right + frame.side + (frame.shadow ? kShadowRight : 0),
                                                inside.bottom + frame.foot + (frame.shadow ? kShadowDown : 0)) {
    const Rect around{inside.left - frame.side, inside.top - frame.side, inside.right + frame.side,
                      inside.bottom + frame.foot};
    canvas.fill(around, kBlack);
    canvas.fill({around.right, inside.top, _outside.right, _outside.bottom}, kShadow);
    canvas.fill({inside.left, around.bottom, _outside.right, _outside.bottom}, kShadow);
    // A white band, a pixel in from the edge.
    canvas.fill(grown(around, -1, -1), kWhite);
    canvas.fill(inside, kBlack);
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
