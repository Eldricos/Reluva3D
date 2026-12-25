// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's screens: what the race screen (the game) and the data
// viewer's pages share, the driving keys and options, and the race screen
// itself (Blitz, Circuit and Checkpoint races, the Crash Course, Cruise,
// Cops & Robbers, through the game's own menus).

#include "common/archive.h"
#include "audio/mixer.h"
#include "common/system.h"
#include "graphics/gfx3d.h"
#include "engines/age/game/car.h"
#include "engines/age/render/car_actor.h"
#include "engines/age/game/city_life.h"
#include "engines/age/render/city_scene.h"
#include "engines/age/game/cops_robbers.h"
#include "engines/age/game/damage.h"
#include "engines/age/render/dashboard.h"
#include "engines/age/ui/front_end.h"
#include "engines/age/ui/game_menus.h"
#include "graphics/help_viewer.h"
#include "engines/age/ui/hud_map.h"
#include "engines/age/ui/hud_pictures.h"
#include "engines/age/formats/lang.h"
#include "engines/age/game/lesson.h"
#include "engines/age/ui/pad_input.h"
#include "engines/age/game/progress.h"
#include "common/input_actions.h"
#include "common/settings.h"
#include <set>
#include "engines/age/game/record.h"
#include "engines/age/ui/view_controls.h"
#include "engines/age/audio/engine_sound.h"
#include "engines/age/audio/music.h"
#include "engines/age/ui/net_menus.h"
#include "engines/age/game/opponent.h"
#include "engines/age/game/options.h"
#include "engines/age/formats/race.h"
#include "engines/age/formats/replay.h"

#include "engines/age/game/road_graph.h"
#include "engines/age/games.h"
#include "engines/age/formats/pkg.h"
#include "engines/age/render/render_cache.h"
#include "engines/age/formats/texture.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::achievements {
class Session;
}

namespace reluva::age {

/** What every page is given: the system, the game's files, where to save. */
struct ScreenContext {
    System &sys;
    Surface &screen; // RGBA32
    const SearchSet &files;
    const GameInfo &game;
    const std::vector<std::string> &warnings; // problems loading the game's files
    audio::Mixer *mixer = nullptr;            // sound output; none if the system has no audio
    std::filesystem::path savePath;           // where this game's own files go (GameTarget::savePath); may be empty
    bool openingPlayed = false;               // the opening movie has played: no splash picture after it
    /** The game's achievements (GameTarget::achievements), judged as the race screen plays; null for none. */
    achievements::Session *achievements = nullptr;
};

/** A screen runPages shows: one of the data viewer's pages, or the game. */
class Page {
public:
    /** `ctx` must outlive the page. */
    explicit Page(ScreenContext &ctx) : _ctx(ctx) {}
    virtual ~Page() = default;

    /** Its name, for the window's title. */
    virtual const char *name() const = 0;
    /** How many things it has to show; a page with none is skipped. */
    virtual size_t count() const = 0;
    /** Redraws and retitles, after switching here. */
    virtual void activate() = 0;
    /** Before switching away. */
    virtual void deactivate() {}
    /** An event the pages' runner hasn't taken. */
    virtual void handleEvent(const Event &ev) = 0;
    /** Called every frame. */
    virtual void update(uint64_t /*nowMs*/) {}
    /**
     * Whether the page draws with System::init3D; the engine puts the 2D
     * framebuffer back when leaving one.
     */
    virtual bool uses3D() const { return false; }
    /** Whether Esc and Tab (which otherwise leave and switch pages) go to the page instead. */
    virtual bool takesKey(const Event & /*ev*/) const { return false; }
    /** Whether the player asked to leave the game (its Quit dialog). */
    virtual bool wantsToQuit() const { return false; }

protected:
    /** Drawing on the 2D screen: all of it, a rectangle (clipped to it), a line of text. */
    ///@{
    void clear(uint8_t r, uint8_t g, uint8_t b);
    void fill(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b);
    void text(int x, int y, const std::string &s, Color c = {230, 230, 230});
    ///@}
    /** The window's title: the game's and the page's names, then `detail`. */
    void setTitle(const std::string &detail);

