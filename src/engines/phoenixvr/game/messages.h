// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's messages (`Display_Message`): a line of the level's list
// written in the game's font into its frame, in the screen's bottom
// right. See docs/engines/phoenixvr/games/shmummy/systems/messages.md.

#include "common/types.h"
#include "engines/phoenixvr/game/folder.h"
#include "engines/phoenixvr/render/colour.h"
#include "image/image.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace reluva::phoenixvr {

/** A font: a picture of cells of the same size, one a character, row by row from `first`. */
struct Font {
    image::Image picture;
    int cellWidth = 0;
    int cellHeight = 0;
    int first = 33; // '!', the first cell (0x405290); a space has none
    int last = 255;
};

/** Reads `data/Courier8_14.tga`, the messages' font: 8 x 14 cells (0x40c90a). */
Error loadFont(const Folder &game, Font &font, ColourDepth colour = ColourDepth::kHigh);

/**
 * Writes `text` into a picture as the game does (0x4057e0): from (`left`,
 * `top`), a word that wouldn't end `left` short of the right edge put on a
 * line of its own (the last word measured to the text's end); '\n' starts
 * one; a character without a cell takes no
 * room; lines past the picture's bottom left out. A character's pixels add
 * `colour` (0xRRGGBB) to the picture's, weighed by its alpha, and take the
 * font's alpha (0x405977).
 * @return The line after the last it wrote on, counted from the top: past
 *         the picture's last when it was cut short.
 */
int drawText(image::Image &into, const Font &font, std::string_view text, uint32_t colour, int left, int top);

/**
 * A picture the game has drawn text into, put in `colour` as the game puts
 * it: it writes each as a TGA and reads it back as a sprite (0x405610,
 * 0x405c70, 0x436620), so in kHigh the whole of it, text and all, is
 * reduced as a TGA is (reduceTga). It's drawn on in the files' own colours,
 * its font's too, before.
 */
void reduceAsWritten(image::Image &picture, ColourDepth colour);

/** `Display_Message`'s colour `n` as 0xRRGGBB, 0 white and anything else unknown green (0x40c830). */
uint32_t messageColour(int n);

/**
 * The message shown: its picture, the time it stays, and where it's drawn.
 */
class Messages {
public:
    /** Where the frame's top left is, in the 640 x 480 window (0x40c809). */
    static constexpr int kLeft = 313;
    static constexpr int kTop = 357;

    /**
     * Reads the font and the frame (`data/AnimFrame/Frame0010TranspSmall.tga`,
     * 0x409024), in `colour`, and draws in it.
     */
    Error load(const Folder &game, ColourDepth colour = ColourDepth::kHigh);

    /** Puts the font and frame in, as load() does with the files. */
    void set(Font font, image::Image frame);

    /**
     * Shows `text` in the frame for `seconds` (always, if not above 0);
     * empty, it takes the message away.
     */
    void show(std::string_view text, float seconds, uint32_t colour = 0xffffff);

    /**
     * Shows `text` in the frame for what's left of the last message's
     * time, as the items' messages do, setting no time (0x40c7e0); with
     * that past or not above 0, until another takes its place.
     */
    void replace(std::string_view text, uint32_t colour = 0xffffff);

    /** Takes the message away. */
    void clear();

    /**
     * Takes the message's picture away and leaves its time counting, as
     * showing or taking away a panel empties its screen slot (0x40c4aa).
     */
    void hide();

    /** Counts `seconds` of the time it's shown, and takes it away once that's past (0x40b2f6). */
    void step(float seconds);

    /** Draws it, sized to the window as the sprites are. */
    void draw(Surface &out) const;

    /** The message's picture, or nullptr if none is shown. */
    const image::Image *shown() const { return _shown ? &*_shown : nullptr; }

    /** The message's text, or "" if none is shown. */
    const std::string &text() const { return _text; }

private:
    Font _font;
    ColourDepth _colour = ColourDepth::kHigh;
    image::Image _frame;
    std::optional<image::Image> _shown;
    std::string _text;
    float _seconds = 0; // how long it stays; not above 0 for always
    float _since = 0;
};

} // namespace reluva::phoenixvr
