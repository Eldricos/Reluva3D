// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "engines/botf/formats/buildings.h"
#include "engines/botf/formats/planet_populations.h"
#include "engines/botf/game/game_state.h"
#include "engines/botf/game/production.h"
#include "engines/botf/ui/layout_screen.h"

#include <string>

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
    /** Shows the system `system` (its number in systInfo) of `state`, which must outlive the screen while it's shown. */
    void open(const GameState &state, int system);
    /** The system shown, or -1. */
    int system() const { return _system; }
    /** The tab shown. */
    Tab tab() const { return _tab; }
    /** Shows a tab, from its first buildings. */
    void showTab(Tab tab);
    /**
     * Acts on an event: the pointer lights the button under it, and a
     * click on a tab shows it; the Structures tab's back and next scroll
     * its buildings. Build List and Shipbuilding aren't drawn yet, and
     * leave the tab shown.
     * @return Whether the screen changed.
     */
    bool handle(const Event &e);
    /** Draws the frame, the system's figures, its build queue and the tab's panel; not the strip. */
    void draw(Surface &screen) const;
    /** The time, in milliseconds, for a pulsing button; the engine's, each frame. */
    using LayoutScreen::setTime;

private:
    // A heading in a text box, in the font of "SYSTEM INFO".
    void drawHeading(Surface &screen, int32_t textBox, const std::string &text) const;
    void drawInfo(Surface &screen, const SystemProduction &p) const;
    void drawQueue(Surface &screen) const;
    void drawProduction(Surface &screen, const SystemProduction &p) const;
    void drawEnergy(Surface &screen, const SystemProduction &p) const;
    void drawStructures(Surface &screen, const SystemProduction &p) const;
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

    const GameState *_state = nullptr;
    int _system = -1;
    int _empire = 1;
    char _letter = 'h';
    Tab _tab = Tab::kProduction;
    int _production = -1; // the tabs' panels
    int _energy = -1;
    int _structures = -1;
    int _firstStructure = 0; // the first building the Structures tab shows
    Buildings _buildings;
    PlanetBonuses _bonuses;
};

} // namespace reluva::botf