    ScreenContext &_ctx;
};

constexpr int kScreenW = 640;
constexpr int kScreenH = 480;

/**
 * Runs pages until the player leaves (Esc that no page takes, or the
 * window closed): the first with something to show first, Tab moving to
 * the next when `tabs` (the data viewer's) is set. Fails if no page has
 * anything to show.
 */
Error runPages(System &sys, Surface &screen, std::vector<std::unique_ptr<Page>> &pages, bool tabs);

/** A car the menus offer (`tune/<car>.info`). */
struct CarInfo {
    std::string base;        // "vpbug"
    std::string description; // "VW New Beetle"
    std::vector<std::string> colors;
};
/** Every car with a .info whose simulation and model are there too. */
std::vector<CarInfo> findCars(const SearchSet &files);

/**
 * The driving controls held, as the Drive page and the race screen keep
 * them: each held by the keys the Control Options bind to it (driveKeyOf).
 */
enum DriveKeys : uint32_t {
    kDriveThrottle = 1,
    kDriveBrake = 2,
    kDriveLeft = 4,
    kDriveRight = 8,
    kDriveHandbrake = 16,
    kDriveHorn = 32,
    kDriveReverse = 64
};
/**
 * The race screen's events in its menu's order (Blitz, Circuit, Checkpoint,
 * Crash Course, Cruise); an index out of range is held to the nearest end.
 */
RaceKind racePageKind(int index);
constexpr int kRacePageKinds = 5;
/** What a key is bound to (the Control Options' keys); Control::kCount for nothing. */
Control controlOf(uint32_t key);
/** The player's car takes the Control Options (auto reverse, steering). */
void applyControlOptions(CarSim &sim);
/**
 * The scene and the city's life take the Graphics and Audio Options:
 * the sky, smart rendering (the .cpvs), how far and how finely models are
 * drawn, the ambient sounds. Cheap: called every frame.
 */
void applyGraphicsOptions(CityScene &scene, CityLife &life);
/**
 * How many times the city's textures are halved (the Texture Quality:
 * none at Very High, three at Low). Taken when a city is loaded.
 */
int textureHalvings();
/** The share of pedestrians the options leave (Show Pedestrians): all or none. */
float pedestrianShare();
/** Whether headlights light the road (the Lighting Quality, half or more). */
bool headlightPoolsOn();
/** The driving control (a DriveKeys bit) a key holds, or 0. */
uint32_t driveKeyOf(uint32_t key);
/** The car's controls for the driving controls held. */
CarControls controlsOf(uint32_t keys);

/**
 * The speed, gear, revs and (`damage` 0..1) damage: with the game's
 * pictures, if loaded, along the bottom left of the map (which starts at
 * x = `right`); else as text, bottom right, ending there.
 */
void drawSpeedometer(Surface &overlay, const CarSim &sim, int right, float damage, const HudPictures &pictures);
/**
 * The game's rear-view mirror, top right of the frame (x 447, y 0, 193 x 77
 * at 640 x 480, as on its screens): what's behind the car, flipped as a
 * mirror shows it. `world` draws the world for a view; the view and the
 * viewport are the whole frame's again after (the caller's view to set).
 */
void drawRearMirror(gfx::Renderer3D &renderer, const CarSim &sim, float farClip,
                    const std::function<void(const gfx::Mat4 &viewProj, const Vec3 &eye)> &world);

/**
 * The game: its menus, and a race (Blitz, Circuit, Checkpoint) from the game's race files, against
 * opponents driving their recorded paths; the Crash Course, Cruise and multiplayer too.
 */
class RaceScreen : public Page {
public:
    /** Finds the cities and cars; nothing's loaded until activate(). */
    explicit RaceScreen(ScreenContext &ctx);
    ~RaceScreen() override;
    /** Driving actions exposed to the launcher; absent overrides retain native controls. */
    static std::vector<input::Action> inputActions();
    /** Stable native control mapping derived from the same driving action catalogue. */
    static std::map<std::string, Control> nativeBindingControls();
    /** Remove only acknowledged keyboard overrides when native controllers are disabled. */
    static std::map<std::string, std::string> nativeRuntimeSettings(const std::map<std::string, std::string> &settings,
                                                                    const input::BindingSnapshot &acknowledged,
                                                                    const GameOptions &options);
    /** Install a session-owned callback for successfully persisted menu changes. */
    void setOptionsCommitted(std::function<void()> callback) { _optionsCommitted = std::move(callback); }
    /** Configure per-target driving overrides before activating the race screen. */
    void configureInput(const std::map<std::string, std::string> &settings);
    /** "Race". */
    const char *name() const override { return "Race"; }
    /** 1, or 0 if there's no city or no car to race with. */
    size_t count() const override { return _cities.empty() || _cars.empty() ? 0 : 1; }
    /** Starts 3D rendering, loads the menus and the city; without 3D, says so on the screen. */
    void activate() override;
    /** Leaves any session and lets go of the city, the cars and the renderer. */
    void deactivate() override;
    /** A key, click or typing, for the menus or the race. */
    void handleEvent(const Event &ev) override;
    /** Steps the race, the session and the menus, and draws the frame. */
    void update(uint64_t nowMs) override;
    /** Whether 3D rendering started; without it, it says so, paced as 2D. */
    bool uses3D() const override { return _renderer != nullptr; }
    /** Esc in the game's menus and in a race, and Tab (the Map Toggle) in a race. */
    bool takesKey(const Event &ev) const override;
    /** Whether the player chose to quit from the game's menus. */
    bool wantsToQuit() const override { return _quit; }

