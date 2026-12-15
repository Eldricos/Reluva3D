// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the game puts over its warps of its own: a frame and buttons, the
// inventory, the notebook or a menu, as a panel at a time (`Display`). See
// docs/engines/phoenixvr/games/shmummy/systems/inventory.md and menus.md.

#include "common/types.h"
#include "engines/phoenixvr/game/inventory.h"
#include "engines/phoenixvr/game/messages.h"
#include "engines/phoenixvr/game/sprites.h"
#include "image/image.h"

#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::phoenixvr {

/** A button of a panel: its picture, placed by its middle, and the box a click takes. */
struct Button {
    std::string name; // its picture's, data/<name>.tga
    int x = 0;        // its middle, on the 640 x 480 screen
    int y = 0;
    int halfWidth = 0; // the box's, from the middle (0x404673)
    int halfHeight = 0;
    bool shown = true; // a button not shown isn't drawn and takes no click
    image::Image picture;
    image::Image down; // a check box's when it's on (`<name>_down`)

    bool contains(int px, int py) const {
        return px >= x - halfWidth && px <= x + halfWidth && py >= y - halfHeight && py <= y + halfHeight;
    }
};

/** The loading and saving menus' six slots (0x4312e8): 134 x 120 each, by their middles. */
constexpr int kSaveSlots = 6;

/** What the panels draw that isn't theirs. */
struct PanelView {
    const Inventory &inventory;
    const Sprites &sprites;
    const image::Image &notebookPage;                         // the notebook's page, written
    bool messagesOn = true;                                   // the options' check box
    const std::array<image::Image, kSaveSlots> &slotPictures; // the saved games' (empty for none)
};

/**
 * The panels (engine +0x1d0) and the one shown (0x47ce18), the ones
 * before it kept to go back to (+0x3a8). Of the eleven, all but the plain
 * one (10) have what they show here.
 */
class Panels {
public:
    static constexpr int kMainMenu = 0;
    static constexpr int kButton = 1;
    static constexpr int kFrame = 2;
    static constexpr int kGeneralMenu = 3;
    static constexpr int kOptions = 4;
    static constexpr int kLoad = 5;
    static constexpr int kSave = 6;
    static constexpr int kInventory = 7;
    static constexpr int kLetters = 8;
    static constexpr int kNotebook = 9;
    static constexpr int kCount = 11;

    Panels();

    /** Reads the buttons' pictures, the frame (`inter.tga`), the notebook's paper, the font, and items.txt. */
    Error load(const std::filesystem::path &game, const std::filesystem::path &level);

    /** The warp a panel is shown on, or "" for one shown over the warp. */
    static std::string_view warpOf(int panel);

    /** The panel shown on a warp, by its name in any case, or -1. */
    static int panelOn(std::string_view warp);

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

    /** Shows or hides a panel's button by its name, as the panel's refresh does. */
    void setShown(int panel, std::string_view name, bool shown);

    /** A slot's middle on the screen (0x4312e8). */
    static std::pair<int, int> slotMiddle(int slot);

    /** The loading and saving menus' slot under a point of the screen, edges in (0x432090), or -1. */
    static int slotAt(int x, int y);

    /** The current panel's button under a point of the screen, or nullptr. */
    const Button *buttonAt(int x, int y) const;

    /** The current panel's button by its picture's name, shown or not, or nullptr. */
    const Button *findButton(std::string_view name) const;

    /** An item's name, its line of items.txt. */
    const std::string &itemName(int number) const;

    /** The font the notebook and the item's name are written in. */
    const Font &font() const { return _font; }

    /** The loading and saving menus' font, `Courier9_17` (0x431216), and their picture, `LoadMenuClear` (0x43166c). */
    ///@{
    const Font &slotFont() const { return _slotFont; }
    const image::Image &menuClear() const { return _menuClear; }
    ///@}

    /** Draws the panel shown. */
    void draw(Surface &out, const PanelView &view) const;

private:
    void drawCentred(Surface &out, const image::Image &picture, int x, int y) const;
    void drawInventory(Surface &out, const PanelView &view) const;

    std::array<std::vector<Button>, kCount> _buttons;
    image::Image _frame;
    image::Image _paper;
    image::Image _menuClear;
    Font _font;
    Font _slotFont;
    std::vector<std::string> _items;
    int _current = -1;
    std::vector<int> _before;
};

} // namespace reluva::phoenixvr
