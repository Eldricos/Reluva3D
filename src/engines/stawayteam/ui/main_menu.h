// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/archive.h"
#include "common/system.h"
#include "engines/stawayteam/formats/text_object.h"
#include "engines/stawayteam/game/bindings.h"
#include "engines/stawayteam/game/campaign.h"
#include "engines/stawayteam/game/controls.h"
#include "engines/stawayteam/ui/briefing.h"
#include "engines/stawayteam/ui/debriefing.h"
#include "engines/stawayteam/ui/button.h"
#include "engines/stawayteam/ui/credits.h"
#include "engines/stawayteam/ui/difficulty.h"
#include "engines/stawayteam/ui/settings.h"
#include "engines/stawayteam/ui/key_config.h"
#include "engines/stawayteam/ui/map_screen.h"
#include "engines/stawayteam/ui/music.h"
#include "engines/stawayteam/ui/net_menus.h"
#include "engines/stawayteam/ui/save_menu.h"
#include "engines/stawayteam/ui/sound_options.h"
#include "engines/stawayteam/ui/team_selection.h"
#include "engines/stawayteam/game/options.h"
#include "engines/stawayteam/ui/font.h"

#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::stawayteam {

/**
 * Brightens `screen` as the game's brightness `gamma` (1 to 1.5, times the
 * screen's fade) does in 16-bit colour: (gamma - 1) x 128 added to each
 * colour, in the steps a 5-bit red and blue and a 6-bit green have, kept
 * to 0-255, nothing under 8 either way, and taken away when it's below 0
 * (0x5587a2, 0x455c50, 0x455d80).
 */
void brightenScreen(Surface &screen, float gamma);

/**
 * The confirm dialog ("Are you sure you want to exit the game?"): a
 * question and Yes and No, laid out by Rules.txt's `Confirm Dialog`, in
 * the middle of the screen.
 */
class ConfirmDialog {
public:
    /**
     * The dialog asking `question`, on a screen of that size, with Yes and
     * No; or with `okOnly`, saying it with OK alone. `data` must outlive it.
     */
    ConfirmDialog(const Archive &data, const TextObject &rules, std::string question, int screenW, int screenH,
                  bool okOnly = false);

    /** What `ev` does to it: true or false once it's answered, until then nothing. */
    std::optional<bool> handleEvent(const Event &ev, audio::Mixer *mixer);
    void draw(Surface &screen) const;

private:
    image::Image _background;
    Font _questionFont;
    std::array<Font, 2> _buttonFonts;
    ButtonGroup _buttons; // Yes, then No; or OK alone
    std::string _question;
    bool _okOnly;
    int _questionY = 0;
    // Its top left: in the middle of the screen (inferred).
    int _x;
    int _y;
};

/**
 * The screen shown as a map loads (0x5c5700, 0x4f7860): Interface/Loading,
 * LOADING in Placar Condensed, and the Loading Spinner sequence turning.
 */
class LoadingScreen {
public:
    /** Its picture, font and spinner from `data`, which needn't outlive it. */
    explicit LoadingScreen(const Archive &data);

    /** Whether its picture's there to show. */
    bool loaded() const { return _picture.w > 0; }
    /** Draws it, the spinner as it is `now` ms in. */
    void draw(Surface &screen, uint64_t now) const;

private:
    image::Image _picture;
    Font _font;
    Animation _spinner;
};

/**
 * The main menu: what Rules.txt's `Main Menu` puts on its screen (its
 * "nernies": movies, looping, and pictures, each at its position), the
 * startup song, and its six buttons. Start New Game asks the difficulty,
 * Load Save Game shows the saves, Play Network Game the network's screens,
 * Settings the settings, Credits the credits, and Quit asks to be sure.
 */
class MainMenu {
public:
    /**
     * The menu as `rules` describes it, its files from `data` and the
     * install's movies, the settings window changing `options`; `sys`,
     * `screen`, `data`, `options` and `mixer` (nullptr: no sound) must
     * outlive it. A new game starts at mission `firstMission` (1 to 18).
     * Games are saved in `saves` (none without it), and each again in the
     * original program's format in `originalSaves` (none without it). The
     * load screen lists the original's saves from there and from the
     * install's `Save Game`.
     */
    MainMenu(System &sys, Surface &screen, const Archive &data, const std::filesystem::path &install,
             const TextObject &rules, GameOptions &options, audio::Mixer *mixer, int firstMission = 1,
             std::filesystem::path saves = {}, std::filesystem::path originalSaves = {});
    ~MainMenu();