    /** A race for startChosen(): as the menus' choices, by the files' names. */
    struct ChosenRace {
        std::string city; ///< "sf" or "london".
        RaceKind kind = RaceKind::kBlitz;
        int index = 0;
        bool professional = false;
        std::string car; ///< Its base name.
    };
    /**
     * Starts a race without the menus, the car driving itself through its
     * checkpoints: for tools. Fails, as the menus would, on one that isn't
     * open to the driver.
     */
    Error startChosen(const ChosenRace &chosen);
    /** Whether the race under way has ended. */
    bool raceEnded() const { return _state == State::kFinished; }
    /** What the results say of the race that ended. */
    const std::string &outcome() const { return _outcome; }
    /** Told of each fact the achievements are judged by as it changes: for tools. */
    void watchProgress(std::function<void(const std::string &name, std::optional<int64_t> value)> watcher) {
        _progressWatcher = std::move(watcher);
    }

private:
    std::function<void()> _optionsCommitted;
    // The achievements (docs/engines/age/games/mm2/systems/achievements.md).
    DriverProgress _driverProgress;
    std::function<void(const std::string &name, std::optional<int64_t> value)> _progressWatcher;
    std::map<std::string, std::optional<int64_t>> _progressTold; // the watcher's
    bool _selfDriving = false;                                   // startChosen()'s
    bool fairPlay() const;
    void recordChanged();
    void judge(float dt);
    bool counts() const;
    int playerPlace() const;
    enum class State { kMenu, kCountdown, kRacing, kFinished };
    struct Racer {
        std::unique_ptr<CarActor> car;
        PathDriver driver; // opponents only
        std::string name;
        size_t next = 0;           // index into _targets of the next checkpoint (in any order: how many cleared)
        std::vector<bool> cleared; // in a race in any order, those cleared
        size_t lastCleared = 0;
        float finishTime = -1;
        bool player = false;
        uint8_t peer = kNoPlayer;  // another player's car (multiplayer), driven by what its driver sends
        uint8_t botId = kNoPlayer; // a computer player the host drives (multiplayer)
        GoldBot bot;               // and its mind, outside the races
        // An opponent: where along its path it's nearest each checkpoint
        // (its path doesn't always go through them all).
        std::vector<size_t> gatePoints;
        float throttle = 0;     // as last driven, for its sound on the others' machines
        uint8_t resets = 0;     // times put back (fallen out, stuck), counting on
        float putBackAt = -100; // the race clock when it last was
        // Another player's car on this machine: its engine and its damage,
        // as its own machine says them.
        std::unique_ptr<EngineSound> engine;
        std::unique_ptr<CarWear> wear;
        uint8_t dentsSeen = 0;
        bool dentsKnown = false;
        float damageShown = 0;
        // The host's own account of another player's race: where its car
        // last was, and how many times it had been put back then.
        Vec3 seenAt{};
        bool seen = false;
        uint8_t seenResets = 0;
    };

