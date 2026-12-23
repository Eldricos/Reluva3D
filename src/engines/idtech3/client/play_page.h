// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/developer.h"
#include "engines/idtech3/client/page.h"
#include "engines/idtech3/client/menu_layer.h"
#include "engines/idtech3/client/joystick_input.h"
#include "engines/idtech3/client/player_input.h"
#include "engines/idtech3/client/console_drawer.h"
#include "engines/idtech3/client/console_state.h"
#include "engines/idtech3/client/scene_drawer.h"
#include "engines/idtech3/client/weather_drawing.h"
#include "engines/idtech3/eliteforce/cgame_host.h"
#include "engines/idtech3/eliteforce/demo_recorder.h"
#include "engines/idtech3/eliteforce/game_host.h"
#include "engines/idtech3/eliteforce/net_client.h"
#include "engines/idtech3/eliteforce/net_server.h"
#include "engines/idtech3/eliteforce/ui_host.h"
#include "engines/idtech3/render/light_grid.h"
#include "engines/idtech3/audio/sound_system.h"
#include "engines/idtech3/audio/sounds.h"

#include <array>
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace reluva::idtech3 {

/**
 * The Play page (page.h): a Holomatch level run by the game's own code,
 * on its own server, a server on another machine, or from a recorded
 * demo.
 */
class PlayPage : public Page {
public:
    /**
     * Lists the game's maps, a Holomatch one (hm_) first to start; none
     * unless the game is Elite Force with its vm/qagame.qvm and
     * vm/cgame.qvm.
     */
    explicit PlayPage(PageContext &ctx);
    ~PlayPage() override;
    const char *name() const override { return "Play"; }
    size_t count() const override { return _names.size(); }
    void activate() override;
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t nowMs) override;
    bool uses3D() const override { return _renderer != nullptr; }
    bool takesKey(const Event &ev) const override;

private:
    void start(int index);
    void stop(const std::string &why);
    void reset();
    // Closes the server, its players told `reason` first; none, silently.
    void endServer(const std::string &reason);
    // The level's drawing (and its light grid) from a map file; false
    // (stopped, with why) if it can't be loaded.
    bool loadLevel(const std::string &path, std::shared_ptr<Bsp> &bsp);
    // The player's client game, with the server's configstrings, the
    // message its game state came in and the command sequence it starts at.
    Error startClientGame(const std::map<int32_t, std::string> &configstrings, int32_t serverMessage,
                          int32_t commandSequence);
    // The player's settings as the server is told them (name, model...).
    // Sends the player's settings to the server if they've changed.
    void sendUserinfo();
    std::string userinfo() const;
    // Opening the level to players on other machines (patch 1.2's game only).
    void startHosting();
    // Joining a server on another machine instead of running one.
    void connect(const std::string &address);
    // Plays demos/<name> (the game's extension added if not given).
    void playDemo(const std::string &name);
    bool playingDemo() const;
    void endDemo();
    // record [name] and stoprecord, as the original's client: the match
    // from here on, as the client game is given it, into demos/ in the
    // save folder's game folder.
    void record(const std::vector<std::string> &words);
    void stopRecording();
    // The client game's next snapshot, written to the demo first if one
    // is being recorded.
    void feedSnapshot(eliteforce::GameHost::Snapshot snap);
    std::unique_ptr<eliteforce::DemoRecorder> _recorder;
    std::ofstream _demoFile;
    std::string _demoName; // as the game's files name it ("demos/demo0000.dm_15")
    std::filesystem::path _demoPath;
    bool _demoSinglePlayer = false; // ui_recordSPDemo: a second record says nothing
    bool _demoNewLevel = false;     // a game state goes before the next snapshot
    // Whether the game has EAX (s_UseOpenAL): Jedi Outcast from 1.03.
    bool hasEax() const {
        return _ctx.game.code == GameCode::kJediOutcast && _ctx.game.jediRelease != JediRelease::k102a;
    }
    // The paks the server's level uses that this player is missing:
    // whether they're being downloaded; and one that has finished
    // (false: stopped).
    bool startDownloads();
    bool finishDownload(const std::string &name, const std::vector<uint8_t> &data);
    std::vector<std::pair<std::string, int32_t>> _downloads; // name, checksum
    void runGame(uint64_t nowMs);
    bool runLocal(uint64_t nowMs, int32_t dt);
    void runRemote(uint64_t nowMs, int32_t dt);
    eliteforce::GameHost::UserCommand buildCommand();
    // Jedi Outcast's client game's limits on the view's yaw, applied to
    // the command for `serverTime`.
    void applyViewLimits(int32_t serverTime);
    // The surface sprites' wind and weather, from the renderer's settings
    // and the weather.
    SurfaceSpriteWeather surfaceSpriteWeather();
    // Jedi Outcast's weather (r_we), kept from level to level as the
    // original keeps it, moved on and drawn once a frame, as the frame's
    // last scene sees it.
    void prepareWeather(const std::vector<uint8_t> &refdef);
    void sceneTime(const std::vector<uint8_t> &refdef);
    raven::CrtRandom _crtRandom;
    raven::QRandom _engineRandom;
    WorldEffects _weather{WorldEffects::Engine::kMultiplayer};
    WeatherDrawing _weatherDrawing{WorldEffects::Engine::kMultiplayer};
    int32_t _sceneTime = -1;   // the last scene's time (ms; -1 none yet)
    float _sceneSeconds = 0;   // its time since the scene before, in seconds
    std::string _weatherError; // an r_we command's, which ends the match before the next frame
    float _lastViewYaw = 0;
    void drawLoadingScreen();
    bool _loadingFailed = false; // the client game couldn't draw its loading screen
    void sendServerCommands();
    eliteforce::GameHost::Snapshot localSnapshot();
    // On one's own server, what the client game has been sent: the
    // configstrings as last sent, and the commands (configstring changes
    // and the game's), by sequence from 1.
    std::map<int32_t, std::string> _localConfigstrings;
    std::vector<std::string> _localCommands;
    size_t _localCommandsSeen = 0; // of the game's serverCommands()
    int _localRestartsSeen = 0;    // of the game's map_restarts
    // Loading the level the game asked for (false: this frame is over).
    bool changeLevel(const std::string &map);
    void consoleCommand(const std::string &text);
    void setServerRunning(bool running);
    void setFromConsole(const std::string &name, const std::string &value);
    void runClientGameCommands();
    int _execDepth = 0;
    // The game's menus over the match (the original's in-game menu): Esc
    // opens them; they close themselves.
    // The menus over the match: the in-game menu, or another the client
    // game asks for (Jedi Outcast's force powers, team choice).
    void openMenu(int32_t menu = MenuLayer::kInGameMenu);
    // Sets up the renderer and what draws through it at the video
    // settings; false (shown) if there's no 3D rendering.
    bool setUpGraphics();
    // As the original's vid_restart during a match: the renderer started
    // again at the new settings, the level's graphics and the client game
    // loaded again; the server game and the connection go on.
    void restartVideo();
    void closeMenu();
    void runMenuCommands();
    std::string matchConfigstring(int32_t index) const;
    void runBinding(const std::string &line, int32_t key, bool down);
    void stopSounds();
    // Empties the shader cache and forgets every number taken from it.
    void clearShaders();
    void drawOverlay(uint64_t nowMs, bool haveView);
    // What the games print: kept for the console, and the client game's
    // (chat, kills, joins) shown at the top for a few seconds, as the
    // original's console does with its last lines.
    void addPrint(const std::string &text, bool notify);
    ConsoleState &_console = _ctx.console;
    // Typing: the console (~) or a chat line (messagemode, T).
    enum class Typing { kNone, kConsole, kSay, kSayTeam, kTell };
    Typing _typing = Typing::kNone;
    int32_t _tellClient = -1;
    uint32_t _bindingKeyChar = 0; // the character of the key whose binding is running
    // The original's console (GameInfo::consoleVersion): dropped down and
    // drawn as its engine draws it, over everything else.
    void drawConsole(uint64_t nowMs, float time);
    ConsoleShaders _consoleShaders;
    bool _consoleShadersLoaded = false;
    void openTyping(Typing t, int32_t client = -1, uint32_t key = 0);
    void closeTyping();
    void typingEvent(const Event &ev);
    void submitTyping();
    // A console line as the game's console makes it on Enter.
    std::string completeLine(const std::string &line);
    uint8_t _genericCommand = 0; // for the next command (use_sentry...)
    void drawColoured(int x, int y, const std::string &line);

    std::vector<std::string> _names; // maps
    int _index = 0;
    gfx::Renderer3D *_renderer = nullptr;
    std::unique_ptr<ShaderCache> _shaders;
    // r_mode
    int _frameW = 960;
    int _frameH = 720;
    std::unique_ptr<WorldRenderer> _world;
    std::unique_ptr<ModelCache> _models;
    LightGrid _grid;
    std::unique_ptr<SceneDrawer> _scene; // the client game's scenes and pictures
    // What the player's view drew this frame, for the info line.
    struct Shown {
        size_t models = 0;
        size_t effects = 0;
        size_t lights = 0;
        int other = 0; // entities not drawn (kinds not done yet)
        std::set<std::string> unloadable;
        std::string effectShaders; // what the effects are drawn with
    };
    Shown _shown;
    struct Timing {
        // ms, the last frame's
        float server = 0;
        float client = 0;
        float draw = 0;
    };
    Timing _timing;
    struct FrameNote {
        uint64_t ms = 0;
        int dt = 0;
        bool command = false;
        int snapshots = 0;
        int32_t events = 0;
    };
    std::deque<FrameNote> _recentFrames; // the last two seconds'
    SoundLibrary _soundLibrary{_ctx.files};
    std::unique_ptr<SoundSystem> _soundSystem; // while a level runs, with audio output
    CvarStore &_cvars = _ctx.cvars;
    MenuLayer _menus{_ctx, _ctx.cvars}; // the in-game menu, kept for the page's life
    bool _menuOpen = false;
    bool _videoRestart = false;   // vid_restart asked for: done before the next frame
    bool _menuCaught = false;     // they've taken the keys (and will let go to close)
    int32_t _playerNumber = 0;    // the player's client number in the match
    std::string _lastMenuCommand; // what the in-game menu last ran, shown a while
    uint64_t _lastMenuCommandMs = 0;
    std::unique_ptr<eliteforce::GameHost> _game;
    std::unique_ptr<eliteforce::NetServer> _server; // others joining the level run here
    // What its players are told as the page closes and the server with it.
    std::string _serverEnding = "Server quit\n";
    std::unique_ptr<eliteforce::NetClient> _client; // or: playing on another machine's server
    std::string _serverAddress;
    uint64_t _joinStartMs = 0;
    eliteforce::NetClient::State _joinState = eliteforce::NetClient::State::kDisconnected;
    std::unique_ptr<eliteforce::CgameHost> _cgame;
    Surface _overlay;
    std::string _error;
    std::string _notice;
    // The screenshot command waiting for its frame: whether to say so, and
    // the file's name if given.
    struct Screenshot {
        bool wanted = false;
        bool silent = false;
        std::string name;
    };
    Screenshot _screenshot;
    std::vector<uint8_t> _shotOverlay; // the overlay's part a screenshot keeps (RGBA)
    void saveScreenshot();
    bool _showInfo = developerMode(); // without the keys, nothing could hide it
    uint64_t _shownMs = 0;
    uint64_t _lastMs = 0;
    int32_t _clientTime = 0; // the player's time in the level, ms
    // The player's view angles in degrees (pitch counts downwards), and
    // what they hold.
    PlayerInput _input;
    std::string _sentUserinfo; // the player's settings as the server last heard them
    JoystickInput _joystick;
    void pollJoystick();
    gfx::Vec3 _eye{};
};

} // namespace reluva::idtech3
