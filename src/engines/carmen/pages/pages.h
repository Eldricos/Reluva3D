// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/carmen/game_data.h"
#include "graphics/draw.h"
#include "image/image.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// The pages of Carmen Sandiego's data viewer (viewer.cpp): each draws into
// an RGBA32 screen, with two lines of information at its foot.

namespace reluva::carmen {

constexpr int kPageW = 640;
constexpr int kPageH = 466;
constexpr int kViewH = 440; // what's above the information lines

/** Drawing the pages share (pages.cpp). */
///@{
void fillRect(Surface &screen, const Rect &rect, Color color);
void drawInfo(Surface &screen, const std::string &line1, const std::string &line2);
/** An image with its top left at (x, y), each pixel `scale` pixels square, its clear pixels left out. */
void drawImage(Surface &screen, const image::Image &image, int x, int y, int scale);
/** One of the game's texts in lines of at most `columns` characters, cut at spaces. */
std::vector<std::string> wrapText(const std::string &text, int columns);
///@}

/** Lines of text in a part of the screen, moved through by the keys. */
class TextPanel {
public:
    explicit TextPanel(Rect area) : _area(area) {}
    int columns() const;
    /** Shows other lines, from the first. */
    void show(std::vector<std::string> lines);
    /** Up and Down, and Page Up and Page Down: whether the key was one of them. */
    bool handleKey(uint32_t key);
    /** @param marked A line to mark, which is kept in sight; -1 for none. */
    void draw(Surface &screen, int marked = -1);

private:
    int rows() const;

    Rect _area;
    std::vector<std::string> _lines;
    int _top = 0;
};

/** Words in place of the names a text can call for, which change with the game: "{he}" for a thief's "he" or "she". */
Names nameMarks();

/**
 * Moves `current` through `count` things: Left and Right by one, Home and
 * End to the first and last.
 * @return Whether the key was one of them.
 */
bool stepThrough(uint32_t key, int count, int &current);

/** One page of the viewer. Its keys are the viewer's but for Tab and Esc. */
class Page {
public:
    virtual ~Page() = default;
    /** Its name, which `reluva-tool carmen page` takes in any case. */
    virtual const char *name() const = 0;
    virtual void draw(Surface &screen) = 0;
    virtual void handleKey(uint32_t key) = 0;
    /** Stops what it plays, as another page is shown. */
    virtual void leave() {}
};

/** The pages, in the order Tab goes through them. `mixer` is null for no sound; both outlive the pages. */
std::vector<std::unique_ptr<Page>> makePages(const GameData &data, audio::Mixer *mixer);

/** Each page (place_page.cpp, picture_page.cpp, text_page.cpp, sound_page.cpp). */
///@{
std::unique_ptr<Page> makePlacePage(const GameData &data);
std::unique_ptr<Page> makePicturePage(const GameData &data);
std::unique_ptr<Page> makeTextPage(const GameData &data);
std::unique_ptr<Page> makeSoundPage(const GameData &data, audio::Mixer *mixer);
///@}

} // namespace reluva::carmen
