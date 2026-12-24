// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/** The size of the editor's screens, in pixels: twice the game's each way, to see more of a level. */
///@{
constexpr int kEditorWidth = 640;
constexpr int kEditorHeight = 400;
///@}

/** A line of a form: its name, what's typed in it, and what it's for. */
struct Field {
    std::string label;
    std::string text;
    std::string help;
    bool number = false; // digits only
};
/** A form over the editor; `done` gets the fields when it's accepted, and returns what's wrong with them, if anything. */
std::unique_ptr<Screen> makeForm(std::string title, std::vector<Field> fields,
                                 std::function<std::string(Context &, const std::vector<Field> &)> done);

/** A question with answers to pick from; `answered` gets the one picked, and Esc picks none. */
std::unique_ptr<Screen> makeQuestion(std::string question, std::vector<std::string> answers,
                                     std::function<void(Context &, size_t)> answered);

/** The game's levels, to open, add, copy, move and take away. `open` gets the one to edit. */
std::unique_ptr<Screen> makeLevelList(size_t current, std::function<void(Context &, size_t)> open);

/** The editor's keys. */
std::unique_ptr<Screen> makeEditorHelp();

} // namespace reluva::tilepuzzle