    /** The map shown, once a mission's begun; nullptr before. */
    ///@{
    const MapScreen *shownMap() const { return _mapScreen; }
    MapScreen *shownMap() { return _mapScreen; }
    ///@}
    /** The mission begun last (1 to 18); 0 before one has. */
    int missionNumber() const { return _mission.number; }
    /** Whether a word to the player is shown, waiting for their OK. */
    bool noticeShown() const { return _notice != nullptr; }

    /**
     * The target's settings, for the actions set in Game Controls: read
     * from what they're bound to there, on the map, in place of the game's
     * own bindings for them.
     */
    void setLauncherBindings(const std::map<std::string, std::string> &settings) {
        _launcherBindings.configure(settings, _options.controls);
    }

    /**
     * A save (with its state) to go straight into as run() starts, as if
     * loaded from the load screen: Continue Game.
     */
    void continueGame(SaveGame save) { _continue = std::move(save); }

    /** Shown until the player quits (then true), or the window is closed (then false). */
    bool run();

    /**
     * What it found to show: "movie <name> at x,y", "picture <name> at
     * x,y", "button <label> at x,y".
     */
    const std::vector<std::string> &contents() const { return _contents; }

private:
    struct Part;

    // Draws the screen, its windows over it if there are any.
    void draw();
    // `p` as the mouse pointer, if it isn't already.
    void showCursor(const Animation::Picture *p);
    // The options' brightness over the screen as it's drawn.
    void brighten();
    // A new game: the first mission's briefing and team selection, those
    // it has.
    void startGame();
    // Mission `number`, from its briefing, its team selection or its map,
    // the first of those it has; saved as it begins unless it's `loaded`
    // from a save.
    void beginMission(int number, bool loaded = false);
    void showTeamSelection();
    // The mission's first map, `team` on it.
    void startMission(std::vector<TeamMember> team);
    // One of the mission's maps (of Levels/), loaded the first time; the
    // team's on it unless they're `arriving` later.
    MapScreen *openMap(const std::string &name, bool arriving, std::shared_ptr<const TextObject> saved = nullptr);
    // Opens, not shown, the maps `map`'s relocate actions name, and theirs.
    void openLinkedMaps(MapScreen *map);
    // One of the mission's maps if it's open, else nullptr.
    MapScreen *openedMap(const std::string &name) const;
    // A map's file under Levels/ for its name as an action gives it.
    static std::string mapFile(const std::string &name);
    // Loads one of the original program's saves (game/original_save.h).
    void loadOriginal(const SaveGame &save);
    // Writes the game as the original program saves one, in its Save
    // Game folder, named and pictured as `save` (game/original_save.h).
    void writeOriginal(const SaveGame &save);
    void showMap(MapScreen *map);
    // The LOADING screen, shown at once as a map loads.
    void showLoading();
    /** Turns the system's typed text on while a screen takes it, off otherwise. */
    void syncTextInput();
    // Whether the map takes the player's input: shown, nothing over it.
    bool mapInFront() const;
    void endMaps();
    // Officers sent between the maps, the map shown for one chosen, and a
    // camera script gone on to another map.
    void moveOfficers();
    // The settings' windows, over the main menu or a map.
    void drawWindows(uint64_t now);
    // After the game's last mission, its end: false if it isn't the last.
    bool finishGame();
    std::vector<TeamMember> startingTeam() const;

