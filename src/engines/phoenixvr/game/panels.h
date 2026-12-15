// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the game puts over its warps of its own: a frame and buttons, or the
// inventory, as a panel at a time (`Display`). See
// docs/engines/phoenixvr/games/shmummy/systems/inventory.md.

#include "common/types.h"
#include "engines/phoenixvr/game/inventory.h"
#include "engines/phoenixvr/game/messages.h"
#include "engines/phoenixvr/game/sprites.h"
#include "image/image.h"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

/** A button of a panel: its picture, placed by its middle, and the box a click takes. */
struct Button {
    std::string name; // its picture's, data/<name>.tga
    int x = 0;        // its middle, on the 640 x 480 screen
    int y = 0;
    int halfWidth = 0; // the box's, from the middle (0x404673)
    int halfHeight = 0;
    image::Image picture;

    bool contains(int px, int py) const {
        return px >= x - halfWidth && px <= x + halfWidth && py >= y - halfHeight && py <= y + halfHeight;
    }
};

/**
 * The panels (engine +0x1d0) and the one shown (0x47ce18), the ones
 * before it kept to go back to (+0x3a8). Of the eleven, these are here:
 * 1, the inventory's button alone; 2, the frame with the inventory's and
 * the notebook's buttons; 7, the inventory.
 */
class Panels {
public:
    static constexpr int kButton = 1;
    static constexpr int kFrame = 2;
    static constexpr int kInventory = 7;
    static constexpr int kCount = 11;

    Panels();

    /** Reads the buttons' pictures, the frame (`inter.tga`), the font, and items.txt. */
    Error load(const std::filesystem::path &game, const std::filesystem::path &level);

    /** The panel shown, or -1. */
    int current() const { return _current; }

    /** Shows a panel, the one before kept; false if it's shown already or there's none. */
    bool show(int panel);

    /** Takes the panel shown away for the one before it; false if none was shown. */
    bool hide();

    /** Forgets the panels shown. */
    void reset();

    /** Moves button `n` of a panel, by its middle (0x4120fb). */
    void moveButton(int panel, int n, int x, int y);

    /** The current panel's button under a point of the screen, or nullptr. */
    const Button *buttonAt(int x, int y) const;

    /** An item's name, its line of items.txt. */
    const std::string &itemName(int number) const;

    /** Draws the panel shown, the inventory's items in it if it's 7. */
    void draw(Surface &out, const Inventory &inventory, const Sprites &sprites) const;

private:
    void drawCentred(Surface &out, const image::Image &picture, int x, int y) const;

    std::array<std::vector<Button>, kCount> _buttons;
    image::Image _frame;
    Font _font;
    std::vector<std::string> _items;
    int _current = -1;
    std::vector<int> _before;
};

} // namespace reluva::phoenixvr
