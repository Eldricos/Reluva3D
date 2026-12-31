// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/director/player/input.h"
#include "graphics/draw.h"
#include "graphics/help_viewer.h"
#include "graphics/truetype.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace reluva::director {

/**
 * The boxes a program of Windows shows over its window, which wait for an
 * answer: messages, a file to open, a name to save by, and help. They are
 * drawn over the stage. If the player leaves meanwhile, each gives what
 * Cancel gives, and none is shown any more.
 */
class Dialogs {
public:
    /** @param program Whose they are, for the help's title. */
    Dialogs(System &system, Input &input, std::string program)
        : _sys(system), _input(input), _program(std::move(program)) {}

    /** Shows a message. Which button was pressed, from 1; Esc is the last one, Enter the first. */
    int ask(const Surface &stage, const std::string &title, const std::string &text,
            const std::vector<std::string> &buttons);
    /** Has one of `names` chosen: its place among them, or nothing if it was cancelled. */
    std::optional<size_t> choose(const Surface &stage, const std::string &title, const std::vector<std::string> &names);
    /**
     * Has a name written, `name` at first, with those there already shown.
     * It has only what every system takes in a file's name. Nothing if it was cancelled.
     */
    std::optional<std::string> write(const Surface &stage, const std::string &title, const std::string &name,
                                     const std::vector<std::string> &names);
    /** Shows a help file, with its contents file if it has one, until it is closed. */
    Error help(const Surface &stage, const std::filesystem::path &file,
               const std::optional<std::filesystem::path> &contents);

    /** Whether an event is the player leaving, which it then keeps in mind. */
    bool leaves(const Event &event);
    /** Whether the player left. */
    bool left() const { return _left; }
    /** How many boxes were shown. */
    int shown() const { return _shown; }

private:
    struct Box;

    // Shows a box until one of its buttons is pressed: which, from 1.
    int run(const Surface &stage, Box &box);
    void draw(const Surface &stage, Box &box);
    void drawText(Surface &out, int x, int y, const std::string &text, Color color, Rect clip);
    int textWidth(const std::string &text) { return _font.width(text, _pixels); }
    void loadFont();

    System &_sys;
    Input &_input;
    std::string _program;
    ttf::Font _font;
    float _pixels = 0;
    bool _left = false;
    int _shown = 0;
};

} // namespace reluva::director
