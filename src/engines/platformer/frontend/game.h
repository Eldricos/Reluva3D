// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "common/types.h"
#include "engines/engine.h"
#include "engines/platformer/audio/sound.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/frontend/controls.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/view.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reluva::platformer {

/** The game's picture, as the genre's games had it: 320 x 200. */
///@{
constexpr int kScreenW = 320;
constexpr int kScreenH = 200;
///@}

/** The player's own choices, kept in the game's save folder. */
struct Preferences {
    bool sound = true;
    bool music = true;
    bool scoreBox = true;
};

/** Reads and writes settings.ini in the save folder: what's missing stays as it is. */
///@{
void loadPreferences(const std::filesystem::path &savePath, Preferences &out);
void savePreferences(const std::filesystem::path &savePath, const Preferences &prefs);
///@}

/**
 * The game as it's played: its title screen, menus, levels and world
 * map, saved games and high scores (docs/engines/platformer/systems/front-end.md).
 */
class Game {
public:
    /** What the game was left for. */
    enum class Result { kQuit, kEditor };

    /**
     * @param mixer What its sound goes through; null for none.
     */
    Game(System &sys, const GameTarget &target, audio::Mixer *mixer);

    /** Reads the game; with the target's resumeSave, the saved game to go on with. */
    Error open();
    /** Runs it until the player quits it or asks for the level editor. */
    Result run();

    /** One frame's work, for the tests: events taken, the world on by the time passed, the screen drawn. */
    bool step();
    /** The screen as last drawn. */
    const Surface &screen() const { return _screen; }
    /** The last message or text shown, as wrapped for the screen. */
    const std::vector<std::string> &lines() const { return _lines; }
    /** The level or map playing, if any. */
    const World *world() const { return _world ? &*_world : nullptr; }
    /** Where the game has got to. */
    const Progress &progress() const { return _progress; }
    /** The sounds and music. */
    const SoundPlayer &sounds() const { return _sounds; }

private:
    enum class Screen { kTitle, kMenu, kPlay, kStatus, kMessage, kCard, kText, kScores, kNameEntry };
    enum class Pending { kNone, kAfterText };
    struct MenuItem {
        std::string label;
        int id = 0;
        bool enabled = true;
    };
    struct Menu {
        std::string title;
        std::vector<MenuItem> items;
        int selected = 0;
        int kind = 0;
    };

    // Screens and their keys.
    void update();
    void draw();
    void drawTitle();
    void drawMenu(const Menu &menu);
    void drawStatus();
    void drawWindow(const std::string &title, const std::vector<std::string> &lines, int width);
    void drawScores();
    void openMainMenu();
    void pushMenu(Menu menu);
    void choose(const Menu &menu, const MenuItem &item);
    void showMessage(const std::string &text);
    void showText(const std::string &title, const std::string &text);
    void typeName(const std::string &prompt, const std::string &start, int purpose);
    void finishName();

    // Playing.
    void newGame(int skill);
    bool enter(const std::string &file, bool fromMap);
    void tickPlay();
    void levelDone();
    void died();
    void gameOver(bool won);
    void restartLevel();
    void backToMap();
    void cantRead(const std::string &message);
    Carried carriedFromProgress() const;
    void takeCarried(const Carried &carried);
    void playSounds();

    // Saved games and scores.
    bool loadSlot(int slot);
    bool saveSlot(int slot, const std::string &name);
    std::string slotLabel(int slot) const;
    void loadScores();
    void saveScores();

    std::string readGameText(const std::string &file) const;
    std::filesystem::path levelPath(const std::string &file) const;

    System &_sys;
    GameTarget _target;
    std::filesystem::path _dir;
    Project _project;
    Art _art;
    SoundPlayer _sounds;
    Preferences _prefs;
    ControlInput _input;
    Surface _screen;

    Screen _screenNow = Screen::kTitle;
    std::vector<Menu> _menus;
    std::vector<std::string> _lines; // a message's or a text's, wrapped
    std::string _textTitle;
    int _textTop = 0;
    Pending _pending = Pending::kNone;
    std::string _name; // being typed
    std::string _namePrompt;
    int _namePurpose = 0;
    bool _nameAccepted = false;
    bool _nameOffered = false; // the name shown is the one offered, not typed
    bool _nameCancelled = false;
    int _nameSlot = 0;
    int _scorePlace = -1;
    std::vector<HighScore> _scores;
    bool _won = false;

    std::optional<World> _world;
    std::optional<World> _checkpoint;
    Progress _progress;   // carried from level to level, as at this level's start
    bool _inGame = false; // a game started, to go back to from the menu
    Camera _camera;
    int _cardTicks = 0;
    uint64_t _millis = 0; // the clock as this frame began, for what blinks
    uint64_t _last = 0;
    uint64_t _behind = 0; // sixtieths of a millisecond not yet ticked
    bool _quit = false;
    bool _editor = false;
};

} // namespace reluva::platformer
