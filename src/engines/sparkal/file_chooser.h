// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "graphics/draw.h"

#include <optional>
#include <string>
#include <vector>

namespace reluva::sparkal {

/**
 * Reluva's own answer to the game's Open and Save dialogs (Windows' own,
 * which the game asks for to pick a city, Player's Choice): the files the
 * dialog would list, drawn over the game's frame, chosen with the keys or
 * the mouse; for a save, a name can be typed too.
 */
class FileChooser {
public:
    /** What the dialog lists; `name` is the one it starts with, if any. */
    FileChooser(std::string heading, std::vector<std::string> files, bool save, std::string name = {});

    /** Whether it's still open; then answer() says nothing yet. */
    bool open() const { return !_done; }
    /** The name chosen, once it's closed; nothing for Cancel. */
    const std::optional<std::string> &answer() const { return _answer; }

    /** The player's key, typing or mouse (in the frame's pixels). */
    void input(const Event &event);
    /** Draws it over `frame`, an RGBA32 surface of at least 640 by 480. */
    void draw(Surface &frame) const;

    /** Where it's drawn on a 640 by 480 frame, for the mouse. */
    ///@{
    static constexpr int kRows = 10;
    Rect rowArea(int row) const;
    Rect okArea() const;
    Rect cancelArea() const;
    ///@}

private:
    void select(int index);
    void finish(bool ok);

    std::string _heading;
    std::vector<std::string> _files;
    bool _save;
    std::string _name; // typed, or the file selected
    int _selected = -1;
    int _first = 0; // the file in the top row
    bool _done = false;
    std::optional<std::string> _answer;
};

} // namespace reluva::sparkal
