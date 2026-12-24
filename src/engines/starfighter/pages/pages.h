// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/starfighter/game/game_data.h"
#include "image/image.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// The pages of Starfighter's data viewer (viewer.cpp): each has a list of
// things at the left of an RGBA32 screen, the one chosen beside it, and two
// lines about it underneath.

namespace reluva::starfighter {

constexpr int kPageW = 960;
constexpr int kPageH = 600;
constexpr int kListW = 260;
constexpr int kInfoH = 28;
constexpr int kViewW = kPageW - kListW; ///< where the thing chosen is drawn
constexpr int kViewH = kPageH - kInfoH;

/** Drawing the pages share (page.cpp), into any RGBA32 surface. */
///@{
void fillRect(Surface &s, int x, int y, int w, int h, Color c);
void drawCheckerboard(Surface &s);
/** An image in the surface's middle, over what's there: made larger by whole numbers, or smaller to fit. */
void drawFitted(Surface &s, const image::Image &img);
/** Lines of Windows-1252 text from the `first`, as many as fit. */
void drawLines(Surface &s, const std::vector<std::string> &lines, size_t first);
/** How many lines drawLines() fits. */
size_t linesShown();
///@}

/**
 * A page of the viewer: a list, and what's chosen in it. Its time is the
 * viewer's clock, so `reluva-tool starfighter page` can draw one after
 * given keys and times as the viewer would.
 *
 * Up and Down, Page Up and Page Down, Home and End choose; typing goes to
 * the next name that starts so.
 */
class Page {
public:
    Page(Surface &screen, const GameData &data) : _screen(screen), _data(data) {}
    virtual ~Page() = default;

    /** "Models", "Pictures"... */
    virtual const char *name() const = 0;
    size_t count() const { return _names.size(); }
    /** Shows the page at `nowMs`. */
    void activate(uint64_t nowMs);
    /** Stops what it plays, when another page is shown. */
    virtual void deactivate() {}
    void handleKey(uint32_t key, uint64_t nowMs);
    /** Chooses the thing of that name, in any case; false for none. */
    bool choose(std::string_view name, uint64_t nowMs);
    /** Plays on to `nowMs`. */
    void update(uint64_t nowMs);
    /** What the window's title says. */
    std::string title() const;

protected:
    /** Reads the thing chosen; what's wrong with it is shown for it. */
    virtual Error load(size_t index, uint64_t nowMs) = 0;
    /** Draws it into `view`, which is black, and gives the lines about it. */
    virtual void draw(Surface &view, uint64_t nowMs, std::string &line1, std::string &line2) = 0;
    /** A key the list doesn't take; false if the page doesn't either. */
    virtual bool pressed(uint32_t key, uint64_t nowMs) {
        (void)key;
        (void)nowMs;
        return false;
    }
    /** Whether it changes with time, and is drawn again and again. */
    virtual bool moving() const { return false; }

    const GameData &data() const { return _data; }
    size_t chosen() const { return _chosen; }

    std::vector<std::string> _names; ///< the list, filled when the page is made

private:
    void show(size_t index, uint64_t nowMs);
    void redraw(uint64_t nowMs);

    Surface &_screen;
    const GameData &_data;
    Surface _view;
    size_t _chosen = 0;
    Error _wrong = Error::success();
    std::string _typed;
    uint64_t _typedAt = 0;
};

/** Each page (<name>_page.cpp, but the last two: text_pages.cpp); `mixer` may be null, for no sound. */
///@{
std::unique_ptr<Page> makeModelPage(Surface &screen, const GameData &data);
std::unique_ptr<Page> makePicturePage(Surface &screen, const GameData &data);
std::unique_ptr<Page> makeFontPage(Surface &screen, const GameData &data);
std::unique_ptr<Page> makeSoundPage(Surface &screen, const GameData &data, audio::Mixer *mixer);
std::unique_ptr<Page> makeMoviePage(Surface &screen, const GameData &data, audio::Mixer *mixer);
std::unique_ptr<Page> makeMissionPage(Surface &screen, const GameData &data);
std::unique_ptr<Page> makeClassPage(Surface &screen, const GameData &data);
std::unique_ptr<Page> makeTextPage(Surface &screen, const GameData &data);
///@}

/** The pages, in the order Tab goes through them. */
std::vector<std::unique_ptr<Page>> makePages(Surface &screen, const GameData &data, audio::Mixer *mixer);

} // namespace reluva::starfighter
