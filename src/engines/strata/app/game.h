// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "common/meeting.h"
#include "common/system.h"
#include "engines/engine.h"
#include "engines/strata/app/audio_out.h"
#include "engines/strata/app/canvas.h"
#include "engines/strata/app/content.h"
#include "engines/strata/app/controls.h"
#include "engines/strata/app/menu.h"
#include "engines/strata/app/recording.h"
#include "engines/strata/app/saves.h"
#include "engines/strata/game/world.h"
#include "engines/strata/net/loopback_play.h"
#include "engines/strata/net/session.h"
#include "engines/strata/render/renderer.h"

#include <array>
#include <functional>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::strata {

/** A part of the screen, in pixels. */
struct Panel {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

/**
 * The game as the player sees it: the title and its menus, a map in
 * play with its HUD and automap, the tally after each map, saving and
 * loading. The engine gives it events, then has it catch up with the
 * clock and draw, every frame.
 */
class Game {
public:
    /** What the game wants of the engine. */
    enum class Request { kNone, kQuit, kEditor };

    Game(System &sys, Content &content, const GameTarget &target, AudioOut &audio, Canvas &canvas);

    void event(const Event &e);
    /** Plays the ticks due by `millis` (System::getMillis()). */
    void update(uint64_t millis);
    void draw(Surface &screen);

    Request request() const { return _request; }
    void clearRequest() { _request = Request::kNone; }

    /** Shows the title and its menu. */
    void showTitle();
    /** Back from the editor: the mouse and the controls set again as the game has them. */
    void resume();
    /**
     * Plays a map from the editor: `level` as it is now, from its player
     * start or from `from`. Its menu offers the way back.
     */
    void testPlay(const Level &level, const std::string &mapName, std::optional<Camera> from, int skill);
    /** Whether it's playing from the editor. */
    bool testing() const { return _testing; }
    /**
     * Loads saved game `id` (the launcher's Continue Game).
     * @return Why it couldn't be, its menu showing the title.
     */
    Error loadGame(const std::string &id);
    /** Starts a new game: an episode at a skill. */
    Error newGame(int episode, int skill);
    /**
     * Starts a game of several players on one screen, split between them:
     * co-op or deathmatch on map `map`, going on from it as its next says.
     * @param lockstepLag the lockstep test's lag in milliseconds (each
     *     player's world played on its own, kept in step as network play
     *     keeps them); -1 to play one world for all
     */
    Error newSplitGame(const GameRules &rules, const std::string &map, int skill, int lockstepLag = -1);
    /**
     * Hosts a network game here, its lobby opened, and lists it at the
     * meeting server if one is set (Options::meetingServer).
     */
    Error hostNetwork();
    /** Joins the network game hosted at `at` (a meeting address, for one listed there), its lobby opened. */
    Error joinNetwork(const net::Address &at);
    /** On a host, starts the network game with the lobby's players; false if there's no one to play with. */
    bool startNetwork();
    /** The network game being set up or played, if there is one (for tests). */
    NetSession *network() { return _net.get(); }
    /** The menu on top, or nullptr if none is open (for tests). */
    Menu *topMenu() { return _menus.empty() ? nullptr : &_menus.top(); }
    /** The options as the game has them (for tests). */
    Options &options() { return _options; }
    /** This machine's player: the first, but in a network game's world (not one under its lobby). */
    int me() const { return _net && _netWorld ? _net->me() : 0; }
    /** The lines said in a network game still shown, oldest first: "Bo: Go left." */
    std::vector<std::string> chatShown() const {
        std::vector<std::string> out;
        for (const ChatShown &c : _chatShown)
            out.push_back(c.text);
        return out;
    }
    /** The lockstep test's worlds, if it's being played (for tests). */
    LoopbackPlay *loopback() { return _loopback.get(); }
    /** Whether a map is in play (not the title, a tally or a menu over it). */
    bool playing() const;
    /** The world in play, if one is (for tests). */
    World *world() { return _world.get(); }
    /** The name of the map in play, or last played. */
    const std::string &mapName() const { return _mapName; }
    /** The episode's floors left and kept, and the one in play as it was come to (for tests). */
    const KeptFloors &keptFloors() const { return _floors; }
    /** The captions on the screen, newest last, as drawn: for tests. */
    std::vector<std::string> captionLines() const;
    /** Adds the captions of sounds heard: each frame's, while the Captions option is on, and a test's. */
    void caption(const std::vector<Heard> &heard);
    /** Whether the map in play is being recorded, or is a demo playing. */
    ///@{
    bool recording() const { return _run && !_run->playing(); }
    bool playingDemo() const { return _run && _run->playing(); }
    ///@}
    /**
     * Plays the demo in `file`, as the title does after a while untouched.
     * Any key or click goes back to the title.
     * @return Why it can't: damaged, another project's, its map changed since.
     */
    Error playDemo(const std::filesystem::path &file);
    /** The file the last recording was written to, empty with none (for tests). */
    const std::filesystem::path &lastRecording() const { return _lastRecording; }
    /** The title of the menu on top, empty with none (for tests). */
    std::string menuTitle() { return _menus.empty() ? std::string() : _menus.top().title; }
    /**
     * The player's view as it's drawn now, between ticks, turned by the
     * mouse's motion no tick has taken yet; a default one with no world.
     */
    Camera camera() const { return camera(0); }
    /** Player `player`'s view, in split screen; turned by the mouse for the first. */
    Camera camera(int player) const;
    /** Where on the screen each player's part of it is, in split screen (for tests). */
    std::vector<Panel> panels(int screenW, int screenH) const;

private:
    enum class Mode { kTitle, kPlaying, kTally, kFinale };

