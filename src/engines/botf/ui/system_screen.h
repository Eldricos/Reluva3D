// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "engines/botf/formats/buildings.h"
#include "engines/botf/formats/planet_populations.h"
#include "engines/botf/formats/ship_classes.h"
#include "engines/botf/game/build_list.h"
#include "engines/botf/game/build_queue.h"
#include "engines/botf/game/game_state.h"
#include "engines/botf/game/production.h"
#include "engines/botf/ui/layout_screen.h"

#include <string>
#include <utility>
#include <vector>

// The system screen (?solars.wdf, the empire's letter first): one of the
// player's systems, what its people make and what it builds, with a tab
// for each part of it. The system strip along its foot is the galaxy
// screen's, which the engine draws over it
// (docs/engines/botf/systems/system-screen.md).

namespace reluva::botf {

/** The system screen: its frame, the system's figures and build queue, and its tabs' panel. */
class SystemScreen : LayoutScreen {
public:
    /** Its tabs, by their buttons' ids in the layout. */
    enum class Tab {
        kProduction = 2002,
        kEnergy = 2005,
        kBuildList = 2004,
        kShipbuilding = 2007,
        kStructures = 2003,
    };

    /** Draws with `assets` and `lexicon`, which must outlive it. */
    SystemScreen(Assets &assets, const Lexicon &lexicon) : LayoutScreen(assets, lexicon) {}
    /**
     * Reads the layouts and tables of `empire`'s screen (0 Cardassians to
     * 4 Romulans); fails if a layout lacks a widget the screen needs.
     * Without edifice.bst or planboni.bin, the systems show no buildings or
     * no planets' bonuses.
     */
    Error load(int empire);
    /**
     * Shows the system `system` (its number in systInfo) of `state`, which
     * must outlive the screen while it's shown; the screen changes its queue.
     */
    void open(GameState &state, int system);
    /** The system shown, or -1. */
    int system() const { return _system; }
    /** The tab shown. */
    Tab tab() const { return _tab; }
    /** Shows a tab, from its first buildings. */
    void showTab(Tab tab);
    /**
     * Acts on an event: the pointer lights the button under it, and a
     * click on a tab shows it; the Structures tab's back and next scroll
     * its buildings, and a click on a row of the Build List's or
     * Shipbuilding's list shows its details, their arrows scrolling it.
     * Build adds the row chosen to the build queue, and a click on a
     * queued item takes it off.
     * @return Whether the screen changed.
     */
    bool handle(const Event &e);
    /** Draws the frame, the system's figures, its build queue and the tab's panel; not the strip. */
    void draw(Surface &screen) const;
    /** The time, in milliseconds, for a pulsing button; the engine's, each frame. */
    using LayoutScreen::cancelPointerInput;
    using LayoutScreen::setTime;

private:
    // A heading in a text box, in the font of "SYSTEM INFO".
    void drawHeading(Surface &screen, int32_t textBox, const std::string &text) const;
    void drawInfo(Surface &screen, const SystemProduction &p) const;
    void drawQueue(Surface &screen) const;
    // A queued item's pictures' name and its name; empty for none.
    std::pair<std::string, std::string> queuedLook(const QueuedBuild &item) const;
    // Dims the buttons that can't be used.
    void dimButtons();
    void drawProduction(Surface &screen, const SystemProduction &p) const;
    void drawEnergy(Surface &screen, const SystemProduction &p) const;
    void drawStructures(Surface &screen, const SystemProduction &p) const;
    void drawBuildList(Surface &screen, const SystemProduction &p) const;
    // The list's chosen row's picture and details.
    void drawChoice(Surface &screen, const BuildChoice &c) const;
    void drawShip(Surface &screen, const ShipClass &ship) const;
    // A line of the details from the `line`th, wrapped if long, with a figure
    // at the right of its last; returns the next line.
    int drawDetail(Surface &screen, int line, const std::string &label, const std::string &figure, Color color) const;
    // How many of the list's rows fit under its headings.
    int listRows() const;
    // A building's name in the Structures tab's box for it.
    void drawName(Surface &screen, int32_t textBox, const std::string &text) const;
    // How many kinds of building the system has, for the Structures tab.
    int structureCount() const;
    // The size of cells (0 the largest, to 4) that `count` of fit in a slider.
    int cellSize(int count) const;
    // A slider's first `count` cells of a size, the first `on` of them lit.
    void drawCells(Surface &screen, int32_t slider, int size, int count, int on) const;
    // A line of text in a text box, ending `margin` pixels short of its right.
    void drawRight(Surface &screen, int32_t textBox, const std::string &text, Color color, int margin) const;

    GameState *_state = nullptr;
    int _system = -1;
    int _empire = 1;
    char _letter = 'h';
    Tab _tab = Tab::kProduction;
    int _production = -1; // the tabs' panels
    int _energy = -1;
    int _builds = -1; // Build List's and Shipbuilding's
    int _structures = -1;
    std::vector<BuildChoice> _choices; // the Build List's or Shipbuilding's
    int _chosen = 0;                   // the one whose details are shown
    int _firstChoice = 0;              // the first row shown
    int _firstStructure = 0;           // the first building the Structures tab shows
    Buildings _buildings;
    PlanetBonuses _bonuses;
    ShipClasses _ships;
};

} // namespace reluva::botf