    void loadCity();
    void startRace();
    void endRace();
    void stepRace(float dt);
    float progressOf(const Racer &r) const;
    void drawCheckpoints();
    void drawArrow();
    void drawOpponentMarkers();
    void drawMap(float dt);
    void drawMenu();
    void drawRaceHud();
    void judgeLesson(float dt, bool checkpoint, float impact);
    // The race's message `offset` into its event's group of mmlang.dll's
    // strings, or `fallback`.
    std::string raceMessage(int offset, const std::string &fallback) const;
    void drawCentred(const std::string &text, int y, Color color, int scale);
    bool lesson() const { return _race.kind == RaceKind::kCrashCourse; }
    // The race menu's Cruise, and the stunt under it (race_cruise.cpp).
    bool cruising() const { return _race.kind == RaceKind::kCruise && _race.index != kStuntRace; }
    bool stunt() const { return _race.kind == RaceKind::kCruise && _race.index == kStuntRace; }
    void startCruise();
    void stepCruise(float dt);
    void drawCruiseHud();
    float _cruiseHold = 0;      // seconds busted or wrecked shows before the car's put back
    float _stuntMessageFor = 0; // "Put the pedal to the metal!" after the start
    uint32_t _stuntMessage = 0;
    Vec3 _pierEnd{}; // where the stunt's pier ends (the ground stops)
    const Waypoint &targetPoint(size_t k) const { return _race.waypoints[_targets[k]]; }
    bool anyOrder() const;
    // The checkpoint the racer is making for: its next, or (the player in
    // any order) the arrow's.
    size_t targetOf(const Racer &r) const;
    // A racer's checkpoints still to clear, in order (the player's by default).
    std::vector<size_t> remaining(const Racer &r) const;
    std::vector<size_t> remaining() const { return remaining(_racers.front()); }
    void clearCheckpoint(Racer &r, size_t k);
    void pickCheckpoint(int step);
    void drawCheckpointMarkers();

    std::vector<CityInfo> _cities;
    std::vector<CarInfo> _cars;
    gfx::Renderer3D *_renderer = nullptr;
    std::unique_ptr<CityScene> _scene;
    CollisionWorld _world;
    RoadGraph _roads;
    RoadGraph _botRoads; // the road map's (city/<map>.bai), for computer players
    CityLife _life;
    std::unique_ptr<FlareDrawer> _flares; // with the scene's textures
    std::unique_ptr<SmokePuffs> _smoke;   // a damaged car's
    CarWear _wear;                        // the player's car's damage
    bool _fill = false;
    Surface _overlay;
    std::string _error;
    int _loadedCity = -1;

    // The menu's choices.
    int _field = 0;
    int _city = 0;
    int _kind = 0;
    int _raceIndex = 0;
    int _level = 0;
    int _car = 0;
    std::vector<std::string> _raceNames;