    Error startMap(const std::string &name, const std::vector<Inventory> &inventories, bool autosave);
    // A world of the game's rules and options on `level`, each player carrying their own of `carried`.
    // Its seed kept in _seed, for the lockstep test's other worlds.
    std::unique_ptr<World> makeWorld(Level &level, int skill, const std::vector<Inventory> &carried);
    // In a split screen game with the lockstep test chosen, each player's world on its own, from this map's start.
    void startLockstep();
    // What each player in the world carries.
    std::vector<Inventory> carried() const;
    // Whether the game is of more than one player: no saves and no recordings.
    bool several() const { return _rules.players > 1; }
    // Several players on this screen: not a network game's.
    bool split() const { return several() && !_net; }
    // The split screen and network games' choices: the game, map, skill, monsters and limits.
    void addGameChoices(Menu &m, const std::vector<std::string> &maps);
    void chooseStartMap(const std::vector<std::string> &maps);
    void openNetworkMenu();
    void openJoinMenu();
    void openLobbyMenu();
    // A line to say to the others in a network game.
    void openSayMenu();
    // What player `player` is called: in a network game, their name.
    std::string nameOf(int player) const;
    // The players' frags, most first, at the top right: a network deathmatch's.
    void drawFrags(int width, int height);
    // What was said lately, over the bottom left.
    void drawChat(int height);
    // A line of text typed into `target`, at most `most` bytes, kept in the options.
    void openTextMenu(const std::string &title, std::string *target, size_t most, const std::string &footer);
    // The network's news each frame, `elapsed` milliseconds on: the lobby, the game's start and end.
    void updateNetwork(uint64_t elapsed);
    // The network game is over: back to the title, saying why, if there's a why.
    void endNetwork(const std::string &why);
    void startNetworkWorld();
    // The network game's ticks due and ready: `first` this frame's input, `rest` the keys held, for the ticks after.
    void netTicks(TickInput first, const TickInput &rest);
    // The split screen menu's choices, as a network game's.
    NetStart netSettings() const;
    // Every map's file and things.ini: two machines with a different one can't play together.
    uint32_t projectCheck() const;
    bool meetingAddress(net::Address &out);
    void beginMap();
    // Starts the map in play again after a death or from the menu: a floor as it was come to, any other map from
    // its start with what was carried onto it.
    void restartMap();
    // Classic Rules' last life lost: the title, and the score.
    void gameOver(int score);
    // The episode in play's floors: none for most.
    const std::vector<std::string> &floors() const;
    // Which of them the map in play is, from 1; 0 for none.
    int floorHere() const;
    // A travel special set off: to the floor it names, or the floors to choose from.
    void travel();
    // Goes to the episode's floor `floor`, from 1, keeping the map in play as it's left.
    Error goToFloor(int floor);
    void openFloorMenu();
    void startRecording();
    // Writes the recording, if there's one, and stops it; the demo playing stops too.
    void stopRecording();
    void playNextDemo();
    void tickPlay();
    TickInput readInput();
    float mouseTurn() const;
    float mouseLook() const;
    void endMap();
    void leaveTally();
    // Saves in slot `id`, under `name` if one's given, else the map's title, the skill and the time played.
    void saveGame(const std::string &id, const std::string &name = {});
    void openPauseMenu();
    void openTitleMenu();
    void openOptions();
    void openSkillMenu(int episode);
    void openSplitScreenMenu();
    void openSaveMenu(bool saving);
    // Every control and what it's bound to, to read: they're changed in the launcher.
    void openControls();
    // The names of the first `most` bindings of action `id`, joined by "or"; "nothing" for none.
    std::string boundTo(const std::string &id, size_t most = 1) const;
    // The text's size, of its usual: the Text Size option.
    float textScale() const { return float(_options.textSize) / 100.0f; }
    // The menu naming a save in slot `id` before it's written, starting from `name`; `replacing` one already there.
    void openNameMenu(const std::string &id, const std::string &name, bool replacing);
    // Keys and text typed into the top menu's text; whether the event was one.
    bool typeInto(const Event &e);
    void openCheats();
    void showMessage(const std::string &title, const std::string &text);
    /** A Yes or No menu over the others, No chosen first; Yes takes it away and does `yes`. */
    void confirm(const std::string &question, std::function<void()> yes);
    /**
     * Whether doing `then` would lose play: the player alive and not testing,
     * and more than a few seconds played since the map started (`sinceSave`
     * false) or since the last save, load or start (true). Asks first if so.
     */
    void unlessUnsaved(bool sinceSave, const std::string &question, std::function<void()> then);
    void updateMouseMode();
    void playSounds();
    void drawCaptions();
    void drawHurtArc();
    void setContext();
    bool pressed(const char *action);

