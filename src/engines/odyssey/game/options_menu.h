// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The Options menu, from the main menu: its screens' switches, sliders and
// choices setting the options swkotor.ini keeps
// (systems/options.md).

#include "common/events.h"
#include "common/types.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/game/key_mapping.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/controls.h"
#include "engines/odyssey/kotor/options.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::odyssey {

namespace kotor {
class Resources;
}

/** The Options menu's screens Reluva has. */
enum class OptionsScreen {
    kMain,
    kGameplay,
    kAutoPause,
    kGraphics,
    kSound,
    kMouse,
    kFeedback,
    kResolution,
    kGraphicsAdvanced,
    kSoundAdvanced
};

/** The layout a screen is drawn from: "optionsmain", "optgameplay" and the like. */
const char *optionsLayout(OptionsScreen screen);

/** The Options menu: one screen at a time, centred in the window. */
class OptionsMenu {
public:
    /**
     * Reads every screen's layout and the difficulties' names, and starts
     * on the first screen with `options` and the actions' `keys` (by
     * kotor::controlTable()'s order). `resources` is kept, for the Key
     * Mapping screen's files.
     */
    Error open(const kotor::Resources &resources, GUIPainter &painter, const kotor::GameOptions &options,
               const std::vector<kotor::KeyCode> &keys, int width, int height);

    /** Takes a pointer's or key's event. @return true once the menu is closed. */
    bool event(const Event &ev);

    /** Draws the screen into `overlay`, the window's size, over what's there. */
    void draw(Surface &overlay) const;

    /** The options as the menu has set them. */
    const kotor::GameOptions &options() const { return _options; }

    /**
     * The window's size the Screen Resolution screen has chosen, from
     * those the game takes (menus.md); setResolution() gives the one
     * there is.
     */
    std::pair<int, int> resolution() const { return _resolution; }
    void setResolution(int width, int height) { _resolution = {width, height}; }

    /** The actions' keys as the Key Mapping screen has set them. */
    const std::vector<kotor::KeyCode> &keys() const { return _keys; }

    /** Whether the Key Mapping screen is open, over the Gameplay screen. */
    bool mappingKeys() const { return _mappingKeys; }

    OptionsScreen screen() const { return _screen; }

    /** The control under the pointer, its tag in upper case as the layout gives it; empty for none. */
    const std::string &hovered() const { return _hovered; }

private:
    struct Page {
        GUILayout layout;
    };
    const Page &page() const { return _pages[size_t(_screen)]; }
    const GUIControl *controlAt(int x, int y) const;
    void press(const GUIControl &c);
    void slide(const GUIControl &c, int x);
    void resetScreen();
    GUIExtent box() const;
    std::map<std::string, GUIControlState> stateOf(OptionsScreen screen) const;
    int feedbackRowAt(int x, int y) const;
    void scrollFeedback(int by);
    void drawFeedback(Surface &overlay) const;
    int resolutionRowAt(int x, int y) const;
    void drawResolutions(Surface &overlay) const;
    void chooseResolution(int row);
    void leaveAdvanced(bool keep);

    const kotor::Resources *_resources = nullptr;
    GUIPainter *_painter = nullptr;
    std::vector<Page> _pages;
    std::vector<kotor::KeyCode> _keys;
    KeyMapping _mapping;
    bool _mappingKeys = false;
    std::vector<uint32_t> _difficulties; // difficultyopt.2da's names, by level
    kotor::GameOptions _options;
    kotor::GameOptions _beforeAdvanced;  // the options an Advanced screen's Cancel puts back
    std::vector<uint32_t> _texturePacks; // texture quality's names, by level
    OptionsScreen _screen = OptionsScreen::kMain;
    int _width = 0;
    int _height = 0;
    std::string _hovered;
    std::string _pressed;
    bool _sliding = false;
    int _feedbackTop = 0;      // the Feedback list's first row shown
    int _feedbackHovered = -1; // its row under the pointer
    int _feedbackPressed = -1;
    uint32_t _feedbackText = 0xffffffff; // LB_DESC's: the last row hovered's description
    std::pair<int, int> _resolution{800, 600};
    int _resolutionHovered = -1;
    int _resolutionPressed = -1;
};

} // namespace reluva::odyssey