    State _state = State::kMenu;
    RaceDefinition _race;
    std::vector<size_t> _targets; // the waypoints to reach, in order (laps unrolled)
    std::vector<Racer> _racers;   // the player first
    float _clock = 0;             // seconds since the start (negative counting down)
    std::string _outcome;
    EngineSound _engine;
    CarSounds _sounds;
    GameMusic _music;
    Dashboard _dash; // for the in-car camera
    HudMap _hudMap;
    HudPictures _pictures;
    int _shift = 0;
    bool _manual = false;
    std::vector<CarCamera> _cameras;
    int _camera = 0;
    CameraFollow _cameraPos{};
    CameraBlend _blend; // a change of camera, blended
    ViewControls _view; // the game's view controls (Thrill Cam, looking round...)
    input::Resolver _driveInput;
    settings::TransmissionProfile _transmission;
    settings::GearSelection _gearRequest;
    float _clutch = 0;
    settings::GearSelector _gearSelector;
    std::set<Control> _driveOverrides;
    std::vector<std::string> _reservedNativeBindings;
    std::set<Control> _driveHeld;
    uint32_t _nativeDriveKeys = 0;
    bool _driveConfigured = false;
    bool _driveFocused = true;
    bool _driveArmed = false;
    bool _driveContext = false;
    bool drivingInputActive() const;
    void releaseDriveInput();
    void updateDriveInput(const GamepadState *primary);
    void pressDriveControl(Control control, bool down);
    PadDrive _pad;           // a game controller's sticks and triggers
    PadShaker _shaker;       // a knock felt through it
    CdPlayer _cd;            // the CD player
    float _airFor = 0;       // seconds the player's car has been off the ground
    bool _airPlayed = false; // the big-air motif, this jump
    CameraView _lastView;    // the last frame's
    bool _cameraReset = true;
    uint32_t _keys = 0;
    uint64_t _lastMs = 0;
    float _orbit = 0; // the menu's camera, round the start
    GameStrings _strings;
    LessonJudge _judge;
    std::string _beatenAll; // "You've beaten all the Blitz races!!", once they are
    float _finalLapFor = 0; // seconds "Final lap!" has left
    float _sunkFor = 0;     // seconds "Sleep with the fishes!" has left, after a car's sunk
    float _resultsTime = 0; // seconds the results have been up
    int _lastLap = 0;
    std::vector<float> _lapEnds; // the clock at each of the player's laps' ends
    // the time shown after a checkpoint, and for how long yet
    float _splitFor = 0;
    float _split = 0;
    bool _splitIsLap = false;
    float _targetStill = 0;     // seconds the car to destroy has stood still
    std::string _unlockMessage; // the results screen's: what the race opened
    bool _hudShown = true;      // the game's HUD Toggle
    bool _mirror = false;       // the rear-view mirror (Rear View Mirror)
    // A Checkpoint or Blitz race alone: the player's checkpoints in any
    // order, the finish once they're all cleared (the game's help); the
    // arrow at the nearest, or the one picked (Next/Prev. Checkpoint).
    int _picked = -1;
    gfx::Mat4 _viewProj{}; // this frame's, for the opponents' markers
    PlayerRecord _record;  // the current driver's
    // The race's conditions as the menus changed them (else its own).
    FrontEnd::Choice::Conditions _conditions;
    bool _conditionsChanged = false;
    DriverRoster _roster;
    void switchDriver();
    bool _openAll = false;  // U: every race and car open, whatever the record says
    bool _recorded = false; // this race's result is in the record
    // Where a race stopped to replay it was left, and whether the replay
    // brought it back anywhere else.
    Vec3 _leftAt{};
    size_t _leftNext = 0;
    bool _strayed = false;

    std::unique_ptr<FrontEnd> _front;   // the game's menus, when their files are there
    std::unique_ptr<CarActor> _showCar; // the garage's car
    int _showCarIndex = -1;
    int _showPaint = -1;
    int _paint = 0;

    bool raceIsOpen(int index) const;
    bool carIsOpen(int car) const;
    void recordResult();
    void menuEvent(const Event &ev);
    void drawGarageCar(float dt);
    // The HUD arrow over the car pointing to `to`; `little`: the Opponent
    // Position's, smaller, lower and always green.
    void drawArrowTo(const Vec3 &to, bool blitz, bool little = false);

