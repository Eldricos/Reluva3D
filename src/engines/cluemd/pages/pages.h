// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/cluemd/formats/pictures.h"
#include "engines/cluemd/formats/program_data.h"
#include "engines/cluemd/game/game_data.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

// The pages of Clue: Master Detective's data viewer (viewer.cpp). Each
// draws into an RGBA32 screen, with two lines of information at its bottom.

namespace reluva::cluemd {

/** The page's size, and the height of what's above its information lines. */
///@{
constexpr int kPageW = 640;
constexpr int kPageH = 474;
constexpr int kPictureH = 448;
///@}

/** What the pages show, from the game's folder. */
struct ViewerData {
    Pictures ega;
    Pictures cga;
    bool hasCga = false; // the game plays without them, so a copy may lack them
    std::vector<Surface> font;
    GameText text;
    Board board;

    Error load(const std::filesystem::path &dir);
    const Pictures &pictures(Display display) const { return display == Display::kEga ? ega : cga; }
};

/** Drawing the pages and the tools share (pages.cpp), on RGBA32 surfaces, clipped to them. */
///@{
void fillRect(Surface &s, int x, int y, int w, int h, Color c);
/** The rectangle's outline, `thick` pixels wide, inside it. */
void drawFrame(Surface &s, int x, int y, int w, int h, Color c, int thick = 1);
/** One of the game's pictures, each of its pixels `scale` square, but for the see-through ones. */
void drawPicture(Surface &s, const Surface &picture, std::span<const Color> colours, int x, int y, int scale = 1);
/** Pictures of one size in rows of `columns`, in reading order. */
void drawSheet(Surface &s, const std::vector<Surface> &pictures, std::span<const Color> colours, int columns, int x,
               int y, int scale = 1);
/** Clears the page, and writes its two information lines. */
void beginPage(Surface &s, const std::string &line1, const std::string &line2);
///@}

/** What a card shows: "Card back", or a room's, suspect's or weapon's name. */
std::string cardName(const GameText &text, int card);
/** What a place on the board is: "Square", "Snoop square" or a room's name. */
std::string placeName(const GameText &text, int place);

/** One page of the viewer. Its keys are the viewer's but for Tab and Esc. */
class Page {
public:
    virtual ~Page() = default;
    /** Its name, which `reluva-tool cluemd page` takes in any case: "Cards". */
    virtual const char *name() const = 0;
    /** Draws the page as it is now. */
    virtual void draw() = 0;
    /** A key pressed, or the left button at (x, y); the viewer then draws the page. */
    ///@{
    virtual void handleKey(uint32_t key) = 0;
    virtual void handleClick(int /*x*/, int /*y*/) {}
    ///@}
};

/** The pages, in the order Tab goes through them; the screen and the data must outlive them. */
std::vector<std::unique_ptr<Page>> makePages(Surface &screen, const ViewerData &data);

/** Each page (picture_pages.cpp, text_page.cpp, board_page.cpp, where its keys are). */
///@{
std::unique_ptr<Page> makeScreensPage(Surface &screen, const ViewerData &data);
std::unique_ptr<Page> makeCardsPage(Surface &screen, const ViewerData &data);
std::unique_ptr<Page> makeFiguresPage(Surface &screen, const ViewerData &data);
std::unique_ptr<Page> makeFontPage(Surface &screen, const ViewerData &data);
std::unique_ptr<Page> makeTextPage(Surface &screen, const ViewerData &data);
std::unique_ptr<Page> makeBoardPage(Surface &screen, const ViewerData &data);
///@}

} // namespace reluva::cluemd