    // Each player's view, HUD and map, in their part of the screen.
    void drawPanels(Surface &screen);
    void drawScores();
    void drawView(Surface &screen);
    void drawHud();
    void drawAutomap();
    void drawTerminal();
    void drawTally();
    void drawScoresTally(uint32_t shown);
    void drawFinale();
    void drawTitle(Surface &screen);

    System &_sys;
    Content &_content;
    GameTarget _target;
    AudioOut &_audio;
    Canvas &_canvas;
    Options _options;
    input::Resolver _input;
    std::vector<input::Action> _actions;
    std::map<std::string, bool> _held; // each action's state last frame, to tell a press
    bool _contextIsPlay = false;
    bool _relativeMouse = false;
    bool _textInput = false; // whether the system is sending text, for a menu typing
    float _keyTurn = 0;      // what the keys turned and looked this frame, which go on every tick
    float _keyLook = 0;
    float _tickedTurn = 0; // the mouse's motion as the view showed it before the last tick, which it keeps
    float _tickedLook = 0;
    float _heldTurn = 0; // the mouse's motion no tick has taken, kept from a frame that read none (a pause's)
    float _heldLook = 0;

    Mode _mode = Mode::kTitle;
    MenuStack _menus;
    Request _request = Request::kNone;
    Renderer _renderer;
    Frame _frame;
    std::vector<SpriteInstance> _sprites;
    std::vector<PlaneHeights> _planes;
    std::vector<int> _seen;
    GameRules _rules; // of the game in play
    int _viewer = 0;  // whose view, HUD and map are being drawn
    Surface _panel;   // a player's part of a split screen, drawn before it's put there
    // The pads' buttons, players 2 to 4's, as their last tick had them; and the split screen menu's choices.
    std::array<uint32_t, kMaxPlayers> _padHeld{};
    GameRules _splitRules{PlayMode::kCoop, 2};
    size_t _splitMap = 0;
    int _splitSkill = kStandard;
    int _splitLag = -1; // the lockstep test's lag in milliseconds, -1 for none: each player's world played on its own
    std::unique_ptr<LoopbackPlay> _loopback;
    std::unique_ptr<NetSession> _net;
    std::unique_ptr<NetBrowser> _browser;               // the network asked for games, while joining
    std::unique_ptr<net::MeetingSocket> _meetingFinder; // the meeting server asked, while joining
    net::MeetingSocket *_meetingHost = nullptr;         // the hosted game's listing there, owned by _net
    std::vector<NetFound> _found;                       // both's, as the join menu shows them
    uint64_t _netMillis = 0;                            // a clock for the network that never goes back
    uint64_t _listedAt = 0;                             // when the meeting server was last told, or asked
    bool _netWorld = false;                             // the network game's world is being played
    size_t _lobbyDepth = 0;                             // the menus with the lobby on top; fewer, it's been left
    uint64_t _stalledSince = 0;                         // waiting for another player's input, since
    int _stalledFor = kNone;
    struct ChatShown {
        std::string text; // "Bo: Go left."
        int from = 0;
        uint64_t until = 0; // shown until, in _netMillis
    };
    static constexpr uint64_t kChatShownMillis = 10000;
    static constexpr size_t kChatLinesShown = 5;
    std::deque<ChatShown> _chatShown;
    uint32_t _seed = 1;
    bool _desyncTold = false;

