// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 4 and 5's menus, on the computer that Keen wears on his wrist.
// See docs/engines/keen/systems/galaxy-control-panel.md.

#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/words.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::keen::galaxy {

struct Game;
struct KeyChoice;
struct Screens;
struct Words;

/** The panel. It remembers which line of each menu was chosen. */
class ControlPanel {
public:
    /** The game's own, which has to outlive it. */
    explicit ControlPanel(Game &game);

    /** Shows it until the player's done; what's to be done then is in Game::request. */
    void open();

private:
    enum class Menu : uint8_t {
        kMain,
        kNewGame,
        kLoad,
        kSave,
        kConfigure,
        kSound,
        kMusic,
        kOptions,
        kKeyboard,
        kMovement,
        kButtons,
        kCount
    };
    // What choosing a line does.
    enum class Does : uint8_t {
        kOpens,
        kPicks, // one of its menu's lines
        kEasy,
        kNormal,
        kHard,
        kLoads,
        kSaves,
        kReturns,
        kEnds,
        kQuits,
        kPlaysPaddleWar,
        kTurnsOption,
        kSetsKey
    };
    struct Line {
        uint8_t key = 0; // its scan code
        std::string text;
        Does does = Does::kOpens;
        Menu opens = Menu::kMain;
        bool off = false;
        bool picked = false;
        bool apart = false; // there's a gap above it
        int x = 0;
        int y = 0;
    };
    struct MenuPage {
        int left = 0;
        int top = 0;
        size_t picture = 0;
        std::vector<Line> lines;
        size_t at = 0;
    };

    void addMenus();
    void refresh();
    MenuPage &menu(Menu which) { return _menus[size_t(which)]; }
    MenuPage &now() { return menu(_path.back()); }
    bool isIn(Menu which) const { return _path.back() == which; }

    void draw();
    void drawBack();
    void drawLine(const Line &line, bool lit);
    void drawIcon(const Line &line, bool lit);
    void drawSlot(const Line &line, bool lit);
    void drawKeyLine(const Line &line, bool lit);
    void drawPrompts();
    void moveTo(size_t line);
    void enter(Menu which);
    void goBack();
    void choose();
    void hear(uint8_t key);

    Canvas::Area drawBox(int width, int height);
    /** Says what a named game is having done to it. */
    void drawTitled(uint16_t title, const std::string &name);
    /** Asks in a box over the panel; whether the answer's yes. */
    bool ask(const std::string &question, const std::string &yes, const std::string &no);
    void tell(uint16_t text);
    bool confirm(const QuestionWords &words, bool needed);
    void turnOption(size_t line);
    void load(size_t slot);
    void save(size_t slot);
    void setKey(size_t line);
    /** Which of KeyChoice's a line of the menu shown is for. */
    uint8_t &keyOf(size_t line, KeyChoice &keys) const;
    std::string keyName(uint8_t key) const;
    void playPaddleWar();
    void drawPoints(int keen, int computer);
    void apply();

    Game &_game;
    const Words &_words;
    const Screens &_screens;
    Canvas _canvas;
    std::vector<MenuPage> _menus;
    std::vector<Menu> _path;
    std::array<std::string, 3> _prompts; // along the bottom: left, right and under them
    bool _inGame = false;
    bool _unsaved = false; // a game that would be lost
    bool _done = false;
    bool _quits = false;
};

} // namespace reluva::keen::galaxy
