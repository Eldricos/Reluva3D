// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What comes before and between games: the title and the pages after it, and
// the menu. See docs/engines/keen/systems/vorticons-menus.md.

#include "engines/keen/vorticons/level.h"

#include <cstdint>
#include <functional>

namespace reluva::keen::vorticons {

class Console;
struct Game;

/** The title's level, whose parts are the background of every page here. */
class Title {
public:
    /** `game` has to outlive it. */
    explicit Title(Game &game);

    /** Shows the pages and the menu until the player starts a game, which Game::progress then has. */
    void show();
    /** The high scores until a key, or for a while, from black to black. */
    void showScores();

private:
    /** The menu's lines, from the top. */
    enum class Choice { kNewGame, kContinue, kStory, kAbout, kScores, kOrdering, kPreviews, kRestart };
    static constexpr int kChoices = 8;

    /** One page: where its background is in the level, and what's drawn over that. */
    struct Page {
        int32_t x;
        int32_t y;
        std::function<void()> draw;
    };
    Page titlePage() const;
    Page aboutPage() const;
    Page scoresPage();
    Page orderingPage() const;

    void drawPage(const Page &page);
    /** A step of one; gives its ticks. */
    int stepPage(const Page &page);
    /** Shows one until the player presses something. */
    void showPage(const Page &page);
    /** The page with creatures, for a while or until a key. */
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
    void showPreviews();

    Game &_game;
    Console &_console;
    Level _level;
    bool _creditsShown = false;
    bool _skipped = false;  // the player pressed something in the credits
    int _cursorPicture = 0; // of the menu's cursor
    int _menuColumn = 0;
    int _menuRow = 0;
};

} // namespace reluva::keen::vorticons
