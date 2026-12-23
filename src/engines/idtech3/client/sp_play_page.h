// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/cinematic.h"
#include "common/developer.h"
#include "engines/engine.h"
#include "engines/idtech3/client/console_drawer.h"
#include "engines/idtech3/client/console_state.h"
#include "engines/idtech3/client/page.h"
#include "engines/idtech3/client/joystick_input.h"
#include "engines/idtech3/client/player_input.h"
#include "engines/idtech3/client/scene_drawer.h"
#include "engines/idtech3/client/sp_menu_host.h"
#include "engines/idtech3/eliteforce/sp_game_host.h"
#include "engines/idtech3/eliteforce/sp_ui_host.h"
#include "engines/idtech3/jk2/immersion_forces.h"
#include "engines/idtech3/raven/feel_forces.h"
#include "engines/idtech3/render/light_grid.h"
#include "engines/idtech3/client/weather_drawing.h"
#include "engines/idtech3/render/world_effects.h"
#include "engines/idtech3/raven/savegame.h"
#include "engines/idtech3/audio/sound_system.h"
#include "engines/idtech3/audio/sounds.h"

#include <array>
#include <chrono>
#include <fstream>
#include <map>
#include <memory>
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
    /** Jedi Outcast's saved games in `folder` that would load: a header and a level after it. */
    static std::vector<SavedGameInfo> jediSavesIn(const std::filesystem::path &folder);
    /** Select an exact local save before activation. */
    void setResumeSave(std::string id) { _resumeSave = std::move(id); }
    /** Result of a requested startup resume. */
    Error resumeError() const { return _resumeError; }
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t nowMs) override;
    bool uses3D() const override { return _renderer != nullptr; }
    bool takesKey(const Event &ev) const override;

