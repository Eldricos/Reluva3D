// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/scoobydoo/game/game_data.h"
#include "graphics/cursor.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

// The pages of Scooby-Doo's data viewer (viewer.cpp): each draws into a
// 640 by 506 RGBA32 screen, the game's 640 by 480 with two lines of
// information under it.

namespace reluva::scoobydoo {

constexpr int kPageW = 640;
constexpr int kPageH = 506;
constexpr int kPictureH = 480; // what's above the information lines

/** Drawing the pages share (pages.cpp). */
///@{
void fillRect(Surface &s, int x, int y, int w, int h, Color c);
void drawCheckerboard(Surface &s, int h);
/** The information lines under the picture. */
void drawInfo(Surface &s, const std::string &line1, const std::string &line2 = {});
/** An image with its top left at (x, y), each pixel `scale` pixels square, its clear pixels left out. */
void drawImage(Surface &s, const image::Image &img, int x, int y, int scale = 1);
/** Rows of text over the picture's place, its top `h` pixels, scrolled to show row `current`, which is marked. */
void drawList(Surface &s, const std::vector<std::string> &rows, int current, int h = kPictureH);
///@}

/**
 * One page of the viewer. Its keys are the viewer's but for Tab and Esc,
 * and its time the viewer's clock, so `reluva-tool scoobydoo page` can
 * draw one after given keys and times as the viewer would.
 */
class Page {
public:
    virtual ~Page() = default;
    /** Its name, which the tool takes in any case: "Scenes", "Pictures"... */
    virtual const char *name() const = 0;
    /** How many things it shows; the viewer skips a page with none. */
    virtual size_t count() const = 0;
    /** Draws the page as it's shown, at `nowMs`. */
    virtual void activate(uint64_t nowMs) = 0;
    /** Stops its sound when another page is shown. */
    virtual void deactivate() {}
    /** A key pressed on the page. */
    virtual void handleKey(uint32_t key, uint64_t nowMs) = 0;
    /** The left button pressed at (x, y) on the page. */
    virtual void handleClick(int x, int y, uint64_t nowMs) {
        (void)x;
        (void)y;
        (void)nowMs;
    }
    /** The left button let go at (x, y) on the page. */
    virtual void handleRelease(int x, int y, uint64_t nowMs) {
        (void)x;
        (void)y;
        (void)nowMs;
    }
    /** The pointer moved to (x, y) on the page. */
    virtual void handleMove(int x, int y) {
        (void)x;
        (void)y;
    }
    /**
     * The pointer to show at `nowMs`, kept by the page until it shows
     * another; null for the system's.
     */
    virtual const Cursor *cursor(uint64_t nowMs) {
        (void)nowMs;
        return nullptr;
    }
    /** Plays on to `nowMs`, drawing the page again if it changes. */
    virtual void update(uint64_t nowMs) { (void)nowMs; }
    /** What the window's title says. */
    virtual std::string title() const = 0;
};

/** Each page (scene_page.cpp, film_page.cpp, picture_page.cpp, sound_page.cpp, script_page.cpp). */
///@{
/** `saves` is the game's save folder, as saveFolder() gives it, or none: the page then only notes its saves. */
std::unique_ptr<Page> makeScenePage(Surface &screen, GameData &data, audio::Mixer *mixer,
                                    const std::filesystem::path &saves = {});
std::unique_ptr<Page> makeFilmPage(Surface &screen, GameData &data, audio::Mixer *mixer);
std::unique_ptr<Page> makePicturePage(Surface &screen, GameData &data);
std::unique_ptr<Page> makeSoundPage(Surface &screen, GameData &data, audio::Mixer *mixer);
std::unique_ptr<Page> makeScriptPage(Surface &screen, GameData &data);
///@}

/**
 * The pages, in the order Tab goes through them: the scenes played with
 * their sequences, the films, the pictures, the sounds, and the scripts'
 * entries.
 *
 * @param mixer The engine's, playing into the System's output; null for
 *     no sound.
 * @param saves The game's save folder, for the scenes' saves; none for
 *     the saves only noted.
 */
std::vector<std::unique_ptr<Page>> makePages(Surface &screen, GameData &data, audio::Mixer *mixer,
                                             const std::filesystem::path &saves = {});

} // namespace reluva::scoobydoo
