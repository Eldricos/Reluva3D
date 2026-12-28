// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The Options menu's Key Mapping screen: the actions of a page as a list,
// a row chosen to give its action the next key pressed
// (systems/controls.md).

#include "common/events.h"
#include "common/types.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/kotor/controls.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::odyssey {

namespace kotor {
class Resources;
}
class GUIPainter;

/** What became of the Key Mapping screen after an event. */
enum class KeyMappingResult { kOpen, kAccepted, kCancelled };

/** The Key Mapping screen, 640 x 480, centred in the window. */
class KeyMapping {
public:
    /**
     * Reads its two layouts, the actions' labels from keymap.2da and the
     * keys' names from bindablekeys.2da, and starts on the movement page
     * with `keys` (by kotor::controlTable()'s order).
     */
    Error open(const kotor::Resources &resources, GUIPainter &painter, const std::vector<kotor::KeyCode> &keys,
               int width, int height);

    /** Takes a pointer's or key's event. */
    KeyMappingResult event(const Event &ev);

    /** Draws the screen, and the key's box over it while one is awaited, into `overlay`. */
    void draw(Surface &overlay) const;

    /** The keys as the screen has set them. */
    const std::vector<kotor::KeyCode> &keys() const { return _keys; }

    /** The page shown: 0 movement, 1 the game, 2 the mini-games. */
    int page() const { return _page; }

    /** The actions on the page, by kotor::controlTable()'s index, in their order. */
    const std::vector<size_t> &rows() const { return _rows; }

    /** The action awaiting a key, or -1. */
    int awaiting() const { return _awaiting; }

    /** The text a row shows: its label, a colon and its key's name. */
    std::string rowText(size_t action) const;

private:
    struct KeyName {
        uint32_t strref = 0xffffffff;
        bool bindable = false;
    };
    void showPage(int page);
    void giveKey(kotor::KeyCode code);
    GUIExtent box(const GUILayout &layout) const;
    std::string text(uint32_t strref) const;
    const GUIControl *controlAt(const GUILayout &layout, int x, int y) const;
    int rowAt(int x, int y) const;
    int visibleRows() const;

    GUIPainter *_painter = nullptr;
    GUILayout _list;
    GUILayout _entry;
    std::vector<uint32_t> _labels;       // keymap.2da's actionstrref, by action
    std::vector<uint32_t> _descriptions; // its descstrref
    std::vector<KeyName> _keyNames;      // bindablekeys.2da's, by row
    std::vector<kotor::KeyCode> _keys;
    std::vector<size_t> _rows;
    int _page = 0;
    int _first = 0; // the first row shown
    int _awaiting = -1;
    uint32_t _note = 0xffffffff; // the key's box's complaint, if any
    int _width = 0;
    int _height = 0;
    std::string _hovered;
    std::string _pressed;
    int _hoveredRow = -1;
};

} // namespace reluva::odyssey
