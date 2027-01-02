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
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::phoenixvr {

/**
 * A button of a panel or of a box asking first (0x403fb0): its pictures,
 * placed by its middle, the box the mouse takes, its tip, and what the mouse
 * last did to it.
 */
struct Button {
    std::string name; // its picture's, data/<name>.tga
    int x = 0;        // its middle, on the 640 x 480 screen
    int y = 0;
    int halfWidth = 0; // the box's, from the middle (0x404673)
    int halfHeight = 0;
    std::string tip;    // its tip's text, from the program's own table (0x47cbe0); "" for none
    bool check = false; // a check box (0x4045a0): `<name>_down` drawn when on, nothing when over
    bool shown = true;  // a button not shown isn't drawn and takes no mouse
    image::Image picture;
    image::Image over; // `<name>_over`, with the pointer over it (+0x35c)
    image::Image down; // `<name>_down`, held down, or a check box's when on (+0x460)
    image::Image tipPicture;
    bool hovered = false; // the pointer over it at its last frame (+8)
    bool held = false;    // pressed with the pointer over it, and not let go (+9)

    /** Whether a point of the screen is on it, edges in. */
    bool contains(int px, int py) const {
        return px >= x - halfWidth && px <= x + halfWidth && py >= y - halfHeight && py <= y + halfHeight;
    }

    /**
     * A frame's mouse, as the game's buttons take it (0x404240, 0x404640):
     * over it, held while `pressed`; let go over it after being held, a
     * click. Off it, a button held is let go only while still pressed, so
     * one let go in the frame the pointer left it clicks when the pointer
     * comes back over it.
     * @return Whether it was clicked.
     */
    bool track(int px, int py, bool pressed);
};

/**
 * A slider of a few steps (0x4035c0): its track, `Slider`, by its middle,
 * and its knob, `SliderBall` (`_down` while held), on the step it's at.
 */
struct Slider {
    int x = 0; // the track's middle, on the 640 x 480 screen
    int y = 0;
    int halfWidth = 0;
    int halfHeight = 0;
    int steps = 1;
    int step = 0;
    bool held = false; // pressed with the pointer on the track (+9)
    std::string tip;
    image::Image track;
    image::Image knob;
    image::Image knobDown;
    image::Image tipPicture;

    /** Whether a point is on the track: 10 short of each end (0x403b7b). */
    bool contains(int px, int py) const {
        return px >= x - halfWidth + 10 && px <= x + halfWidth - 10 && py >= y - halfHeight && py <= y + halfHeight;
    }

    /**
     * A frame's mouse (0x403b30): pressed on the track, the step under the
     * pointer, the track cut in `steps` equal parts; it moves while held,
     * not when let go.
     * @return Whether the step changed.
     */
    bool trackMouse(int px, int py, bool pressed);

    /**
     * The knob's middle (0x403dc1): 10 in from the track's left end on the
     * first step, as far from its right on the last, and 3 down.
     */
    std::pair<int, int> knobMiddle() const;
};

/** The loading and saving menus' six slots (0x4312e8): 134 x 120 each, by their middles. */
constexpr int kSaveSlots = 6;

/** The boxes that ask first (0x40c270), as `winmsgs.txt`'s lines: to leave, to load, to save. */
enum class Ask { kNone = -1, kQuit, kLoad, kSave };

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

    /**
     * Reads the buttons' pictures and makes their tips, the frame
     * (`inter.tga`), the notebook's paper, the font, items.txt, and the
     * boxes that ask (`window1`, `winmsgs.txt`); the pictures in `colour`,
     * and drawn in it. Each tip is shown as `tips` has it in place of its
     * English, where it has: a translation's (T47).
     */
    Error load(const Folder &game, const Folder &level, ColourDepth colour = ColourDepth::kHigh,
               const std::map<std::string, std::string> &tips = {});

    /** The tips' English, each once, as the program has them. */
    static std::vector<std::string> tipTexts();

    /** Each tip's English with the x of the middle of a button or slider it's shown over, once a place. */
    static std::vector<std::pair<std::string, int>> tipPlaces();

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

    /** The box shown over the panel, and its question; only its buttons take the mouse then (0x40b28f). */
    ///@{
    Ask asking() const { return _asking; }
    void ask(Ask box) { _asking = box; }
    ///@}

    /**
     * A frame's mouse at a point of the screen: the box's buttons, or with
     * none the current panel's, each as Button::track (0x40b294, 0x40b2c1);
     * the pointer kept for the tip.
     * @param pressed Whether a mouse button is held.
     * @return The button clicked, or nullptr.
     */
    const Button *track(int x, int y, bool pressed);

    /** The options' slider for the filter (0x429550): its step, 0 to 2, the filter's mode. */
    ///@{
    int filterStep() const { return _filter.step; }
    void setFilterStep(int step) { _filter.step = step; }
    ///@}

    /** Whether a point is on a slider of the current panel, with no box shown. */
    bool onSlider(int x, int y) const;

    /** The box's button, or with no box the current panel's, under a point of the screen, or nullptr. */
    const Button *buttonAt(int x, int y) const;

    /** The current panel's button by its picture's name, shown or not, or nullptr. */
    const Button *findButton(std::string_view name) const;

    /** An item's name, its line of items.txt. */
    const std::string &itemName(int number) const;

    /** The font the notebook and the item's name are written in, in its own colours (reduceAsWritten). */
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
    void drawButton(Surface &out, const Button &b, bool on) const;
    void drawInventory(Surface &out, const PanelView &view) const;
    std::vector<Button> *tracked();
    const Button *tipShown() const;

    std::array<std::vector<Button>, kCount> _buttons;
    std::vector<Button> _boxButtons;
    ColourDepth _colour = ColourDepth::kHigh;
    Slider _filter;
    bool _tipOnSlider = false;
    std::array<image::Image, 3> _boxes; // `window1` with each question written in
    Ask _asking = Ask::kNone;
    int _tipPanel = -1; // whose tip is shown, by the pointer: a panel, kCount the box, -1 none
    size_t _tipButton = 0;
    int _pointerX = 0;
    int _pointerY = 0;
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