    // Replays (race_replay.cpp): the race being driven is recorded; a
    // replay runs its race again from what was recorded.
    Replay _recording;
    Replay _playback;
    bool _replaying = false;
    bool _replayOfThisRace = false; // the instant replay of the race just driven (else one loaded)
    bool _replaySaved = false;
    bool _replayQuitting = false; // asked to save on the way out
    size_t _replayFrame = 0;
    bool _replayPaused = false;
    double _replayAccum = 0;
    int _replayCam = 0;   // the car's cameras, then (the last) the roadside one
    int _replayFocus = 0; // the replay bar's button
    Vec3 _tvAt{};
    bool _tvSet = false;
    float _tvSide = 1;
    std::string _replayNote;
    void recordFrame(float dt);
    /** Effective transmission controls, shared by recording and live driving. */
    void transmissionControls(CarControls &controls, bool &manual) const;
    void markRecording();
    void startReplay(Replay replay);
    void playFrame();
    void stepReplay(float dt);
    void endReplay();
    bool replayEvent(const Event &ev);
    std::string replayWord(int button) const; // the bar's word for it
    void replayButton(int which);
    CameraView replayCamera(float dt, float &fov);
    void drawReplayBar();
    void gameMenuEvent(const Event &ev);
    // Where quitting a replay goes back to: the menus (a replay loaded),
    // the results, or the race paused (it's run on to where it was).
    enum class ReplayReturn { kMenu, kResults, kRace };
    ReplayReturn _replayReturn = ReplayReturn::kMenu;

    // The race's own menus (race_menus.cpp): paused (Esc), and the
    // game's results screens; the menus' music and voices.
    bool _paused = false;
    bool _results = false;
    int _pauseFocus = 0;
    int _resultsFocus = 0;
    std::string _lastFocus; // the menu control last spoken for
    std::unique_ptr<MenuPictures> _menuPictures;
    void pauseEvent(const Event &ev);
    void resultsEvent(const Event &ev);
    void drawPauseMenu();
    void drawResults();
    void menuSounds();
    void playVoice(const std::string &clip);
    bool nextRaceOpen() const;
    void instantReplay(ReplayReturn back);
    std::string replayDefaultName() const;

    // Multiplayer (race_net.cpp): the game's multiplayer menus, then the
    // session's game, each car driven on its own machine.
    std::unique_ptr<GameMenus> _game;  // the Options and the main menu's dialogs
    std::unique_ptr<HelpViewer> _help; // the navigation bar's Help
    bool _quit = false;
    std::unique_ptr<NetMenus> _net;
    bool _netMenus = false;     // the multiplayer menus are up
    bool _netGame = false;      // playing a multiplayer game
    bool _garageForNet = false; // the garage's open for the lobby's car
    uint64_t _nowMs = 0;
    GoldGame _gold;
    uint32_t _goldSeen = 0;                                  // the last gold event said
    std::map<std::string, std::vector<std::string>> _speech; // the announcer's Cops & Robbers lines
    std::string _netMessage;
    float _netMessageFor = 0;
    int _minutesSaid = 0;   // the last "N minutes remaining"
    bool _chatting = false; // typing a line to the others
    std::string _chatLine;
    void netUpdate(uint64_t nowMs);
    void startNetGame();
    void endNetGame();
    void stepNet(float dt);
    void driveRemote(Racer &r, float dt);
    bool netEvent(const Event &ev);
    void drawNetHud();
    void drawNetLines();
    void drawGold();
    void netSay(const std::string &text);
    void announce(const GoldEvent &e);
    Vec3 gridSlot(const Vec3 &centre, float yaw, size_t slot) const;
    std::vector<Waypoint> _places; // the city's Cops & Robbers places (computer players cruise between them)
    uint8_t netIdOf(const Racer &r) const;
    std::vector<GoldGame::Car> netCars() const;
    void syncNetRacers();                                      // the cars as the session's players come and go
    void takeOverBot(Racer &r);                                // an old host's computer player, now ours to drive
    void remoteLook(Racer &r, const NetCarState &s, float dt); // another's engine and damage
    void checkProgress(Racer &r, const NetCarState &s);        // the host's count of its checkpoints
    std::set<uint8_t> _unloadable;                             // players whose cars couldn't be loaded
    std::map<uint8_t, std::pair<size_t, float>> _progress;     // the host's count of each: next checkpoint, finish
    NetCarState carStateOf(const Racer &r) const;
    void planBot(Racer &r, float dt, const std::vector<GoldGame::Car> &cars);
};

} // namespace reluva::age