    std::unique_ptr<Level> _level; // the map in play, changed by it
    std::unique_ptr<World> _world;
    std::string _mapName;
    int _episode = 0;
    int _skill = kStandard;
    std::vector<Inventory> _startInventories; // what each player carried onto the map in play
    KeptFloors _floors;
    uint32_t _savedAt = 0; // the world's time at the last save, load or start of the map
    bool _testing = false;
    Level _testLevel; // the editor's map, to start it again
    std::optional<Camera> _testFrom;
    std::unique_ptr<RecordingRun> _run; // the map being recorded, or the demo playing
    uint8_t _cheatsChosen = 0;          // since the last tick, for the recording
    int _runStarts = 0;                 // the run's starts() the view was last set for
    std::filesystem::path _lastRecording;
    uint32_t _idleSince = 0; // _uiTick at the last key, click or motion, for the title's demos
    size_t _nextDemo = 0;

    std::unique_ptr<Level> _titleLevel; // shown behind the title menu
    float _titleAngle = 0;

    // The sounds heard lately, in words, oldest first, while the Captions option is on.
    struct Caption {
        std::string text;
        float bearing; // as Heard's
        bool local;
        uint64_t until; // _uiMillis it's gone by
    };
    static constexpr size_t kMaxCaptions = 5;
    static constexpr uint64_t kCaptionMillis = 3000;
    std::vector<Caption> _captions;
    static std::string captionLine(const Caption &cap);

    uint64_t _lastMillis = 0;
    double _ticksDue = 0;
    float _frac = 0;
    // The title's, menus' and tally's own clock: milliseconds, and the same in 60ths of a second, so they
    // keep their pace at any frame rate.
    uint64_t _uiMillis = 0;
    uint32_t _uiTick = 0;
    bool _automap = false;
    float _mapZoom = 0.35f; // screen pixels a map unit, on an 800-high screen
    int _fpsFrames = 0;
    uint64_t _fpsSince = 0;
    int _fps = 0;

public:
    /** Classic Rules' points for a map ended, a part each: every kill, item and secret, and seconds under par. */
    struct Bonus {
        int kills = 0;
        int items = 0;
        int secrets = 0;
        int time = 0;
    };
    static constexpr int kPerfectBonus = 10000; // all of a kind on a map that has some
    static constexpr int kParPoints = 500;      // each second under par
    /** The bonus for one player's map just ended, its par `par` in seconds (0: none). */
    static Bonus bonusFor(const World &world, int par);

private:
    struct Tally {
        std::string title;
        std::string next;
        std::string nextTitle;
        int kills = 0;
        int totalKills = 0;
        int items = 0;
        int totalItems = 0;
        int secrets = 0;
        int totalSecrets = 0;
        int helped = 0;
        int harmed = 0;
        int totalPeople = 0;  // none: no people row
        bool classic = false; // GameRules::classic: the bonuses, score and lives shown
        Bonus bonus;
        int score = 0; // with the bonuses
        int lives = 0;
        uint32_t ticks = 0;
        int par = 0;
        uint32_t shownSince = 0;
        std::vector<Inventory> inventories;
        // Each player's, in a game of several; frags only in a deathmatch.
        struct Score {
            int kills = 0;
            int items = 0;
            int secrets = 0;
            int frags = 0;
        };
        std::vector<Score> scores;
        PlayMode mode = PlayMode::kSingle;
    };
    Tally _tally;
};

} // namespace reluva::strata
