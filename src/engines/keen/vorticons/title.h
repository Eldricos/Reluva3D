// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What comes before and between games: the title and the pages after it, and
// the menu. See docs/engines/keen/systems/vorticons-menus.md.

#include "engines/keen/vorticons/level.h"
#include "engines/keen/vorticons/scores.h"

#include <cstdint>
#include <functional>
#include <span>

namespace reluva::keen::vorticons {

class Console;
struct Game;

/** The title's level, whose parts are the background of every page here. */
class Title {
public:
    /** `game` has to outlive it. */
    explicit Title(Game &game);
    virtual ~Title() = default;

    /** Shows the pages and the menu until the player starts a game, which Game::progress then has. */
    void show();
    /** The high scores until a key, or for a while, from black to black. */
    void showScores();

protected:
    /** One page: where its background is in the level, and what's drawn over that. */
    struct Page {
        int32_t x;
        int32_t y;
        std::function<void()> draw;
    };
    /** Lines one after another, in white on blue, from a column on. */
    struct Lines {
        int count;
        int column;
    };

    // What each episode has of its own.

    /** The high scores. */
    virtual Page scoresPage() = 0;
    /** How to order the games. */
    virtual Page orderingPage() const = 0;
    /** Someone moves about on that page: what's done before the page is first drawn, and at each step from 0 on. */
    ///@{
    virtual void startFigure() {}
    virtual void moveFigure(const Page &page, int step) = 0;
    ///@}
    /** What's to come, from black. */
    virtual void showPreviews() = 0;
    /** Which column the title's line about the help key starts at. */
    virtual int helpKeyColumn() const { return 16; }

    /** One of the game's pictures, by its left in letters and its top in pixels. */
    void drawPicture(int column, int y, int number) const;
    /** Every score's name from a column on, and its number up to another. */
    void printScores(const Scores &scores, int name, int end) const;
    /** A page as it stands, with no step before it. */
    void drawPage(const Page &page);
    /** The words that begin at `at` in the program, their empty lines among them. */
    void printLines(uint16_t at, std::span<const Lines> parts, int row) const;

    Game &_game;
    Console &_console;
    Level _level;

private:
    /** The menu's lines, from the top. */
    enum class Choice { kNewGame, kContinue, kStory, kAbout, kScores, kOrdering, kPreviews, kRestart };
    static constexpr int kChoices = 8;

    Page titlePage() const;
    Page aboutPage() const;

    /** A step of one; gives its ticks. */
    int stepPage(const Page &page);
    /** Shows one until the player presses something. */
    void showPage(const Page &page);
    /** The page about ordering, for a while or until a key. */
    void showOrdering(bool forever);
    void showCredits();
    bool pressed() const;

    /** Gives whether a game starts. */
    bool showMenu();
    void openMenu();
    /** Waits for the player at the menu, and gives the line chosen. */
    int choose();
    /** Moves the menu's cursor from a line to the next one up or down. */
    void moveCursor(int from, int direction);
    bool askContinue();
    void showStory();

    bool _creditsShown = false;
    bool _skipped = false;  // the player pressed something in the credits
    int _cursorPicture = 0; // of the menu's cursor
    int _menuColumn = 0;
    int _menuRow = 0;
};

} // namespace reluva::keen::vorticons
