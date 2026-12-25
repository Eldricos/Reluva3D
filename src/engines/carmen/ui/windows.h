// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/game/screen.h"
#include "engines/carmen/render/canvas.h"
#include "graphics/draw.h"

#include <cstdint>
#include <span>
#include <string>

namespace reluva::carmen {

/** Something to click, and the button the arrow keys go to from it on each side, by its place among all there are. */
struct Button {
    Rect area;
    int left = 0;
    int right = 0;
    int up = 0;
    int down = 0;
};

/** Which part of a bubble its tail points out of, toward whoever speaks. */
enum class Tail { kBottom, kLeft, kRight };

/**
 * The game's windows and speech bubbles, and its way of having the player
 * choose something. They're drawn on the screen, and those that wait take
 * themselves off it again.
 */
class Windows {
public:
    Windows(Screen &screen, Sounds &sounds);

    /**
     * Has the player choose one of the buttons.
     * @param current The button the arrow keys start from.
     * @param count How many can be chosen, if not all: the arrow keys go to the others too.
     * @return Its place among them, or -1 if they cancelled.
     */
    int choose(std::span<const Button> buttons, int current, int count = -1);
    /** Asks a question to be answered with yes or no; no if the player cancels. */
    bool ask(const std::string &question);
    /** Shows a message for three seconds, or till the player does something. */
    void message(const std::string &text);
    /**
     * Has the player type something on a white line.
     * @param area The line; it's white again afterwards.
     * @param most How many characters there can be, if so many fit.
     * @param margin How far into the line they start.
     * @return Nothing, too, if they gave it up.
     */
    std::string type(const Rect &area, int most, int margin = 0);
    /** Shows "Press any key to continue" in a box, and waits for one. */
    void pressAnyKey(const Rect &area);

    /**
     * Draws a speech bubble as high as its words need.
     * @param area Where the words go; the bubble is around it.
     * @param grows Up from the area's bottom, or down from its top.
     */
    void bubble(const std::string &words, Rect area, Tail tail = Tail::kBottom, bool growsUp = true);

    /** Whether the arrow keys bring the pointer to the first button by themselves (Tab). */
    bool keyboard() const { return _keyboard; }
    /** Puts the pointer on a button. */
    void pointAt(const Rect &area);
    /** Shows a button pressed for a moment, then let go for another. */
    void press(const Rect &area, const std::string &label);

private:
    void changeMode();

    Screen &_screen;
    Sounds &_sounds;
    PictureBank _bubble; // its corners, then its three tails
    bool _keyboard = false;
};

} // namespace reluva::carmen
