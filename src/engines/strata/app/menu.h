// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/app/canvas.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva::strata {

/** A line of a menu: something to do, or a setting to change. */
struct MenuItem {
    std::string label;
    std::function<void()> choose;       // Enter, or a click
    std::function<std::string()> value; // shown at the right, for a setting
    std::function<void(int)> adjust;    // left (-1) or right (1), for a setting
    bool enabled = true;
};

/** A screen of a menu. */
struct Menu {
    std::string title;
    std::vector<MenuItem> items;
    std::string footer; // a line under the items: help, or what went wrong
    int selected = 0;
    bool closable = true; // Escape takes it away (the title menu's can't be)
    int width = 560;      // the box's, in pixels of an 800-high screen
    // Text the menu is typing into, shared with its items: while it's the top menu, keys type, Backspace
    // takes a character off, Enter chooses and Escape goes back, rather than the menu's bindings.
    std::shared_ptr<std::string> typing;
    size_t most = 40; // the longest text typed, in bytes
    // Drawn in a box right of the menu's, about the selected item: (canvas, item, x, y, width, height).
    std::function<void(Canvas &, int, int, int, int, int)> beside;
};

/**
 * The menus open, one over another: the top one has the keys and the
 * mouse. Choosing an item may open or close menus, safely.
 */
class MenuStack {
public:
    bool empty() const { return _menus.empty(); }
    Menu &top() { return _menus.back(); }
    size_t size() const { return _menus.size(); }
    void push(Menu m);
    void pop();
    void clear() {
        _menus.clear();
        _hits.clear();
    }

    /** Up or down a line (skipping ones that can't be chosen), and the rest; each says whether it did anything. */
    ///@{
    bool move(int delta);
    bool adjust(int delta);
    bool choose();
    bool back();
    ///@}
    /** The mouse: pointing at a line picks it, a click chooses it. */
    ///@{
    bool hover(int x, int y);
    bool click(int x, int y);
    ///@}

    /**
     * Draws the top menu over the screen, in the middle.
     * @param scale the text's size and the box's with it, of their usual (1 to 1.5); kept within the screen
     */
    void draw(Canvas &c, float scale = 1);

private:
    struct Hit {
        int index;
        int x;
        int y;
        int w;
        int h;
    };
    std::vector<Menu> _menus;
    std::vector<Hit> _hits; // where the items were drawn last
};

} // namespace reluva::strata