    System &_sys;
    Surface &_screen;
    const Archive &_data;
    std::filesystem::path _install;
    const TextObject &_rules;
    GameOptions &_options;
    audio::Mixer *_mixer;
    std::vector<std::unique_ptr<Part>> _parts;
    std::vector<std::string> _contents;
    Font _font;
    ButtonGroup _buttons;
    std::unique_ptr<ConfirmDialog> _dialog;
    std::unique_ptr<ConfirmDialog> _notice; // a word to the player with OK alone
    std::unique_ptr<CreditsWindow> _credits;
    std::unique_ptr<DifficultyWindow> _difficultyWindow;
    std::unique_ptr<SettingsWindow> _settings;
    std::unique_ptr<SoundOptionsWindow> _soundOptions;
    std::unique_ptr<KeyConfigScreen> _keyConfig;
    std::unique_ptr<TeamSelectionScreen> _teamSelection;
    std::unique_ptr<BriefingScreen> _briefing; // over the team selection, when it's from there
    // The mission's maps, by their names, and the one shown.
    std::map<std::string, std::unique_ptr<MapScreen>> _maps;
    MapScreen *_mapScreen = nullptr;
    Animation _pointer; // Interface/Cursors' Pointer
    LoadingScreen _loading;
    const Animation::Picture *_cursorShown = nullptr; // the pointer as it was last set
    std::unique_ptr<DebriefingScreen> _debriefing;
    MusicQueue _music;
    JoystickDirections _joystick; // the stick and hat as buttons
    LauncherBindings _launcherBindings;
    std::optional<uint64_t> _fadeOutStart; // ms; the briefing's EXIT fading the screen out
    int _nextMission = 0;                  // the mission after the debriefing; 0 for the main menu
    Mission _mission;
    std::vector<TeamMember> _missionTeam; // the team it started with, for a restart
    Difficulty _difficulty = Difficulty::kNormal;
    int _firstMission;
    // The game's score and items found, and as they were as the mission
    // began: what a save keeps.
    Campaign _campaign;
    Campaign _missionStart;
    std::filesystem::path _saves;
    std::filesystem::path _originalSaves; // where each save is written again for the original; empty for none
    std::optional<SaveGame> _continue;    // Continue Game's, till run() starts
    std::unique_ptr<SaveGameScreen> _saveScreen;
    std::unique_ptr<ChooseNetGameScreen> _chooseNetGame;
    std::unique_ptr<NetLobbyScreen> _netLobby;
    std::unique_ptr<netplay::Session> _net; // a network game's, from the lobby's countdown on
    bool _textInput = false;                // as last given to System::setTextInput
    bool _netWaiting = false;               // the other player, waiting for the host's go-ahead or next round
    uint32_t _netRound = 0;                 // the other player's: the host's round it's begun
    uint32_t _netStartedRound = ~0u;        // and the round whose mission it's started
    // Choose Netgame opened over the menu.
    void openNetGame();
    // The network screens' news each frame.
    void updateNetScreens(uint64_t now);
    // A network game's mission: the session kept up, the team selection
    // shared, the host deciding it, and the mission begun as it says.
    void updateNetGame(uint64_t now);
    // The roster's officers of `ids` as the campaign has them, in that order.
    std::vector<TeamMember> teamOf(const std::vector<std::string> &ids) const;
    // The host: its team and the go-ahead to the other, as it starts the mission.
    void netStart(const std::vector<TeamMember> &team);
    // The mission after one completed: in a network game the host's begins
    // it for both, a new round; the other's waits for that.
    void nextMission(int number);
    // The mission begun again with the team it had: the host's for both.
    void restartMission();
    // The world of a network game as the host has it: the maps opened, by
    // their names, each as it stands, and the mission's progress.
    std::vector<uint8_t> writeWorld();
    // Takes in the host's world, opening the maps it has that aren't yet.
    bool readWorld(const std::vector<uint8_t> &world);
    uint64_t _worldSentAt = 0;
    // The save or load screen opened, saving the mission's start.
    // The keyboard's settings, from the settings window or the map's Ctrl+S.
    void openKeyConfig();
    void openSaveScreen(SaveGameScreen::Mode mode);
    // A saved game begun: its maps as they were, or, a save without them,
    // its mission from its briefing.
    void loadGame(const SaveGame &save);
    // The mission as it stands, its maps and all, saved to `s` or read back
    // from it (Reluva's own saves); false if it won't read.
    bool gameState(StateIo &s);
};

} // namespace reluva::stawayteam
