// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The pages of Wheel of Fortune's data viewer (viewer.cpp): each draws
// into a screen like the game's own, 320x200 in its four colours.

#include "audio/pc_speaker.h"
#include "common/types.h"
#include "engines/wof/game/shapes.h"
#include "engines/wof/game_data.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::wof {

/** One page. Its keys are all but Tab and Esc, which are the viewer's. */
class Page {
public:
    virtual ~Page() = default;
    /** Draws the page as it's shown, at `nowMs`. */
    virtual void activate(uint64_t nowMs) = 0;
    /** Ends its sound when another page is shown. */
    virtual void deactivate() {}
    /** A key pressed on the page. */
    virtual void handleKey(uint32_t key, uint64_t nowMs) = 0;
    /** Plays on to `nowMs`, drawing the page again if it changes. */
    virtual void update(uint64_t nowMs) { (void)nowMs; }
    /** What the window's title says of it. */
    virtual std::string title() const = 0;
};

/** Text at a letter's place on the page: 40 columns, 25 rows. */
void drawText(Surface &screen, int column, int row, const std::string &text, Ink ink = kGreen);

/** The pages, in the order Tab goes through them; what's given must outlive them. */
std::vector<std::unique_ptr<Page>> makePages(Surface &screen, const GameData &data, audio::PCSpeaker &speaker);

/** Each page (its file has its keys). */
///@{
std::unique_ptr<Page> makeScreenPage(Surface &screen, const GameData &data, audio::PCSpeaker &speaker);
std::unique_ptr<Page> makeWheelPage(Surface &screen, const GameData &data);
std::unique_ptr<Page> makeHostessPage(Surface &screen, const GameData &data);
std::unique_ptr<Page> makeTunePage(Surface &screen, const GameData &data, audio::PCSpeaker &speaker);
std::unique_ptr<Page> makePuzzlePage(Surface &screen, const GameData &data);
std::unique_ptr<Page> makeChampionPage(Surface &screen, const GameData &data);
///@}

} // namespace reluva::wof
