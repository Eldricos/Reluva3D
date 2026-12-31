// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/hasbroclassic/game/game_files.h"
#include "image/image.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// The pages of the card games' data viewer (viewer.cpp): each draws into
// an 800 by 626 RGBA32 screen, the game's 800 by 600 with two lines of
// information under it.

namespace reluva::hasbroclassic {

constexpr int kPageW = 800;
constexpr int kPageH = 626;
constexpr int kPictureH = 600; // what's above the information lines

/** Drawing the pages share (pages.cpp). */
///@{
void fillRect(Surface &s, int x, int y, int w, int h, Color c);
/** The information lines under the picture. */
void drawInfo(Surface &s, const std::string &line1, const std::string &line2 = {});
/** Rows of text over the picture's place, scrolled to show row `current`, which is marked unless it's -1. */
void drawList(Surface &s, const std::vector<std::string> &rows, int current, int x = 0, int w = kPageW);
///@}
/** Moves `current` among `count` by Home, End and the keys for one and for `page`; false for another key. */
bool moveBy(uint32_t key, uint32_t back, uint32_t on, int page, int count, int &current);

/**
 * One page of the viewer. Its keys are the viewer's but for Tab and Esc,
 * and its time the viewer's clock, so `reluva-tool hasbroclassic page`
 * can draw one after given keys and times as the viewer would.
 */
class Page {
public:
    virtual ~Page() = default;
    /** Its name, which the tool takes in any case: "Menus", "Pictures"... */
    virtual const char *name() const = 0;
    /** How many things it shows; the viewer skips a page with none. */
    virtual size_t count() const = 0;
    /** Draws the page as it's shown, at `nowMs`. */
    virtual void activate(uint64_t nowMs) = 0;
    /** Stops its sound when another page is shown. */
    virtual void deactivate() {}
    /** A key pressed on the page. */
    virtual void handleKey(uint32_t key, uint64_t nowMs) = 0;
    /** Plays on to `nowMs`, drawing the page again if it changes. */
    virtual void update(uint64_t nowMs) { (void)nowMs; }
    /** What the window's title says. */
    virtual std::string title() const = 0;
};

/** Each page (menu_page.cpp, picture_page.cpp, font_page.cpp, sound_page.cpp, movie_page.cpp, text_page.cpp). */
///@{
std::unique_ptr<Page> makeMenuPage(Surface &screen, GameFiles &files);
std::unique_ptr<Page> makePicturePage(Surface &screen, GameFiles &files);
std::unique_ptr<Page> makeFontPage(Surface &screen, GameFiles &files);
std::unique_ptr<Page> makeSoundPage(Surface &screen, GameFiles &files, audio::Mixer *mixer);
std::unique_ptr<Page> makeMoviePage(Surface &screen, GameFiles &files, audio::Mixer *mixer);
std::unique_ptr<Page> makeTextPage(Surface &screen, GameFiles &files);
///@}

/**
 * The pages, in the order Tab goes through them.
 * @param mixer The engine's, playing into the System's output; null for no sound.
 */
std::vector<std::unique_ptr<Page>> makePages(Surface &screen, GameFiles &files, audio::Mixer *mixer);

} // namespace reluva::hasbroclassic
