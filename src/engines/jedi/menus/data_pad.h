// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/objects.h"
#include "engines/jedi/game/automap.h"
#include "engines/jedi/menus/menu.h"
#include "engines/jedi/world/mission.h"

#include <string>
#include <vector>

namespace reluva::jedi {

/** What the data pad shows, but for its frame. What isn't there isn't shown. */
struct DataPadPictures {
    std::vector<Delta> weapons;
    std::vector<Delta> items;
    std::vector<Delta> goals; // the list of them, then what's drawn over it for each one met
    Delta briefing;
    std::vector<Goal> goalList;
    Font numbers; // the map's

    /** Reads a level's. */
    void open(const GameFiles &files, const std::string &level);
};

/**
 * What F1 opens in a mission: the map, what the player has, the goals and
 * the briefing, a page each
 * (docs/engines/jedi/games/darkforces/systems/menus.md#the-data-pad).
 */
class DataPad : public Menu {
public:
    /** All of it has to outlive the menu, which leaves the map as the player had it there. */
    DataPad(MenuScreen &screen, const DataPadPictures &pictures, const Mission &mission, Automap &map);

protected:
    void draw(Canvas &canvas) const override;
    void act(int button) override;
    bool pressKey(uint32_t key, uint16_t mods) override;
    bool looksDown(const MenuButton &button) const override;

private:
    /** The pages, by their buttons' numbers. */
    enum Page { kMap, kWeapons, kItems, kGoals, kBriefing, kPages };

    void turnTo(Page page);
    void moveMap(int button);
    void scroll(int by);
    /** The button a key stands for on the page that's open, or -1. */
    int buttonFor(uint32_t key) const;

    void drawMap(Canvas &canvas) const;
    void drawWeapons(Canvas &canvas) const;
    void drawItems(Canvas &canvas) const;
    void drawGoals(Canvas &canvas) const;
    void drawBriefing(Canvas &canvas) const;

    const DataPadPictures &_shown;
    const Mission &_mission;
    Automap &_map;
    Page _page = kMap;
    int _lastKeyed = -1; // the button a key pressed last, till another button is
    int _scrolled = 0;   // how many of the briefing's rows are above what's seen
    int _mostScrolled = 0;
};

} // namespace reluva::jedi
