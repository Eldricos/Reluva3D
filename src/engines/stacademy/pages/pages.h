// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/stacademy/game/game_files.h"
#include "image/image.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// The pages of Starfleet Academy's data viewer (viewer.cpp): each draws a
// list of files on the left of an RGBA32 screen, the one chosen on its
// right, at the game's own size, and two lines about it underneath.

namespace reluva::stacademy {

constexpr int kListW = 260;
constexpr int kViewW = 640;
constexpr int kViewH = 480;
constexpr int kPageW = kListW + kViewW;
constexpr int kPageH = kViewH + 28;

/** Drawing the pages share, clipped to the screen. */
///@{
void fillRect(Surface &s, int x, int y, int w, int h, Color c);
/** `img` in the view, in its middle, made larger by whole pixels while it fits twice. */
void drawPicture(Surface &s, const image::Image &img);
/** Rows of text in the view, from the first. */
void drawRows(Surface &s, const std::vector<std::string> &rows, size_t first);
/** How many rows drawRows() has room for. */
constexpr size_t kRowsShown = 39;
///@}

/**
 * One page of the viewer. Up, Down, Page Up, Page Down, Home and End
 * choose a file; each kind of page adds its own keys (its file says
 * which). Time is the viewer's clock, so `reluva-tool stacademy page` can
 * draw one after given keys and times as the viewer would.
 */
class Page {
public:
    /** Over the files `names`, drawing into `screen`; both `screen` and `files` must outlive it. */
    Page(Surface &screen, const GameFiles &files, std::vector<std::string> names)
        : _screen(screen), _files(files), _names(std::move(names)) {}
    virtual ~Page() = default;

    /** Its name: "Films". */
    virtual const char *name() const = 0;
    /** How many files it shows; the viewer skips a page with none. */
    size_t count() const { return _names.size(); }
    /** What the window's title says. */
    std::string title() const;

    /** Shows the page. */
    void activate(uint64_t nowMs);
    /** Stops what it plays, when another page is shown. */
    virtual void deactivate() {}
    /** A key pressed on it. */
    void handleKey(uint32_t key, uint64_t nowMs);
    /** Goes to the first file whose name has `part`; false if none does. */
    bool choose(const std::string &part, uint64_t nowMs);
    /** Plays on to `nowMs`. */
    virtual void update(uint64_t nowMs) { (void)nowMs; }

protected:
    /** Loads the file chosen, `data` being what's in it. */
    virtual Error load(const std::vector<uint8_t> &data, uint64_t nowMs) = 0;
    /** Draws it in the view, which is black. */
    virtual void drawView() = 0;
    /** The two lines about it. */
    virtual std::vector<std::string> info() const = 0;
    /** A key of the page's own; false if it has no use for it. */
    virtual bool pageKey(uint32_t key, uint64_t nowMs) {
        (void)key;
        (void)nowMs;
        return false;
    }

    /** Draws everything again. */
    void draw();
    const std::string &file() const { return _names[_current]; }
    const GameFiles &files() const { return _files; }
    Surface &screen() { return _screen; }

private:
    void open(size_t index, uint64_t nowMs);

    Surface &_screen;
    const GameFiles &_files;
    std::vector<std::string> _names;
    size_t _current = 0;
    bool _opened = false;
    Error _error;
};

/** Each page (object_page.cpp, film_page.cpp, picture_page.cpp, sound_page.cpp, text_page.cpp). */
///@{
std::unique_ptr<Page> makeObjectPage(Surface &screen, const GameFiles &files);
std::unique_ptr<Page> makeFilmPage(Surface &screen, const GameFiles &files, audio::Mixer *mixer);
std::unique_ptr<Page> makePicturePage(Surface &screen, const GameFiles &files);
std::unique_ptr<Page> makeSoundPage(Surface &screen, const GameFiles &files, audio::Mixer *mixer);
std::unique_ptr<Page> makeTextPage(Surface &screen, const GameFiles &files);
///@}

/** The pages in the order Tab goes through them. `mixer` plays their sound; null for none. */
std::vector<std::unique_ptr<Page>> makePages(Surface &screen, const GameFiles &files, audio::Mixer *mixer);

} // namespace reluva::stacademy
