// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/agents.h"
#include "engines/jedi/formats/lists.h"
#include "engines/jedi/menus/menu.h"

#include <vector>

namespace reluva::jedi {

/** What a briefing shows. */
struct BriefingPictures {
    std::vector<Delta> parts; // the picture behind it and the buttons
    PartialPalette colors;
    Delta text; // the whole of it, to be scrolled

    /** Reads a mission's; the text has the level's name. */
    Error open(const GameFiles &files, const Briefing &briefing, std::string_view level);
};

/** What a mission is about, and how hard it's to be. */
class BriefingMenu : public Menu {
public:
    /** The pictures have to outlive it. */
    BriefingMenu(MenuScreen &screen, const BriefingPictures &pictures, Difficulty difficulty);

    /** Whether the player goes on the mission. */
    bool accept() { return run() != 0; }
    /** The difficulty chosen, which counts whether they do or not. */
    Difficulty difficulty() const { return _difficulty; }

protected:
    void draw(Canvas &canvas) const override;
    void act(int button) override;
    bool pressKey(uint32_t key, uint16_t mods) override;
    bool looksDown(const MenuButton &button) const override;

private:
    void scroll(int by);

    const BriefingPictures &_briefing;
    Difficulty _difficulty;
    int _scrolled = 0; // how many of the text's rows are above what's seen
    int _mostScrolled = 0;
};

} // namespace reluva::jedi
