// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/developer.h"
#include "engines/engine.h"
#include "engines/idtech3/client/page.h"
#include "engines/idtech3/client/joystick_input.h"
#include "engines/idtech3/client/player_input.h"
#include "engines/idtech3/client/scene_drawer.h"
#include "engines/idtech3/eliteforce/sp_game_host.h"
#include "engines/idtech3/eliteforce/sp_ui_host.h"
#include "engines/idtech3/render/light_grid.h"
#include "engines/idtech3/raven/savegame.h"
#include "engines/idtech3/audio/sound_system.h"
#include "engines/idtech3/audio/sounds.h"

#include "video/bink.h"

#include <array>
#include <chrono>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::idtech3 {

/**
 * Elite Force's single player: the retail game code (efgamex86.dll, run in
 * the x86 interpreter) on its maps, drawn as the Play page draws Holomatch.
 */
class SpPlayPage : public Page {
public:
    /**
     * Reads the game code (and its menus' efuix86.dll, if there) from
     * PageContext::singlePlayerPath, and lists the maps but multiplayer's,
     * the game's first map to start. Shows nothing without the game code.
     */
    explicit SpPlayPage(PageContext &ctx);
    ~SpPlayPage() override;
    const char *name() const override { return "Single Player"; }
    size_t count() const override { return _names.size(); }
    void activate() override;
    /** Enumerate saves compatible with the selected installed single-player code. */
    static std::vector<SavedGameInfo> localSaves(const GameTarget &target);
    /** Enumerate compatible native saves in a known original or expansion folder. */
    static std::vector<SavedGameInfo> localSavesIn(const std::filesystem::path &folder, bool expansion);
    /** Select an exact local save before activation. */
    void setResumeSave(std::string id) { _resumeSave = std::move(id); }
    /** Result of a requested startup resume. */
    Error resumeError() const { return _resumeError; }
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t nowMs) override;
    bool uses3D() const override { return _renderer != nullptr; }
    bool takesKey(const Event &ev) const override;
    /** Runs a command as typed at the original's console, for reluva-tool. */
    void console(const std::string &line) { runCommand(line); }
    /** For reluva-tool too: told of each fact the achievements are judged by, as it changes. */
    void watchProgress(std::function<void(const std::string &fact, std::optional<int64_t> value)> watch) {
        _watchProgress = std::move(watch);
    }
    /** For reluva-tool too: the level running and what was last reported, on a line. */
    std::string report() const;

