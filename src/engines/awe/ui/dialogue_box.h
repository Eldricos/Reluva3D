// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "image/image.h"
#include "common/types.h"
#include "engines/awe/games.h"
#include "engines/awe/ui/game_text.h"

#include <string>
#include <vector>

// The dialogue box at the foot of the screen (Interface/dialoguewin01.png):
// the line being said, centred, in its speaker's colour; or the lines
// Antoinette can choose from, each by a bullet (dialoguewin04.png, and
// dialoguewin05.png for the one under the mouse).

namespace reluva::awe {

/** The box's pictures. */
struct DialogueBoxPictures {
    const image::Image *window = nullptr;
    const image::Image *bullet = nullptr;
    const image::Image *bulletOn = nullptr;
};

/** Where a choice (or its picture) is on the screen, for clicks. */
struct DialogueChoiceArea {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int choice = -1;      // which
    bool picture = false; // its picture, not its text
};

/**
 * Draws a line said (`choices` empty) or the choices (`text` ignored),
 * the box's top at `top` (it slides in and out), over `dst` keeping its
 * alpha (an overlay). Returns where each choice is, for clicks. As the
 * game lays it out (0x43cf90): the line wrapped at 944 pixels and centred;
 * the choices from 25 pixels down the box, at x = 40, a bullet before
 * each, 4 pixels apart. A choice with a picture (`choicePictures`, null
 * for none: act 8's evidence) has it too, the pictures in a row centred
 * on x = 652, 112 apart, 42 pixels down the box; each is hit 8 pixels
 * either side (0x43cd9e). Another game's box: `wrap` and `layout`
 * (games.h). The line in fonts.txt's `lineUse` style, if it has one
 * (Evil Under the Sun's "ego dialogue"), else "dialogue"'s. With
 * `layout.columns`, the choices by `kinds` in columns as Evil Under the
 * Sun lays them out (euts.exe 0x43e380).
 */
std::vector<DialogueChoiceArea> drawDialogueBox(Surface &dst, const GameFonts &fonts,
                                                const DialogueBoxPictures &pictures, int top, const std::string &text,
                                                Color colour, const std::vector<std::string> &choices, int highlighted,
                                                const std::vector<const image::Image *> &choicePictures = {},
                                                int wrap = 944, const DialogueBoxLayout &layout = {},
                                                const char *lineUse = "dialogue",
                                                const std::vector<ChoiceKind> &kinds = {});

/** A layout's colour (0xAARRGGBB) as drawn. */
Color dialogueColour(uint32_t argb);

/** A colour by its place (6 to 10, SpeakerColours'): the layout's, else fonts.txt's. */
Color dialogueColour(const GameFonts &fonts, const DialogueBoxLayout &layout, int place);

} // namespace reluva::awe
