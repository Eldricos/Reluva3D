// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/agi/game/input.h"
#include "engines/agi/graphics/screen.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace reluva::agi {

/** Shows the screen until the clock's next tick; false when the game is to end. */
using WaitForTick = std::function<bool()>;

/** The menus, and the bar they're opened from (docs/engines/agi/games/mumg/systems/menus.md). */
class Menus {
public:
    /** Adds a menu to the bar's end; the items after it are its own. Nothing once the menus are closed. */
    void addMenu(const std::string &title);
    /** Adds an item to the last menu, and the controller it works. */
    void addItem(const std::string &text, uint8_t controller);
    /** No more can be added. */
    void close();
    /** Lets every item of a controller's be chosen, or not. */
    void enable(uint8_t controller, bool on);

    /**
     * Lets the player choose, over a picture that is shown again after.
     * @return The controller of the item chosen, if one was.
     */
    std::optional<uint8_t> choose(Screen &screen, const Canvas &canvas, InputQueue &input, const WaitForTick &wait);

private:
    struct Item {
        std::string text;
        uint8_t controller = 0;
        bool enabled = true;
    };
    struct Menu {
        std::string title;
        int column = 0;
        int itemColumn = 0;
        std::vector<Item> items;
        size_t chosen = 0; // kept from one time to the next
    };

    static void write(Screen &screen, int row, int column, const Item &item, bool chosen);
    void open(Screen &screen) const;
    void shut(Screen &screen, const Canvas &canvas) const;
    /** Goes to another item, or another menu, by a direction. */
    ///@{
    void moveItem(Screen &screen, uint8_t direction);
    void moveMenu(Screen &screen, const Canvas &canvas, uint8_t direction);
    ///@}

    std::vector<Menu> _menus;
    size_t _open = 0; // kept from one time to the next
    bool _closed = false;
};

} // namespace reluva::agi