private:
    // A level: new (loadMode 0), or a saved game's (1, or 2 for an
    // autosave) read on from `save` after its header.
    void start(int index, int32_t loadMode = 0, raven::SaveReader *save = nullptr);
    void stop(const std::string &why);
    // Saved games (saves/<name>.sav), as the original's save, load and
    // wipe commands; an autosave ("auto") as each new level starts.
    // A save the player makes takes the screen as its picture unless
    // given one (Jedi Outcast's: the next frame drawn, `_pendingSave`).
    void saveGame(const std::string &name, bool autosave, const std::vector<uint8_t> &picture = {});
    // `command`: made by the save command, with its checks of the name and
    // its messages; else made by the engine itself (a hub's saves).
    void saveJediGame(std::string name, bool autosave, const std::vector<uint8_t> &picture, bool command = true);
    bool writeSaveFile(const std::string &name, const std::vector<uint8_t> &bytes);
    // The map a saved game is of; empty if it can't be read.
    std::string savedMap(const std::string &name) const;
    bool jedi() const { return _ctx.game.code == GameCode::kJediOutcast; }
    // The light amplification goggles this frame, for the level and the
    // scenes drawn (Scene::laGoggles).
    void setGoggles();
    // The console's typing field: Jedi Outcast's as the screen's characters
    // less 2, as its renderer's start sets it (jk2sp.exe 0x4093f0: 98 at
    // 800 x 600); Elite Force's 78.
    // As both games set it as the renderer starts (jk2sp.exe 0x4093f0,
    // stvoy.exe 0x408981).
    int consoleFieldWidth() const { return _frameW / 8 - 2; }
    // The console's version line, the Expansion's where it has its own;
    // empty: Reluva's own console.
    const std::string &consoleVersion() const;
    // Whether the game has menus: Elite Force's DLL beside its game, or
    // Jedi Outcast's, which its engine runs.
    bool hasMenus() const { return !_uiDll.empty() || jedi(); }
    // Whether the saved game was read and its level started. `command`: by
    // the load command, with its checks of the name ("*respawn" too).
    // `localOnly`: the launcher's Continue Game, from this version's own
    // save folder only.
    bool loadGame(std::string name, bool command = true, bool localOnly = false);
    // Jedi Outcast's loadtransition <map> [<spawn target>], for hubs.
    void loadTransition(const std::vector<std::string> &w);
    // A map's place in _names, from its name with or without ".bsp"; -1 if
    // it isn't there.
    int mapIndex(std::string map) const;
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
    // Cinematics (video/<name> in the game's movie format): full screen, the game ended first
    // ("cinematic", then the nextmap cvar's command) or paused under it
    // ("ingamecinematic"). Any typed key or a click skips one. `how`, the
    // command's second word: "1" holds its last frame, "2" loops it.
    void startCinematic(const std::string &name, bool inGame, const std::string &how = {});
    void endCinematic();
    void runCinematic(uint64_t nowMs);
    struct Cinematic {
        CinematicMovie movie;
        std::vector<uint8_t> rgba;
        uint64_t startMs = 0;
        bool inGame = false;
        // The movie's last frame kept once it ends (the text crawl's, which
        // ends the cinematic itself).
        bool hold = false;
        bool loop = false;         // played again from its start when it ends
        std::vector<uint8_t> file; // kept to play it again
        std::shared_ptr<audio::Sound> soundData;
        bool crawl = false;
        audio::SoundHandle sound = audio::kNoSound;
    };
    // The text crawl over the cinematic, at `elapsedMs` from its start.
    void drawTextCrawl(uint64_t elapsedMs);
    static constexpr uint64_t kCrawlEndMs = 81000; // it ends the cinematic then
    HandleTable _crawlShaders;                     // the crawl's shader, for the scene drawer
    std::unique_ptr<Cinematic> _cinematic;
    bool _introShown = false;
    void endGame();
    void runGame(uint64_t nowMs);
    void runBinding(const std::string &line, int32_t key, bool down);
    void drawOverlay();
    // The console: what's printed, the line typed (the console key opens
    // it; Esc or the key again shuts it), drawn as the game's own where
    // Reluva knows it (consoleVersion), else Reluva's own.
    void consolePrint(const std::string &text);
    void report(const std::string &text); // a line of Reluva's own
    void openConsole(uint32_t key);       // `key`: the character of the key that opened it
    void closeConsole();
    void drawConsole(uint64_t nowMs, float time);
    ConsoleState _console;
    // The weather (Jedi Outcast's rain and snow), moved on and handed to
    // the scene drawer for each view with the level.
    void prepareWeather(const View &view);
    void sceneTime(const View &view);
    raven::CrtRandom _crtRandom;
    WorldEffects _weather{WorldEffects::Engine::kSinglePlayer};
    WeatherDrawing _weatherDrawing{WorldEffects::Engine::kSinglePlayer};
    int32_t _sceneTime = -1;   // the last scene's time (ms; -1 none yet)
    float _sceneSeconds = 0;   // its time since the scene before, in seconds
    std::string _weatherError; // a command's, which ends the level once the frame is over
    bool _consoleOpen = false;
    ConsoleShaders _consoleShaders;
    bool _consoleShadersLoaded = false;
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
    // A game whose single player keeps its own settings
    // (GameInfo::spDefaultConfig): the other side's, swapped out of the
    // context while this page runs.
    void swapSettings();
    CvarStore _otherCvars;
    KeyBindings _otherBindings;
    // The other side's config file as last read or written (PageContext's
    // configSnapshot fields), so each side's save checks its own file.
    std::filesystem::path _otherSnapshotPath;
    std::string _otherSnapshotBytes;
    bool _otherSnapshotExists = false;
    bool _otherSnapshotValid = false;
    bool _ownSettings = false; // single player's are in the context
    bool _ownSettingsRead = false;
    bool _expansion = false;             // the Expansion Pack's game code is running
    size_t _gameCommandsRun = 0;         // of the game's console commands
    std::vector<std::string> _gameLines; // their lines not run yet: a cinematic holds them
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
    std::unique_ptr<SpMenuHost> _ui;
    SoundLibrary _soundLibrary{_ctx.files};
    std::unique_ptr<SoundSystem> _soundSystem; // with audio output
    // Force feedback: Jedi Outcast 1.03's where its fffx folder is, else
    // the older one Elite Force and 1.02a share.
    std::unique_ptr<jk2::ImmersionForces> _immersionForces;
    std::unique_ptr<raven::FeelForces> _feelForces;
    Surface _overlay;
    std::string _error;
    std::string _resumeSave;
    Error _resumeError = Error::success();
    std::string _lastReport; // report()'s last line: why a Continue Game failed
    std::string _menuError;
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
    // Jedi Outcast's game as the in-game menu opened (a 512 x 512 JPEG), the
    // picture of a save made from the menus.
    std::vector<uint8_t> _menuShot;
    // The level left by Jedi Outcast's loadtransition (a 512 x 512 JPEG),
    // the picture of the hub saves made as it's left and as the next starts.
    std::vector<uint8_t> _hubShot;
    // The next level's arrival point and whether it's a level change (the
    // Expansion Pack's maptransition <map> <spawn target>).
    std::string _nextSpawnTarget;
    bool _nextLoadTransition = false;
    std::string _pendingTransition;
    std::string _pendingSave; // a saved game waiting for the next frame, its picture
    int _waitFrames = 0;      // frames before the game's next console lines run ("wait")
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
