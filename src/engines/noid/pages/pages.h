// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The pages of Avoid the Noid's data viewer (viewer.cpp): each draws into
// a 640 by 428 RGBA32 screen, the game's own doubled, with two lines of
// information under it.

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/noid/game_data.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::noid {

constexpr int kPageW = 640;
constexpr int kPageH = 428;
constexpr int kViewH = 400; // what's above the information lines

/** Drawing the pages share (pages.cpp). */
///@{
void fillRect(Surface &s, int x, int y, int w, int h, Color c);
/** The outline of the same rectangle, a pixel wide. */
void frameRect(Surface &s, int x, int y, int w, int h, Color c);
/** A picture with its top left at (x, y), each pixel `scale` pixels square. */
void drawPicture(Surface &s, const Picture &picture, int x, int y, int scale);
/** The same for a sprite, its clear pixels left out. */
void drawSprite(Surface &s, const Sprite &sprite, int x, int y, int scale);
/** The information lines under the page. */
void drawInfo(Surface &s, const std::string &line1, const std::string &line2);
///@}

/**
 * One page of the viewer. Its keys are the viewer's but for Tab and Esc,
 * and its time the viewer's clock, so `reluva-tool noid page` can draw one
 * after given keys and times as the viewer would.
 */
class Page {
public:
    virtual ~Page() = default;
    /** Its name, which the tool takes in any case. */
    virtual const char *name() const = 0;
    /** Draws the page as it's shown, at `nowMs`. */
    virtual void activate(uint64_t nowMs) = 0;
    /** Stops its sound when another page is shown. */
    virtual void deactivate() {}
    /** A key pressed on the page. */
    virtual void handleKey(uint32_t key, uint64_t nowMs) = 0;
    /** Plays on to `nowMs`, drawing the page again if it changes. */
    virtual void update(uint64_t nowMs) { (void)nowMs; }
};

/** Each page (picture_page.cpp, animation_page.cpp, floor_page.cpp, sound_page.cpp). */
///@{
std::unique_ptr<Page> makePicturePage(Surface &screen, const GameData &data);
std::unique_ptr<Page> makeAnimationPage(Surface &screen, const GameData &data);
std::unique_ptr<Page> makeFloorPage(Surface &screen, const GameData &data);
/** `mixer` is the engine's, playing into the System's output; null for no sound. */
std::unique_ptr<Page> makeSoundPage(Surface &screen, const GameData &data, audio::Mixer *mixer);
///@}

/** The pages, in the order Tab goes through them. */
std::vector<std::unique_ptr<Page>> makePages(Surface &screen, const GameData &data, audio::Mixer *mixer);

} // namespace reluva::noid