private:
    // A level: new (loadMode 0), or a saved game's (1, or 2 for an
    // autosave) read on from `save` after its header.
    void start(int index, int32_t loadMode = 0, raven::SaveReader *save = nullptr);
    void stop(const std::string &why);
    // Saved games (saves/<name>.sav), as the original's save, load and
    // wipe commands; an autosave ("auto") as each new level starts.
    void saveGame(const std::string &name, bool autosave);
    void loadGame(std::string name, bool localOnly = false);
    void startSaved(const std::string &name, std::vector<uint8_t> file);
    // The quick save's: the tour has its own (0x426ad0, and 0x426960 to load it).
    std::string quickSaveName() const;
    void runPendingQuickSave();
    bool readSave(const std::string &name, std::vector<uint8_t> &file) const;
    // Whether the game code running can read a saved game: 1.x's and the
    // Expansion Pack's can't read each other's (eliteforce::saveKind);
    // one of neither is let through.
    bool saveFits(const std::vector<uint8_t> &file) const;
    // Saved games in the other version's folder moved to their own (a
    // game played both ways keeps 1.x's in saves/ and the Expansion
    // Pack's in expansion/saves/).
    void sortSaves() const;
    std::vector<uint8_t> levelShot(const std::string &map) const;
    void runGameCommands();
    // Cinematics (video/<name>.bik): full screen, the game ended first
    // ("cinematic", then the nextmap cvar's command) or paused under it
    // ("ingamecinematic"). Any typed key or a click skips one.
    void startCinematic(const std::string &name, bool inGame);
    void endCinematic();
    void runCinematic(uint64_t nowMs);
    struct Cinematic {
        bink::Movie movie;
        std::vector<uint8_t> rgba;
        uint64_t startMs = 0;
        bool inGame = false;
        audio::SoundHandle sound = audio::kNoSound;
    };
    std::unique_ptr<Cinematic> _cinematic;
    bool _introShown = false;
    // How far the player is, to the achievements.
    void judge();
    std::function<void(const std::string &, std::optional<int64_t>)> _watchProgress;
    std::map<std::string, std::optional<int64_t>> _lastProgress; // what it was last told
    // endGame() after the game's own Shutdown, which keeps the objectives
    // for the next level; without it where the game code has failed.
    void leaveGame();
    void endGame();
    void runGame(uint64_t nowMs);
    void runBinding(const std::string &line, int32_t key, bool down);
    void drawOverlay();
    void runPendingTransition();
    // The client game's pictures from `drawn` up to `to` (both moved on),
    // its screen captures among them.
    void drawGamePictures(size_t &drawn, size_t &shotsDrawn, size_t to, float time);
    void drawMenus(float time);
    void showLoadingScreen(const std::string &map);
    void showClientLoading();
    // The game's menus (efuix86.dll), when it's there: started at the main
    // menu; Esc opens the in-game one. While a menu has the keys, the game
    // waits, as the original's single player.
    void startMenus();
    bool menusHaveKeys() const;
    void menuKey(int32_t key);
    void runMenuCommands();
    void runCommand(const std::string &line, bool fromGame = false);
    void menusStopped(const Error &err);

    std::vector<std::string> _names; // the single-player maps
    std::string _map;                // the level running
    std::string _lastLoaded;         // the saved game last loaded, for "load *respawn"
    // The player's commands since a saved game was loaded, written beside
    // it (<name>.input) for reluva-tool idtech3 sp-run -load <save> -replay to
    // play back; closed as the game ends.
    std::ofstream _recording;
    std::filesystem::path _saveDir; // where saved games are written
    bool _expansion = false;        // the Expansion Pack's game code is running
    size_t _gameCommandsRun = 0;    // of the game's console commands
    // The in-game menu waits a frame while the game is captured for the
    // save menu's picture.
    std::string _pendingMenu;
    bool _capturing = false;
    int _index = 0;
    std::vector<uint8_t> _dll;   // efgamex86.dll
    std::vector<uint8_t> _uiDll; // efuix86.dll
    gfx::Renderer3D *_renderer = nullptr;
    std::unique_ptr<ShaderCache> _shaders;
    std::unique_ptr<WorldRenderer> _world;
    std::unique_ptr<ModelCache> _models;
    std::unique_ptr<SceneDrawer> _scene;
    LightGrid _grid;
    int _frameW = 960;
    int _frameH = 720;
    CvarStore &_cvars = _ctx.cvars;
    std::unique_ptr<eliteforce::SpGameHost> _game;
    std::unique_ptr<eliteforce::SpUiHost> _ui;
    SoundLibrary _soundLibrary{_ctx.files};
    std::unique_ptr<SoundSystem> _soundSystem; // with audio output
    Surface _overlay;
    std::string _error;
    std::string _resumeSave;
    Error _resumeError = Error::success();
    std::string _menuError;
    std::string _lastCommand;
    uint64_t _lastCommandMs = 0;
    uint64_t _startMs = 0;
    uint64_t _nowMs = 0;
    bool _showInfo = developerMode(); // without the keys, nothing could hide it
    uint64_t _lastMs = 0;
    int32_t _clientTime = 0;
    PlayerInput _input;
    JoystickInput _joystick;
    void pollJoystick();
    bool _wasSkipping = false; // a scene was being skipped last frame
    // The screen capture for the next level's loading screen (see
    // SpGameHost::screenShot), and a level change waiting for the frame
    // it's taken from.
    std::vector<uint8_t> _nextScreenShot;
    // The arrival point the last level change named, for a level's saves
    // too, and whether the next level is a loadtransition's (the Expansion
    // Pack's maptransition and loadtransition <map> <spawn target>).
    std::string _spawnTarget;
    bool _loadTransition = false;
    bool _carried = false; // the next level is reached by either, in play
    bool _credits = false; // the closing credits were asked for
    std::string _pendingTransition;
    bool _pendingQuickSave = false; // waits for a frame too, for its picture
    bool _runningTransition = false;
    float _menuMouseX = 0;
    float _menuMouseY = 0;
    bool _textInput = false;
    struct Timing {
        // ms, the last frame's
        float server = 0;
        float client = 0;
        float draw = 0;
    };
    Timing _timing;
};

} // namespace reluva::idtech3
