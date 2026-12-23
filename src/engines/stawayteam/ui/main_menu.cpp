// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stawayteam/ui/main_menu.h"
#include "engines/stawayteam/ui/blend.h"

#include "audio/decode.h"
#include "common/log.h"
#include "common/text.h"
#include "engines/stawayteam/game/original_save.h"
#include "engines/stawayteam/ui/layout.h"
#include "engines/stawayteam/ui/movies.h"
#include "graphics/cursor.h"
#include "video/movie_player.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <iterator>

namespace reluva::stawayteam {

/** A movie or a picture of the screen, and where it goes. */
struct MainMenu::Part {
    int x = 0;
    int y = 0;
    std::vector<uint8_t> movieData; // kept to start the movie again
    std::unique_ptr<video::MoviePlayer> movie;
    image::Image picture;
};

namespace {

// How long the briefing's EXIT fades the screen out (0x474a6d: 0.5 s).
constexpr uint64_t kFadeOutMs = 500;
// The briefing's and debriefing's music queued with a tenth of a
// second's fade (0x5c3104, 0x5c2b67), the maps' Primary Song with 0.2
// (0x5c3263).
constexpr uint64_t kBriefingFadeMs = 100;
constexpr uint64_t kMapsFadeMs = 200;
const char *const kHostGone = "The host has left the network game.";
// How often at most the host of a network game sends its world (Reluva's).
constexpr uint64_t kWorldEveryMs = 100;

const char *const kPointer = "Cache/Interface/Cursors/Pointer.seq16";

// The main menu's buttons, top to bottom, as the program names them
// (0x503657): Rules.txt only places them.
constexpr std::array<const char *, 6> kMainButtons = {"&START NEW GAME", "&LOAD SAVE GAME", "PLAY &NETWORK GAME",
                                                      "S&ETTINGS",       "&CREDITS",        "&QUIT"};
constexpr size_t kStartButton = 0;
constexpr size_t kLoadButton = 1;
constexpr size_t kNetworkButton = 2;
constexpr size_t kSettingsButton = 3;
constexpr size_t kCreditsButton = 4;
constexpr size_t kQuitButton = 5;
// The program's, not Rules.txt's Menu Font (0x50359a).
const char *const kMainFont = "Placar Condensed";
const char *const kMainButtonSound = "Interface/Main Screen Button.wav"; // 0x5036b9
// Reluva's own, as the countdown runs out: the missions themselves aren't
// played over the network yet.
const char *const kQuitQuestion = "Are you sure you want to exit the game?"; // 0x640058
// The dialog's question is in this font, whatever Rules.txt's Menu Font
// says (0x4872b5).
const char *const kQuestionFont = "Placar Blue";

} // namespace

ConfirmDialog::ConfirmDialog(const Archive &data, const TextObject &rules, std::string question, int screenW,
                             int screenH, bool okOnly)
    : _background(screenPicture(data, "Confirm Dialog/Background")), _question(std::move(question)), _okOnly(okOnly),
      _x((screenW - _background.w) / 2), _y((screenH - _background.h) / 2) {
    const TextObject *def = menuDefinition(rules, "Confirm Dialog");
    int unused = 0;
    readPoint(def, "TextCenter Pos", unused, _questionY);
    (void)_questionFont.load(data, kQuestionFont);
    // OK alone in its own place, Rules.txt's OkButton, with Yes's pictures:
    // the data has none of its own (inferred).
    const std::vector<const char *> names =
        okOnly ? std::vector<const char *>{"Ok"} : std::vector<const char *>{"Yes", "No"};
    for (size_t i = 0; i < names.size(); ++i) {
        const std::string key = std::string(names[i]) + "Button";
        int x = 0;
        int y = 0;
        int textX = 0;
        int textY = 0;
        readPoint(def, key + " Pos", x, y);
        readPoint(def, key + " Text Pos", textX, textY);
        (void)_buttonFonts[i].load(data, readText(def, key + " Font"));
        Button button(data, "Confirm Dialog", okOnly ? "Yes" : names[i], x, y);
        button.setLabel(readText(def, key + " Text"), &_buttonFonts[i], textX, textY);
        button.setSound(gameSound(data, readText(def, key + " Press Sound")));
        _buttons.add(std::move(button));
    }
    _buttons.setFocus(okOnly ? 0 : 1);
    _buttons.setOrigin(_x, _y);
}

std::optional<bool> ConfirmDialog::handleEvent(const Event &ev, audio::Mixer *mixer) {
    // With Yes and No, No is the dialog's default and cancel button, and
    // has the focus to start with (0x4871dd).
    // OK alone is both (0x4871dd).
    const size_t cancel = _okOnly ? 0 : 1;
    const int chosen = isEnter(ev)    ? _buttons.pressFocused(cancel, mixer)
                       : isEscape(ev) ? _buttons.press(cancel, mixer)
                                      : _buttons.handleEvent(ev, mixer);
    if (chosen < 0)
        return std::nullopt;
    return chosen == 0 && !_okOnly;
}

void ConfirmDialog::draw(Surface &screen) const {
    // The question across the middle of the dialog, inside its frame (0x487304).
    blit16(screen, _background, _x, _y);
    if (_questionFont.loaded())
        _questionFont.drawWrapped(screen, _x + _background.w / 2, _y + _questionY, _background.w - 128, _question,
                                  Font::Align::kCenter, 2);
    _buttons.draw(screen);
}

MainMenu::MainMenu(System &sys, Surface &screen, const Archive &data, const std::filesystem::path &install,
                   const TextObject &rules, GameOptions &options, audio::Mixer *mixer, int firstMission,
                   std::filesystem::path saves, std::filesystem::path originalSaves)
    : _sys(sys), _screen(screen), _data(data), _install(install), _rules(rules), _options(options), _mixer(mixer),
      _loading(data), _music(data, mixer), _firstMission(firstMission), _saves(std::move(saves)),
      _originalSaves(std::move(originalSaves)) {
    (void)_pointer.loadFile(data, kPointer);
    const TextObject *menu = menuDefinition(rules, "Main Menu");
    const TextObject *nernies = menu ? menu->object("Nernie") : nullptr;
    for (const TextField *item : nernies ? nernies->items() : std::vector<const TextField *>{}) {
        if (!item->object)
            continue;
        const TextObject &nernie = *item->object;
        auto part = std::make_unique<Part>();
        readPoint(&nernie, "Position", part->x, part->y);
        const std::string at = " at " + std::to_string(part->x) + "," + std::to_string(part->y);
        if (nernie.className == "CMovieNernie") {
            // "Main Screen Background.bik": a movie of the install's
            std::string name = readText(&nernie, "Movie to Play");
            if (name.size() > 4 && name.ends_with(".bik"))
                name.resize(name.size() - 4);
            const auto file = movieFile(install, name);
            if (!file) {
                _contents.push_back("movie " + name + " missing");
                continue;
            }
            std::ifstream in(*file, std::ios::binary);
            part->movieData.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            _contents.push_back("movie " + name + at);
        } else if (nernie.className == "CImageNernie") {
            // "Main Menu/Reflexive Logo": a picture of DATA.dat's screens
            const std::string image = readText(&nernie, "Image");
            part->picture = screenPicture(data, image);
            if (!part->picture.w) {
                _contents.push_back("picture " + image + " missing");
                continue;
            }
            _contents.push_back("picture " + image + at);
        } else {
            _contents.push_back(nernie.className + ", not shown yet");
            continue;
        }
        _parts.push_back(std::move(part));
    }

    // The buttons, the first at Menu Pos, each the next under the one
    // before, Button Spacing between them (0x503d40).
    if (Error err = _font.load(data, kMainFont))
        _contents.push_back(std::string("font ") + kMainFont + " missing");
    int x = 0;
    int y = 0;
    int textX = 0;
    int textY = 0;
    readPoint(menu, "Menu Pos", x, y);
    readPoint(menu, "ButtonText Pos", textX, textY);
    const int spacing = menu ? int(menu->integer("Button Spacing").value_or(0)) : 0;
    const auto sound = gameSound(data, kMainButtonSound);
    for (const char *label : kMainButtons) {
        Button button(data, "Main Menu", "Main Button", x, y);
        button.setLabel(label, &_font, textX, textY);
        button.setSound(sound);
        _contents.push_back("button " + button.label() + " at " + std::to_string(x) + "," + std::to_string(y));
        y += button.height() + spacing;
        _buttons.add(std::move(button));
    }
    // Its buttons fade at 4 a second (0x50377e); the first has the focus.
    _buttons.setFadeRate(4.0f);
    _buttons.setFocus(kStartButton);

    // The startup song, from Music/.
    const std::string song = readText(&rules, "Startup Song");
    if (!song.empty() && data.has("Music/" + song))
        _contents.push_back("song " + song);
}

MainMenu::~MainMenu() = default;

bool MainMenu::run() {
    // The startup song as the game starts (0x4f629b); as it ends, the
    // first mission's Random Songs, the program's current mission being
    // its table's first till one's begun (0x5b72c0, 0 at 0x5b512e): the
    // first `MDS` its search of Levels finds (0x507847), Mission 01's.
    Mission first;
    if (!loadMission(_data, 1, first))
        _music.setRandomSongs(first.randomSongs);
    // Continue Game's save in place of the startup song: its map's own.
    if (_continue) {
        loadGame(*_continue);
        _continue.reset();
    } else {
        _music.play(readText(&_rules, "Startup Song"));
    }
    const auto stopSong = [&] { _music.stop(); };
    _sys.setMouseCursorVisible(true);
    // The joystick's stick and hat as its buttons past its 24 own, after
    // what moved them (0x4e11b0).
    std::deque<Event> pending;
    const auto next = [&](Event &ev) {
        if (pending.empty()) {
            for (const Event &e : _joystick.update(_sys.getMillis()))
                pending.push_back(e);
        }
        if (!pending.empty()) {
            ev = pending.front();
            pending.pop_front();
            return true;
        }
        if (!_sys.pollEvent(ev))
            return false;
        if (mapInFront())
            _launcherBindings.event(ev);
        for (const Event &e : _joystick.handle(ev, _sys.getMillis()))
            pending.push_back(e);
        return true;
    };
    // No pausing while a network game's live, the other copy waiting on
    // this one: neither as the focus is lost nor by Pause/Break.
    struct PauseAllowed {
        System &sys;
        ~PauseAllowed() { sys.setFocusPauseAllowed(true); }
    } pauseAllowed{_sys};
    for (;;) {
        _sys.setFocusPauseAllowed(!_net && !_netLobby && !_chooseNetGame);
        syncTextInput();
        Event ev;
        while (next(ev)) {
            if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                stopSong();
                return false;
            }
            // Lost the focus, or paused: what's let go meanwhile isn't told.
            if (ev.type == EventType::kFocusLost)
                for (auto &[name, map] : _maps)
                    map->letGo();
            // Nothing's answered while the screen fades out.
            if (_fadeOutStart)
                continue;
            if (_notice) {
                if (_notice->handleEvent(ev, _mixer))
                    _notice.reset();
                continue;
            }
            if (_dialog) {
                const std::optional<bool> answer = _dialog->handleEvent(ev, _mixer);
                if (answer && *answer) {
                    stopSong();
                    return true;
                }
                if (answer)
                    _dialog.reset();
                continue;
            }
            if (_saveScreen) {
                const SaveGameScreen::Choice choice = _saveScreen->handleEvent(ev, _mixer);
                if (choice == SaveGameScreen::Choice::kLoad) {
                    const SaveGame save = _saveScreen->chosen();
                    _saveScreen.reset();
                    loadGame(save);
                } else if (choice != SaveGameScreen::Choice::kNone) {
                    if (choice == SaveGameScreen::Choice::kSaved)
                        writeOriginal(_saveScreen->chosen());
                    _saveScreen.reset();
                }
                continue;
            }
            if (_netLobby) {
                if (_netLobby->handleEvent(ev, _mixer) == NetLobbyScreen::Choice::kExit) {
                    _netLobby.reset();
                }
                continue;
            }
            if (_chooseNetGame) {
                const ChooseNetGameScreen::Choice choice = _chooseNetGame->handleEvent(ev, _mixer, _sys.getMillis());
                if (choice == ChooseNetGameScreen::Choice::kCancel) {
                    _options.netPlayerName = _chooseNetGame->name();
                    _options.save();
                    _chooseNetGame.reset();
                }
                continue;
            }
            if (_difficultyWindow) {
                if (const auto closed = _difficultyWindow->handleEvent(ev, _mixer)) {
                    _difficultyWindow.reset();
                    if (*closed) {
                        _difficulty = **closed;
                        // The settings' window keeps the level; the main
                        // menu's starts the game with it.
                        if (!_settings)
                            startGame();
                    }
                }
                continue;
            }
            if (_keyConfig) {
                if (_keyConfig->handleEvent(ev, _mixer, _sys.getMillis()))
                    _keyConfig.reset();
                continue;
            }
            if (_soundOptions) {
                if (_soundOptions->handleEvent(ev, _mixer))
                    _soundOptions.reset();
                continue;
            }
            if (_settings) {
                const SettingsWindow::Choice choice = _settings->handleEvent(ev, _mixer);
                if (choice == SettingsWindow::Choice::kContinue)
                    _settings.reset();
                else if (choice == SettingsWindow::Choice::kKeyboard) {
                    openKeyConfig();
                } else if (choice == SettingsWindow::Choice::kSound)
                    _soundOptions = std::make_unique<SoundOptionsWindow>(_data, _options, _screen.w, _screen.h);
                else if (choice == SettingsWindow::Choice::kDifficulty)
                    _difficultyWindow =
                        std::make_unique<DifficultyWindow>(_data, _screen.w, _screen.h, _difficulty, true);
                continue;
            }
            if (_mapScreen) {
                const MapScreen::Choice choice = _mapScreen->handleEvent(ev, _mixer, _sys.getMillis());
                moveOfficers();
                if (choice == MapScreen::Choice::kRestart) {
                    restartMission();
                } else if (choice == MapScreen::Choice::kBeginAgain) {
                    // The escape menu's RESTART MISSION begins the mission
                    // again as it began, its briefing and its start save
                    // too (0x5bb085, 0x5b9d60: state 11, 0x5c2e74); the End
                    // Game Menu's goes back to its maps (0x5c3320).
                    endMaps();
                    _campaign = _missionStart;
                    beginMission(_mission.number);
                } else if (choice == MapScreen::Choice::kSaveGame) {
                    openSaveScreen(SaveGameScreen::Mode::kSave);
                } else if (choice == MapScreen::Choice::kLoadGame) {
                    openSaveScreen(SaveGameScreen::Mode::kLoad);
                } else if (choice == MapScreen::Choice::kConfigure) {
                    // The escape menu's CONFIGURE: the settings over the map.
                    _settings = std::make_unique<SettingsWindow>(_data, _options, _screen.w, _screen.h);
                } else if (choice == MapScreen::Choice::kKeyboard) {
                    // The map's Ctrl+S: the keyboard's window over it, the
                    // game held till it closes (0x5c8980, 0x5b9de1).
                    openKeyConfig();
                } else if (choice == MapScreen::Choice::kContinue) {
                    // Its debriefing, if it has one, then the mission the
                    // triggers named next ("Mission 02/Mission 02") from its
                    // briefing; without one, the main menu, where the program would take
                    // the first of its loaded objects (0x5b7180).
                    // Its score (0x50ca70) and time; the items the maps found,
                    // and those the score's now reached, for the next briefing.
                    const MissionProgress &progress = *_mapScreen->progress();
                    _campaign.score += missionScore(progress.mission, progress.objectives);
                    _campaign.time += progress.time;
                    for (const std::string &item : progress.discover)
                        _campaign.toDescribe.push_back(item);
                    for (const std::string &item : foundByScore(loadItems(_data), _campaign))
                        _campaign.toDescribe.push_back(item);
                    _campaign.banterUsed = progress.banterUsed;
                    _campaign.headColour = _mapScreen->headColours();
                    // Its Temp Items no longer found, even one found before
                    // (0x5c2b22).
                    for (const std::string &name : _mission.tempItems)
                        std::erase(_campaign.discovered, name);
                    _campaign.team.clear();
                    for (const int officer : _mapScreen->barOrder())
                        _campaign.team.push_back(_mapScreen->team()[_mapScreen->officers()[size_t(officer)].member].id);
                    _nextMission = 0;
                    const std::string name = _mapScreen->nextMission();
                    if (std::sscanf(name.c_str(), "Mission %d", &_nextMission) != 1)
                        _nextMission = 0;
                    // Its Debriefing Music queued as the maps end (0x5c2b6e).
                    if (!_mission.debriefingMusic.empty())
                        _music.queue(_mission.debriefingMusic, kBriefingFadeMs, _sys.getMillis());
                    if (_mission.showDebriefing)
                        _debriefing = std::make_unique<DebriefingScreen>(_data, _rules, _mission, _options, _mixer,
                                                                         _mapScreen->objectiveLines(),
                                                                         _mapScreen->missionTime(), _sys.getMillis());
                    endMaps();
                    if (!_debriefing && !finishGame() && _nextMission > 0)
                        nextMission(_nextMission);
                } else if (choice != MapScreen::Choice::kNone) {
                    endMaps();
                }
                continue;
            }
            if (_debriefing) {
                (void)_debriefing->handleEvent(ev, _sys.getMillis());
                continue;
            }
            if (_briefing) {
                const BriefingScreen::Choice choice = _briefing->handleEvent(ev, _sys.getMillis());
                if (choice == BriefingScreen::Choice::kExit) {
                    // Yes to EXIT fades the screen out over half a second,
                    // then the main menu (0x474a6d).
                    _fadeOutStart = _sys.getMillis();
                } else if (choice == BriefingScreen::Choice::kEndBriefing) {
                    _briefing.reset();
                    // On to the team selection; without one, the mission.
                    // The other player of a network game waits for the
                    // host's go-ahead without one.
                    if (!_teamSelection && _mission.showTeamSelection) {
                        showTeamSelection();
                    } else if (!_teamSelection && (!_net || _net->isHost())) {
                        netStart(startingTeam());
                        startMission(startingTeam());
                    } else if (!_teamSelection) {
                        _netWaiting = true;
                    }
                }
                continue;
            }
            if (_teamSelection) {
                const TeamSelectionScreen::Choice choice = _teamSelection->handleEvent(ev, _mixer, _sys.getMillis());
                if (choice == TeamSelectionScreen::Choice::kBriefing) {
                    _briefing = std::make_unique<BriefingScreen>(_data, _install, _rules, _mission, _options, _mixer,
                                                                 _sys.getMillis());
                } else if (choice == TeamSelectionScreen::Choice::kStartMission) {
                    std::vector<TeamMember> team = _teamSelection->chosenTeam();
                    _teamSelection.reset();
                    netStart(team);
                    startMission(std::move(team));
                } else if (choice != TeamSelectionScreen::Choice::kNone) {
                    _teamSelection.reset();
                }
                continue;
            }
            if (_credits) {
                if (_credits->handleEvent(ev, _mixer))
                    _credits.reset();
                continue;
            }
            // START NEW GAME is the menu's default button, QUIT its cancel
            // button (0x503911).
            const int chosen = isEnter(ev)    ? _buttons.pressFocused(kStartButton, _mixer)
                               : isEscape(ev) ? _buttons.press(kQuitButton, _mixer)
                                              : _buttons.handleEvent(ev, _mixer);
            if (chosen == int(kQuitButton))
                _dialog = std::make_unique<ConfirmDialog>(_data, _rules, kQuitQuestion, _screen.w, _screen.h);
            else if (chosen == int(kLoadButton) && !_saves.empty())
                openSaveScreen(SaveGameScreen::Mode::kLoad);
            else if (chosen == int(kNetworkButton))
                openNetGame();
            else if (chosen == int(kStartButton))
                _difficultyWindow = std::make_unique<DifficultyWindow>(_data, _screen.w, _screen.h, _difficulty);
            else if (chosen == int(kSettingsButton))
                _settings = std::make_unique<SettingsWindow>(_data, _options, _screen.w, _screen.h);
            else if (chosen == int(kCreditsButton))
                _credits = std::make_unique<CreditsWindow>(_data, _rules, _screen.w, _screen.h, _sys.getMillis());
        }
        // The actions Game Controls has, on the map only; what's held as
        // something comes over it is let go.
        if (mapInFront())
            _launcherBindings.sample(_sys);
        else
            _launcherBindings.clear();
        for (const auto &[action, down] : _launcherBindings.changes())
            if (_mapScreen)
                _mapScreen->handleAction(action, down, _launcherBindings.mods());
        // The debriefing left once its panels have faded out.
        if (_debriefing && _debriefing->left()) {
            _debriefing.reset();
            if (!finishGame() && _nextMission > 0)
                nextMission(_nextMission);
        }
        if (_fadeOutStart && _sys.getMillis() - *_fadeOutStart >= kFadeOutMs) {
            _fadeOutStart.reset();
            _briefing.reset();
            _teamSelection.reset();
        }
        _music.update(_sys.getMillis());
        updateNetScreens(_sys.getMillis());
        updateNetGame(_sys.getMillis());
        draw();
        brighten();
        // The map's own pointer over it, else Interface/Cursors' Pointer
        // (0x4f566a).
        const bool windows = _settings || _soundOptions || _keyConfig || _difficultyWindow;
        showCursor(_mapScreen && !windows ? _mapScreen->cursor(_sys.getMillis()) : _pointer.at(_sys.getMillis()));
        _sys.updateScreen(_screen);
        _sys.delayMillis(10);
    }
}

void MainMenu::showCursor(const Animation::Picture *p) {
    if (p == _cursorShown)
        return;
    _cursorShown = p;
    if (!p || !p->image.w) {
        _sys.setMouseCursor(nullptr);
        return;
    }
    // Its origin's the mouse's place; the picture's widened to take it in
    // when it's outside (the edges' arrows are drawn off it).
    const int x0 = std::min(0, p->originX);
    const int y0 = std::min(0, p->originY);
    const int x1 = std::max(p->image.w, p->originX + 1);
    const int y1 = std::max(p->image.h, p->originY + 1);
    Cursor c;
    c.w = x1 - x0;
    c.h = y1 - y0;
    c.hotX = p->originX - x0;
    c.hotY = p->originY - y0;
    c.rgba.assign(size_t(c.w) * size_t(c.h) * 4, 0);
    for (int y = 0; y < p->image.h; ++y)
        std::memcpy(c.pixel(-x0, y - y0), p->image.pixel(0, y), size_t(p->image.w) * 4);
    _sys.setMouseCursor(&c);
}

void MainMenu::openKeyConfig() {
    _keyConfig = std::make_unique<KeyConfigScreen>(_data, _rules, _options);
    _keyConfig->labels = [this](int code) { return _sys.keyLabel(keyPlace(code)); };
    _keyConfig->systemNames = [this](int code) { return _sys.scanCodeName(code); };
}

void MainMenu::openSaveScreen(SaveGameScreen::Mode mode) {
    // What's saved is the mission as it stands, its maps and all, and a
    // picture of the one shown; and the mission as it began, its score
    // and time.
    SaveGame save;
    char name[160];
    std::snprintf(name, sizeof name, "Mission %02d: %s", _mission.number, _mission.name.c_str());
    save.name = name;
    save.missionName = _mission.name;
    save.campaign = _missionStart;
    if (_mapScreen)
        save.missionTime = _mapScreen->missionTime();
    if (_mapScreen && mode == SaveGameScreen::Mode::kSave) {
        StateIo state;
        if (gameState(state)) {
            if (state.missed())
                log::warning("Saving: %zu of the game's pointers are into nothing kept", state.missed());
            save.state = state.data();
            save.picture = _mapScreen->viewPicture();
        }
    }
    _saveScreen = std::make_unique<SaveGameScreen>(_data, _rules, mode, _saves, std::move(save));
    // The game's own saves, in Save Game in its folder (0x640008; "Save
    // Games" is only the list's name, 0x501a49), to load too.
    // The original's own saves, from the install, and Reluva's copies for it.
    std::vector<std::filesystem::path> originals;
    if (!_install.empty())
        originals.push_back(_install / "Save Game");
    if (!_originalSaves.empty())
        originals.push_back(_originalSaves);
    if (mode == SaveGameScreen::Mode::kLoad)
        _saveScreen->addOriginals(std::move(originals));
}

void MainMenu::loadGame(const SaveGame &save) {
    endMaps();
    _briefing.reset();
    _teamSelection.reset();
    _debriefing.reset();
    if (!save.original.empty()) {
        loadOriginal(save);
        return;
    }
    _campaign = save.campaign;
    _difficulty = save.campaign.difficulty == int(Difficulty::kEasy) ? Difficulty::kEasy : Difficulty::kNormal;
    if (!save.state.empty()) {
        StateIo state(save.state, [this](const std::string &name) -> const TextObject * {
            if (name == "rules")
                return &_rules;
            if (name == "mission")
                return _maps.empty() ? nullptr : _maps.begin()->second->progress()->mission.manager.get();
            const size_t bar = name.find('|');
            const auto it = bar == std::string::npos ? _maps.end() : _maps.find(name.substr(0, bar));
            return it == _maps.end() ? nullptr : it->second->stateRoot(name.substr(bar + 1));
        });
        if (gameState(state))
            return;
        log::warning("%s won't read; its mission starts again", save.name.c_str());
        endMaps();
        _campaign = save.campaign;
    }
    beginMission(_campaign.mission, true);
}

void MainMenu::loadOriginal(const SaveGame &save) {
    OriginalGame game;
    if (Error err = readOriginalGame(save.original, game)) {
        log::warning("%s", err.message.c_str());
        return;
    }
    _campaign = originalCampaign(game, save, itemOrder(_data));
    if (Error err = loadMission(_data, _campaign.mission, _mission)) {
        log::warning("%s: mission %d: %s", save.name.c_str(), _campaign.mission, err.message.c_str());
        return;
    }
    _missionStart = _campaign;
    std::vector<TeamMember> roster;
    (void)loadRoster(_data, roster);
    _missionTeam = originalTeam(game, roster);
    // Each map as it stood, by its Partial File Name ("Mission 03/03
    // Outpost"), without its spawn actions or camera scripts again.
    MapScreen *shown = nullptr;
    const double clock = game.data->number("Simulation Time").value_or(0.0);
    const std::vector<std::string> chosen = originalChosen(game);
    for (size_t i = 0; i < game.maps.size(); ++i) {
        const std::string *name = game.maps[i]->value("Partial File Name");
        MapScreen *map = name && !name->empty() ? openMap(*name, true, game.maps[i]) : nullptr;
        if (!map)
            continue;
        map->skipFirstLoad();
        map->restoreTeam();
        map->restoreUnderway(clock, chosen);
        if (int(i) == game.shownMap || !shown)
            shown = map;
    }
    if (!shown) {
        log::warning("%s: none of its maps opened; its mission starts again", save.name.c_str());
        beginMission(_campaign.mission, true);
        return;
    }
    // The objectives as they stood, the mission's time, and what's found.
    const TextObject *objectives = game.data->object("Current Objectives");
    shown->setObjectives(readMissionObjectives(objectives ? std::shared_ptr<const TextObject>(game.data, objectives)
                                                          : _mission.objectives));
    shown->setDiscovered(_campaign.discovered);
    shown->setBanterUsed(_campaign.banterUsed);
    shown->progress()->time = float(game.data->number("Mission Time").value_or(save.missionTime));
    showMap(shown);
    if (!_mission.primarySong.empty())
        _music.queue(_mission.primarySong, kMapsFadeMs, _sys.getMillis());
}

void MainMenu::writeOriginal(const SaveGame &save) {
    if (_originalSaves.empty() || !_mapScreen || _maps.empty())
        return;
    char mission[64];
    std::snprintf(mission, sizeof mission, "Mission %02d/Mission %02d", _mission.number, _mission.number);
    const double clock = double(_campaign.time) + double(_mapScreen->missionTime());

    // Each map the mission's opened, the IDs of the save's own objects
    // set first for the team's parts to name.
    ObjectIds ids;
    for (const auto &[name, map] : _maps)
        if (map->map().object)
            ids.avoid(*map->map().object);
    OriginalSaveOut out;
    out.holderId = ids.next();
    out.playersId = ids.next();
    OriginalGameState state;
    state.dataId = ids.next();
    for (const auto &[name, map] : _maps) {
        std::unique_ptr<TextObject> layer = map->originalLayer(ids, clock, out.playersId, state.dataId, state.on,
                                                               map.get() == _mapScreen ? &state.rings : nullptr);
        if (!layer)
            continue;
        if (map.get() == _mapScreen)
            out.shownMap = int(out.maps.size());
        out.maps.push_back(std::move(layer));
    }
    // The team's lists hold those on it: not one taken off it, left on a
    // map in their own part (Mission 13's hostages).
    const auto offTeam = [&](const std::string &id) {
        for (const auto &[name, map] : _maps)
            for (const MapScreen::Officer &o : map->officers())
                if (o.standIn >= 0 && map->team()[o.member].id == id)
                    return true;
        return false;
    };
    for (const TeamMember &m : _missionTeam) {
        if (offTeam(m.id))
            continue;
        state.team.push_back(m.id);
        if (const auto it = state.on.find(m.id); it != state.on.end())
            out.players.push_back(it->second);
    }
    // Those chosen, the one shown first: the program's reader shows the
    // first (inferred).
    const std::vector<MapScreen::Officer> &officers = _mapScreen->officers();
    const int shown = _mapScreen->selected();
    if (shown >= 0 && size_t(shown) < officers.size() && officers[size_t(shown)].chosen)
        state.chosen.push_back(_mapScreen->team()[officers[size_t(shown)].member].id);
    for (size_t i = 0; i < officers.size(); ++i)
        if (officers[i].chosen && int(i) != shown)
            state.chosen.push_back(_mapScreen->team()[officers[i].member].id);

    // The roster as its files have it, every item each lists, the team's
    // too: so in the program's save, what they carry is on their parts.
    (void)loadRoster(_data, state.roster);
    const std::map<std::string, ItemDefinition> items = loadItems(_data);
    state.campaign = _campaign;
    state.campaign.banterUsed = _mapScreen->progress()->banterUsed;
    state.mission = mission;
    state.nextMission = _mapScreen->progress()->nextMission;
    state.missionTime = _mapScreen->missionTime();
    state.clock = clock;
    state.objectiveManager = _mapScreen->progress()->mission.manager.get();
    state.objectives = _mapScreen->progress()->objectives;
    for (const std::string &item : itemOrder(_data)) {
        const auto it = items.find(item);
        state.discovered.push_back((it != items.end() && it->second.startsDiscovered) ||
                                   std::find(_campaign.discovered.begin(), _campaign.discovered.end(), item) !=
                                       _campaign.discovered.end());
    }
    out.data = originalGameData(state, ids);
    out.description = save.name;
    out.mission = mission;
    out.missionName = _mission.name;
    out.missionTime = state.missionTime;
    out.clock = clock;
    out.picture = save.picture;
    const std::filesystem::path dsc = freeOriginalSavePath(_originalSaves);
    if (Error err = writeOriginalGame(dsc, out))
        log::warning("Saving for the original program: %s", err.message.c_str());
}

namespace {

// The version of what gameState writes.
constexpr int kStateVersion = 11;

void stateOf(StateIo &s, Campaign &c) {
    s.io(c.mission);
    s.io(c.score);
    s.io(c.time);
    s.io(c.difficulty);
    s.io(c.discovered);
    s.io(c.toDescribe);
    s.io(c.team);
    s.io(c.banterUsed);
}

} // namespace

bool MainMenu::gameState(StateIo &s) {
    if (!s.reading()) {
        s.addRoot("rules", &_rules);
        if (!_maps.empty())
            s.addRoot("mission", _maps.begin()->second->progress()->mission.manager.get());
        for (auto &[key, map] : _maps)
            map->stateRoots(key + "|", s);
    }
    int version = kStateVersion;
    s.io(version);
    int mission = _mission.number;
    s.io(mission);
    if (s.reading() && (s.failed() || version != kStateVersion || loadMission(_data, mission, _mission)))
        return false;
    stateOf(s, _campaign);
    stateOf(s, _missionStart);
    s.io(_difficulty);
    s.list(_missionTeam, [&](TeamMember &m) { stateOf(s, m); });
    // The maps opened, by their names, and the one shown.
    std::vector<std::string> names;
    std::string shown;
    for (auto &[key, map] : _maps) {
        names.push_back(key);
        if (map.get() == _mapScreen)
            shown = key;
    }
    s.io(names);
    s.io(shown);
    if (s.reading()) {
        endMaps();
        for (const std::string &name : names)
            if (s.failed() || !openMap(name, true))
                return false;
        if (_maps.empty() || !_maps.count(shown))
            return false;
        _maps.begin()->second->setObjectives(readMissionObjectives(_mission.objectives));
    }
    if (s.reading() && !_mission.primarySong.empty())
        _music.queue(_mission.primarySong, kMapsFadeMs, _sys.getMillis());
    for (auto &[key, map] : _maps)
        map->state(s);
    if (!_maps.empty())
        stateOf(s, *_maps.begin()->second->progress());
    if (!s.reading())
        return true;
    if (s.failed())
        return false;
    showMap(_maps[shown].get());
    return true;
}

bool MainMenu::finishGame() {
    // After a mission that's End Game After Mission (the 18th), the
    // EndGame movie, then the main menu (0x5c2cd5).
    if (!_mission.endGameAfterMission)
        return false;
    if (const auto file = movieFile(_install, "EndGame"))
        (void)playMovie(_sys, _screen, _mixer, *file);
    return true;
}

void MainMenu::startGame() {
    // A new game: no score, nothing found but what starts so; begun at a
    // later mission, the score's 100 for each before it (0x5c3070), and
    // the items that's reached are found as its mission starts (0x5c319d,
    // 0x5b8fe0), described in its briefing as any found (inferred).
    _campaign = Campaign{};
    _campaign.score = 100 * (_firstMission - 1);
    _campaign.difficulty = int(_difficulty);
    _campaign.toDescribe = foundByScore(loadItems(_data), _campaign);
    beginMission(_firstMission);
}

void MainMenu::beginMission(int number, bool loaded) {
    if (Error err = loadMission(_data, number, _mission)) {
        log::warning("Mission %d: %s", number, err.message.c_str());
        return;
    }
    _campaign.mission = number;
    _missionStart = _campaign;
    // Saved as it begins, as the program does (0x5c3057), so it can be
    // loaded to start again; not as a save's loaded, nor in a network game
    // (0x5c7ee5, 0x515f8e: states 9 and 8, 0x5c2f3d).
    if (!_saves.empty() && !loaded && !_net)
        if (Error err = writeStartSave(_saves, number, _mission.name, _missionStart))
            log::warning("The mission's start won't save: %s", err.message.c_str());
    // After its lines, the briefing describes the items found since the
    // last, each by who found it (0x474639), and they're then had
    // (0x474b2d; inferred: here as the mission begins).
    const std::map<std::string, ItemDefinition> items = loadItems(_data);
    for (const std::string &name : _campaign.toDescribe) {
        const auto it = items.find(name);
        if (it == items.end() || it->second.discoveryText.empty() || it->second.discoveryText == "!None")
            continue;
        _mission.briefing.push_back({"Discovery Items", it->second.discoveryText, it->second.whoDiscovers, -1});
    }
    for (const std::string &name : _campaign.toDescribe)
        if (std::find(_campaign.discovered.begin(), _campaign.discovered.end(), name) == _campaign.discovered.end())
            _campaign.discovered.push_back(name);
    _campaign.toDescribe.clear();
    // Its Temp Items are found before its team's chosen (0x5c31dd), and
    // lost as it's won (below): the officers who carry them have them
    // for it alone.
    for (const std::string &name : _mission.tempItems)
        if (std::find(_campaign.discovered.begin(), _campaign.discovered.end(), name) == _campaign.discovered.end())
            _campaign.discovered.push_back(name);
    // The mission's Briefing Music is queued as it begins, with or without
    // a briefing to show (0x5c3104); its Random Songs follow what ends.
    _music.setRandomSongs(_mission.randomSongs);
    if (!_mission.briefingMusic.empty())
        _music.queue(_mission.briefingMusic, kBriefingFadeMs, _sys.getMillis());
    if (_mission.showBriefing)
        _briefing =
            std::make_unique<BriefingScreen>(_data, _install, _rules, _mission, _options, _mixer, _sys.getMillis());
    else if (_mission.showTeamSelection)
        showTeamSelection();
    else
        startMission(startingTeam());
}

std::vector<TeamMember> MainMenu::startingTeam() const {
    // Without a team selection, the last mission's team as it ended, in its
    // bar's order: Mission 07's is 06's, 13's has 12's Wes Pulaski, whom
    // neither names (their footage). Who the mission says starts if it
    // overrides that, or there's none (inferred).
    std::vector<TeamMember> roster;
    std::vector<TeamMember> team;
    if (loadRoster(_data, roster))
        return team;
    resolveInventories(roster, loadItems(_data), _campaign.discovered);
    const std::vector<std::string> &ids =
        _mission.overrideTeam || _campaign.team.empty() ? _mission.whoShouldStart : _campaign.team;
    for (const std::string &id : ids)
        for (const TeamMember &m : roster)
            if (m.id == id && int(team.size()) < _mission.maxMembers)
                team.push_back(m);
    return team;
}

void MainMenu::startMission(std::vector<TeamMember> team) {
    _missionTeam = std::move(team);
    endMaps();
    char folder[32];
    std::snprintf(folder, sizeof folder, "Mission %02d", _mission.number);
    _mapScreen = openMap(std::string(folder) + "/" + _mission.mapName, false);
    openLinkedMaps(_mapScreen);
    if (_mapScreen) {
        _mapScreen->setObjectives(readMissionObjectives(_mission.objectives));
        _mapScreen->setDiscovered(_campaign.discovered);
        _mapScreen->setBanterUsed(_campaign.banterUsed);
        _mapScreen->setHeadColours(_campaign.headColour);
    }
    // As the maps start, the mission's Primary Song is queued (0x5c3258).
    if (!_mission.primarySong.empty())
        _music.queue(_mission.primarySong, kMapsFadeMs, _sys.getMillis());
}

void MainMenu::syncTextInput() {
    // A save's name and the network screens' names and talk are typed; the
    // map's number keys go by the characters typed too (0x5c8800).
    const bool want = (_saveScreen && _saveScreen->wantsText()) || _chooseNetGame || _netLobby || _mapScreen;
    if (want != _textInput) {
        _textInput = want;
        _sys.setTextInput(want);
    }
}

bool MainMenu::mapInFront() const {
    return _mapScreen && !_fadeOutStart && !_notice && !_dialog && !_saveScreen && !_netLobby && !_chooseNetGame &&
           !_difficultyWindow && !_keyConfig && !_soundOptions && !_settings;
}

void MainMenu::endMaps() {
    _mapScreen = nullptr;
    _maps.clear();
}

std::string MainMenu::mapFile(const std::string &name) {
    // A mission's maps by their names, as its actions give them ("Mission
    // 02/02 Security deck.zax"), whatever their case.
    // One named without its .zax (Mission 09's) is that (inferred).
    return name.ends_with(".zax") || name.ends_with(".ZAX") ? name : name + ".zax";
}

MapScreen *MainMenu::openedMap(const std::string &name) const {
    const auto it = _maps.find(normalizeArchiveName(mapFile(name)));
    return it != _maps.end() ? it->second.get() : nullptr;
}

MapScreen *MainMenu::openMap(const std::string &name, bool arriving, std::shared_ptr<const TextObject> saved) {
    const std::string file = mapFile(name);
    const std::string key = normalizeArchiveName(file);
    if (MapScreen *opened = openedMap(name))
        return opened;
    const std::string base = "Levels/" + file;
    showLoading();
    GameMap map;
    if (saved) {
        readMap(std::move(saved), map);
    } else if (Error err = loadMap(_data, base, map)) {
        log::warning("Mission %d's map %s: %s", _mission.number, file.c_str(), err.message.c_str());
        return nullptr;
    }
    // Its waypoints, the map's name with .way (formats/binary-object.md).
    WayPoints wayPoints;
    const size_t dot = base.rfind('.');
    if (Error err = loadWayPoints(_data, base.substr(0, dot) + ".way", wayPoints))
        log::warning("Mission %d's waypoints: %s", _mission.number, err.message.c_str());
    auto screen = std::make_unique<MapScreen>(_data, _rules, std::move(map), _options, _sys.getMillis(), _missionTeam,
                                              std::move(wayPoints), _mixer, arriving);
    screen->setDifficulty(int(_difficulty));
    screen->setMapOpen([this](const std::string &other) { return openedMap(other) != nullptr; });
    // A network game's two players, this copy's one of them. The host runs
    // the mission; the other's commands go to it, and are carried out here
    // too till the host's world comes over them.
    if (_net) {
        screen->setPlayers(netplay::kPlayers, _net->me());
        if (!_net->isHost()) {
            screen->setFollowing(true);
            MapScreen *self = screen.get();
            screen->setCommandSink([this, self, key](const Command &c) {
                if (_net)
                    _net->sendCommand(key, c);
                (void)self->apply(c);
            });
        }
    }
    // The mission's progress is the same on all its maps; only the one shown
    // counts its time, else each map opened beside it, as Mission 18's
    // temple is, would count it again.
    if (!_maps.empty()) {
        screen->shareProgress(_maps.begin()->second->progress());
        screen->setActive(false);
    }
    MapScreen *opened = screen.get();
    _maps.emplace(key, std::move(screen));
    return opened;
}

void MainMenu::openLinkedMaps(MapScreen *map) {
    // A map loads every map its relocate actions name, and each of those
    // its own (0x573e70), so another map's actions can reach them before
    // anyone goes there.
    if (!map || !map->map().object)
        return;
    for (const std::string &name : linkedMaps(*map->map().object))
        if (!openedMap(name))
            openLinkedMaps(openMap(name, true));
}

void MainMenu::showMap(MapScreen *map) {
    if (!map)
        return;
    _mapScreen = map;
    for (auto &[name, each] : _maps)
        each->setActive(each.get() == map);
}

LoadingScreen::LoadingScreen(const Archive &data) : _picture(cachePicture(data, "Interface/Loading")) {
    (void)_font.load(data, kMainFont);
    (void)_spinner.loadFile(data, "Cache/Sequences/Interface/Loading Spinner.seq16");
}

void LoadingScreen::draw(Surface &screen, uint64_t now) const {
    // The picture with LOADING on it, ending at x 500 with its bottom at
    // y 363 (0x5c5700), then the spinner's frame at (515, 335) by the time
    // (0x4f7740).
    clearScreen(screen);
    blit16(screen, _picture, 0, 0);
    _font.drawWrapped(screen, 500, 363 - _font.height(), 0, "LOADING", Font::Align::kRight);
    blitBy(screen, _spinner.at(now), 515, 335);
}

void MainMenu::showLoading() {
    // Shown at once, the loading holding the game till it's done (0x4f7860).
    if (!_loading.loaded())
        return;
    _loading.draw(_screen, _sys.getMillis());
    _sys.updateScreen(_screen);
}

std::vector<uint8_t> MainMenu::writeWorld() {
    StateIo s;
    s.addRoot("rules", &_rules);
    if (!_maps.empty())
        s.addRoot("mission", _maps.begin()->second->progress()->mission.manager.get());
    for (auto &[key, map] : _maps)
        map->stateRoots(key + "|", s);
    std::vector<std::string> names;
    for (auto &[key, map] : _maps)
        names.push_back(key);
    s.io(names);
    for (auto &[key, map] : _maps)
        map->state(s);
    if (!_maps.empty())
        stateOf(s, *_maps.begin()->second->progress());
    return s.data();
}

bool MainMenu::readWorld(const std::vector<uint8_t> &world) {
    StateIo s(world, [this](const std::string &name) -> const TextObject * {
        if (name == "rules")
            return &_rules;
        if (name == "mission")
            return _maps.empty() ? nullptr : _maps.begin()->second->progress()->mission.manager.get();
        const size_t bar = name.find('|');
        const auto it = bar == std::string::npos ? _maps.end() : _maps.find(name.substr(0, bar));
        return it == _maps.end() ? nullptr : it->second->stateRoot(name.substr(bar + 1));
    });
    std::vector<std::string> names;
    s.io(names);
    for (const std::string &name : names) {
        if (s.failed())
            return false;
        const bool known = _maps.contains(name);
        MapScreen *map = openMap(name, true);
        if (!map)
            return false;
        if (!known)
            map->hearNoPastSpeech();
    }
    // The host's maps in its order, as written, this copy's view of each
    // its own.
    for (const std::string &name : names)
        if (!s.failed())
            _maps[name]->readWorld(s);
    if (!_maps.empty() && !s.failed())
        stateOf(s, *_maps.begin()->second->progress());
    if (!_mapScreen && !_maps.empty())
        showMap(_maps.begin()->second.get());
    return !s.failed();
}

void MainMenu::moveOfficers() {
    // Officers sent to another map leave theirs and arrive there, one by
    // one, each at its place (MapScreen::arrivalPlace); without a map
    // named, on the same one. The map's shown if the action says. Every
    // map goes on, whether the team's on it or not (0x4f7420).
    // One who's joined the team on one map is on the others' team bars
    // too, there elsewhere.
    const MapScreen *largest = nullptr;
    for (auto &[name, map] : _maps)
        if (!largest || map->officers().size() > largest->officers().size())
            largest = map.get();
    for (auto &[name, map] : _maps)
        while (largest && map->officers().size() < largest->officers().size())
            map->addMember(largest->team()[largest->officers()[map->officers().size()].member], false, 0.0f, 0.0f);
    // DETONATE on one map sets off the remote mines on all of them
    // (0x481bb7).
    bool detonated = false;
    for (auto &[name, map] : _maps)
        detonated = map->takeDetonation() || detonated;
    if (detonated)
        for (auto &[name, map] : _maps) {
            map->apply(Command::plain(Command::Kind::kDetonate));
            (void)map->takeDetonation();
        }
    // Actions sent to another map, run there if it's open (0x579f10).
    std::vector<MapScreen::OtherMapAction> sent;
    for (auto &[name, map] : _maps)
        for (MapScreen::OtherMapAction &a : map->takeOtherMapActions())
            sent.push_back(std::move(a));
    for (const MapScreen::OtherMapAction &a : sent)
        if (MapScreen *to = openedMap(a.map))
            to->runAction(a.action, a.instigator);
    // The game has one slot for a screenplay, the shown map's view
    // (0x5c3830): one started on a map the team isn't watching plays
    // there, its Finished Action still run on its own map. Mission 15's
    // lift banter starts on the deck the team's just left.
    if (_mapScreen)
        for (auto &[name, map] : _maps)
            if (map.get() != _mapScreen)
                if (const TextObject *play = map->takeScreenPlay()) {
                    MapScreen *from = map.get();
                    _mapScreen->queueScreenPlay(play,
                                                [from](const TextObject *finished) { from->runAction(finished); });
                }
    std::vector<std::pair<MapScreen *, Relocation>> moves;
    for (auto &[name, map] : _maps)
        for (Relocation &r : map->takeRelocations())
            moves.emplace_back(map.get(), std::move(r));
    // In a network game the host moves them; the other's world brings it.
    if (_net && !_net->isHost())
        moves.clear();
    for (auto &[sender, r] : moves) {
        MapScreen *to = r.map.empty() ? sender : openedMap(r.map);
        if (!to) {
            to = openMap(r.map, true);
            openLinkedMaps(to);
        }
        if (!to)
            continue;
        // Those on the sender's map first, then the team's on the others.
        // One already gone isn't moved again: every officer using Mission
        // 02's turbolift panel sends those in the lift, the first sending
        // them all, as the program's, moving them at once, would find none
        // left there for the rest (0x574a50).
        std::vector<std::pair<MapScreen *, size_t>> going;
        for (int officer : r.officers)
            if (size_t(officer) < sender->officers().size() && sender->officers()[size_t(officer)].present)
                going.emplace_back(sender, size_t(officer));
        if (r.everyMap)
            for (auto &[name, map] : _maps) {
                if (map.get() == sender)
                    continue;
                for (size_t i = 0; i < map->officers().size(); ++i) {
                    const MapScreen::Officer &o = map->officers()[i];
                    if (o.present && (!r.chosenOnly || o.chosen) && (r.group.empty() || o.group == r.group))
                        going.emplace_back(map.get(), i);
                }
            }
        float lastX = 0.0f;
        float lastY = 0.0f;
        bool viewed = false;
        for (const auto &[from, officer] : going) {
            const MapScreen::Officer state = from->officers()[officer];
            const int chooser = from->chooserOf(officer);
            if (from != to)
                from->depart(officer);
            // One with nowhere to go stays where they stood (inferred).
            float x = state.x;
            float y = state.y;
            size_t at = SIZE_MAX;
            to->arrive(officer, state, x, y);
            if (to->arrivalPlace(officer, r.location, x, y, &at)) {
                to->arrive(officer, state, x, y);
                to->arrivedAt(officer, at);
            }
            // Chosen still by whoever had them chosen, as a recording
            // shows, that player's view set on them (0x5cad71, 0x5cad98).
            to->keepChosen(officer, chooser);
            if (chooser == to->localPlayer()) {
                viewed = true;
                lastX = x;
                lastY = y;
            }
        }
        // The map shown the next frame, its view on the last of this
        // player's chosen placed (0x5bfeb0); with none of theirs among
        // them, where it was. Make This Map Active only tells the other
        // players (0x5caac0).
        if (viewed) {
            showMap(to);
            to->moveCamera(lastX, lastY);
        }
    }
    // The team made anew: every officer on every map off it, each a part
    // where they stood unless Delete Old Team, from the last to the first
    // (0x5c757d); then those named back on it, each where they stand on
    // this map, else at New Spawn Point Name, a new one as a new officer
    // there (0x5be640); the first chosen, saying nothing (0x5c75f5).
    std::vector<std::pair<MapScreen *, TeamReplacement>> replacements;
    for (auto &[name, map] : _maps)
        for (TeamReplacement &r : map->takeReplacements())
            replacements.emplace_back(map.get(), std::move(r));
    if (_net && !_net->isHost())
        replacements.clear();
    for (auto &[sender, r] : replacements) {
        for (auto &[name, map] : _maps)
            for (size_t i = map->officers().size(); i-- > 0;)
                if (map->officers()[i].present)
                    map->takeOffTeam(i, r.deleteOld);
        int first = -1;
        for (const std::string &who : r.names) {
            int officer = sender->officerNamed(who);
            if (officer < 0 || !sender->bringBack(size_t(officer))) {
                float x = 0.0f;
                float y = 0.0f;
                size_t at = SIZE_MAX;
                if (officer < 0) {
                    std::vector<TeamMember> roster;
                    (void)loadRoster(_data, roster);
                    resolveInventories(roster, loadItems(_data), _campaign.discovered);
                    for (const TeamMember &m : roster)
                        if (officer < 0 && (text::equalsIgnoreCase(m.name(), who) || text::equalsIgnoreCase(m.id, who)))
                            officer = int(sender->addMember(m, false, 0.0f, 0.0f));
                    if (officer < 0)
                        continue;
                } else {
                    // Their part on another map goes (inferred).
                    for (auto &[name, map] : _maps)
                        if (map.get() != sender && map->bringBack(size_t(officer)))
                            map->takeOffTeam(size_t(officer), true);
                }
                const MapScreen::Officer state = sender->officers()[size_t(officer)];
                if (sender->arrivalPlace(size_t(officer), r.spawnPoint, x, y, &at)) {
                    sender->arrive(size_t(officer), state, x, y);
                    sender->arrivedAt(size_t(officer), at);
                }
            }
            sender->onTeamAgain(size_t(officer));
            if (first < 0)
                first = officer;
        }
        if (first >= 0)
            sender->keepChosen(size_t(first), sender->localPlayer());
    }
    // A camera script's step naming another map: the script goes on there,
    // shown (0x4775c6); one that won't open, where it was. A copy that
    // joined does so too, to show it, the host's world bringing the rest.
    for (auto &[name, map] : _maps) {
        std::string where;
        std::vector<CameraScript> steps = map->takeScriptMove(where);
        if (steps.empty())
            continue;
        MapScreen *to = openMap(where, true);
        if (!to)
            to = map.get();
        to->playScriptsFirst(std::move(steps));
        showMap(to);
        break;
    }
    // An officer on another map chosen on the team bar: that map shown.
    for (auto &[name, map] : _maps) {
        const int officer = map->takeSwitch();
        if (officer < 0)
            continue;
        for (auto &[other, each] : _maps)
            if (size_t(officer) < each->officers().size() && each->officers()[size_t(officer)].present) {
                showMap(each.get());
                each->apply(Command::choose(officer));
                each->moveCamera(each->officers()[size_t(officer)].x, each->officers()[size_t(officer)].y);
                break;
            }
        break;
    }
}

void MainMenu::showTeamSelection() {
    std::vector<TeamMember> roster;
    if (Error err = loadRoster(_data, roster)) {
        log::warning("The roster: %s", err.message.c_str());
        return;
    }
    // The officers' items, and those the mission needs, as they're had:
    // those not found yet left out, and those found since in place of the
    // ones they override (0x5ec26d, 0x5ebf7b).
    const std::map<std::string, ItemDefinition> items = loadItems(_data);
    resolveInventories(roster, items, _campaign.discovered);
    Mission mission = _mission;
    for (std::vector<std::string> *list : {&mission.items, &mission.recommendedItems})
        for (std::string &item : *list)
            if (std::string held = heldAs(items, item, _campaign.discovered); !held.empty())
                item = held;
    _teamSelection = std::make_unique<TeamSelectionScreen>(_data, _rules, mission, std::move(roster));
    // The other player of a network game asks the host, who decides.
    if (_net && !_net->isHost())
        _teamSelection->followHost(
            [this](size_t member, bool add) { _net->askTeam({_teamSelection->roster()[member].id, add}); });
}

void MainMenu::drawWindows(uint64_t now) {
    if (_saveScreen)
        _saveScreen->draw(_screen, now);
    if (_settings)
        _settings->draw(_screen, now);
    if (_soundOptions)
        _soundOptions->draw(_screen, now);
    if (_keyConfig)
        _keyConfig->draw(_screen, now);
    if (_difficultyWindow)
        _difficultyWindow->draw(_screen, now);
}

void MainMenu::draw() {
    const uint64_t now = _sys.getMillis();
    clearScreen(_screen);
    if (_mapScreen) {
        // The mission's other maps go on meanwhile (inferred). A window
        // over the map holds the whole game, as the program's holds are
        // the game's (0x5b9de1).
        _mapScreen->setHeld(_settings || _soundOptions || _keyConfig || _difficultyWindow || _saveScreen || _dialog);
        for (auto &[name, map] : _maps)
            if (map.get() != _mapScreen) {
                map->setHeld(_mapScreen->held());
                map->update(now);
            }
        _mapScreen->draw(_screen, now);
        moveOfficers();
        drawWindows(now);
        return;
    }
    if (_debriefing) {
        _debriefing->draw(_screen, now);
        return;
    }
    if (_briefing) {
        _briefing->draw(_screen, now);
        return;
    }
    if (_teamSelection) {
        _teamSelection->draw(_screen, now);
        return;
    }
    if (_netLobby) {
        _netLobby->draw(_screen, now);
        return;
    }
    for (auto &part : _parts) {
        if (!part->movieData.empty()) {
            // Started again as it ends: the screen's movies loop.
            if (!part->movie || part->movie->done(now)) {
                part->movie = std::make_unique<video::MoviePlayer>(nullptr);
                if (part->movie->open(part->movieData, now)) {
                    part->movieData.clear();
                    continue;
                }
            }
            part->movie->update(now);
            if (part->movie->frame().w > 0)
                blit16(_screen, part->movie->frame(), part->x, part->y);
        } else {
            blit16(_screen, part->picture, part->x, part->y);
        }
    }
    _buttons.draw(_screen, now);
    if (_credits)
        _credits->draw(_screen, now);
    drawWindows(now);
    if (_chooseNetGame)
        _chooseNetGame->draw(_screen, now);
    if (_dialog)
        _dialog->draw(_screen);
    if (_notice)
        _notice->draw(_screen);
}

void MainMenu::openNetGame() {
    NetAccess network;
    network.open = [this](uint16_t port) {
        std::unique_ptr<net::UdpSocket> socket;
        if (_sys.openUdp(port, socket))
            return std::unique_ptr<net::UdpSocket>();
        return socket;
    };
    // The local network's broadcasts, and this machine, for a game made by
    // another copy on it.
    network.askAt.push_back(net::Address::broadcast(netplay::kDefaultPort));
    for (uint32_t ip : _sys.broadcastAddresses())
        network.askAt.push_back({ip, netplay::kDefaultPort});
    network.askAt.push_back({0x7f000001u, netplay::kDefaultPort});
    _chooseNetGame = std::make_unique<ChooseNetGameScreen>(_data, _rules, std::move(network), _options.netPlayerName,
                                                           _screen.w, _screen.h);
}

void MainMenu::updateNetScreens(uint64_t now) {
    if (_chooseNetGame && _chooseNetGame->update(now) == ChooseNetGameScreen::Choice::kLobby) {
        _options.netPlayerName = _chooseNetGame->name();
        _options.save();
        _netLobby =
            std::make_unique<NetLobbyScreen>(_data, _rules, loadNetMissions(_data), _chooseNetGame->takeSession());
        _chooseNetGame.reset();
    }
    if (!_netLobby)
        return;
    const NetLobbyScreen::Choice choice = _netLobby->update(now);
    if (choice == NetLobbyScreen::Choice::kExit) {
        _netLobby.reset();
    } else if (choice == NetLobbyScreen::Choice::kStart) {
        // The countdown run out: both begin the lobby's mission, from its
        // briefing (0x5161f7).
        _net = _netLobby->takeSession();
        _netLobby.reset();
        if (!_net)
            return;
        _campaign = Campaign{};
        beginMission(_net->mission());
    }
}

std::vector<TeamMember> MainMenu::teamOf(const std::vector<std::string> &ids) const {
    std::vector<TeamMember> roster;
    (void)loadRoster(_data, roster);
    resolveInventories(roster, loadItems(_data), _campaign.discovered);
    std::vector<TeamMember> team;
    for (const std::string &id : ids)
        for (const TeamMember &m : roster)
            if (m.id == id)
                team.push_back(m);
    return team;
}

void MainMenu::netStart(const std::vector<TeamMember> &team) {
    if (!_net || !_net->isHost())
        return;
    std::vector<std::string> ids;
    for (const TeamMember &m : team)
        ids.push_back(m.id);
    _net->setTeam(std::move(ids));
    _net->goToMission();
}

void MainMenu::nextMission(int number) {
    if (_net && !_net->isHost()) {
        _netWaiting = true;
        return;
    }
    if (_net)
        _net->beginRound(number);
    beginMission(number);
}

void MainMenu::restartMission() {
    // In a network game only the host's End Game Menu has RESTART, and its
    // restart is both's (0x50d11f, 0x50d8f6, 0x50cd80).
    if (_net && !_net->isHost())
        return;
    if (_net) {
        _net->beginRound(_mission.number);
        netStart(_missionTeam);
    }
    startMission(_missionTeam);
}

void MainMenu::updateNetGame(uint64_t now) {
    if (!_net)
        return;
    _net->update(now);
    if (_net->state() == netplay::Session::State::kLost) {
        // The host gone: the other can't play on without it, and is told.
        _net.reset();
        _briefing.reset();
        _teamSelection.reset();
        _debriefing.reset();
        _netWaiting = false;
        endMaps();
        _notice = std::make_unique<ConfirmDialog>(_data, _rules, kHostGone, _screen.w, _screen.h, true);
        return;
    }
    // The other follows the host's rounds: the mission begun again or the
    // next one, as soon as it's done with its debriefing.
    if (!_net->isHost() && _net->round() != _netRound && !_debriefing) {
        _netRound = _net->round();
        _briefing.reset();
        _teamSelection.reset();
        _netWaiting = false;
        endMaps();
        if (!_net->going())
            beginMission(_net->mission());
    }
    // The team selection: the host's is the team, sent as it changes, and
    // the other's ADD and REMOVE come to it as requests (0x5eb540,
    // 0x5ebc92).
    if (_teamSelection && _net->isHost()) {
        netplay::TeamRequest request;
        const std::vector<TeamMember> &roster = _teamSelection->roster();
        while (_net->nextRequest(request))
            for (size_t i = 0; i < roster.size(); ++i)
                if (roster[i].id == request.officer)
                    (void)_teamSelection->request(i, request.add, now);
        std::vector<std::string> ids;
        for (const TeamMember &m : _teamSelection->chosenTeam())
            ids.push_back(m.id);
        _net->setTeam(std::move(ids));
    } else if (_teamSelection) {
        const std::vector<TeamMember> &roster = _teamSelection->roster();
        std::vector<size_t> team;
        for (const std::string &id : _net->team())
            for (size_t i = 0; i < roster.size(); ++i)
                if (roster[i].id == id)
                    team.push_back(i);
        _teamSelection->setTeam(std::move(team));
    }
    // The mission (docs/engines/stawayteam/systems/network.md#missions-over-the-network-reluvas-design):
    // the host carries out the other's commands on their maps and sends
    // the world, ten times a second at most, each once the other has the
    // last; the other takes it in as it comes whole.
    if (_net->isHost() && !_maps.empty()) {
        std::string map;
        Command command;
        while (_net->nextCommand(map, command))
            if (const auto it = _maps.find(map); it != _maps.end())
                (void)it->second->apply(command);
        if (_net->worldWanted() && now - _worldSentAt >= kWorldEveryMs) {
            _net->sendWorld(writeWorld());
            _worldSentAt = now;
        }
    } else if (!_net->isHost() && !_maps.empty()) {
        // The orders the host hadn't had as it wrote the world are given
        // again over it, so they aren't undone till its next.
        std::vector<uint8_t> world;
        if (_net->takeWorld(world)) {
            if (!readWorld(world))
                log::warning("The host's world won't read");
            else
                for (const auto &[map, command] : _net->commandsAfterWorld())
                    if (const auto it = _maps.find(map); it != _maps.end())
                        (void)it->second->applyAgain(command);
        }
    }
    // The host's go-ahead: the other's mission begins with the host's team,
    // wherever it is in the briefing or the selection.
    if (!_net->isHost() && _net->going() && _maps.empty() && _netStartedRound != _net->round()) {
        _netStartedRound = _net->round();
        _briefing.reset();
        _teamSelection.reset();
        _netWaiting = false;
        startMission(teamOf(_net->team()));
        return;
    }
    // Back at the main menu, the mission left: the game's left too.
    if (!_briefing && !_teamSelection && _maps.empty() && !_debriefing && !_netWaiting) {
        _net->leave();
        _net.reset();
    }
}

void brightenScreen(Surface &screen, float gamma) {
    // Truncated, as the program's float to int is (0x6076f8); below 0
    // taken away instead, in the same steps (0x455d80).
    const int signedAmount = int((gamma - 1.0f) * 128.0f);
    const int amount = std::min(std::abs(signedAmount), 255);
    if (amount < 8)
        return;
    const int sign = signedAmount < 0 ? -1 : 1;
    const int redBlue = sign * (amount >> 3 << 3);
    const int green = sign * (amount >> 2 << 2);
    for (int y = 0; y < screen.h; ++y) {
        uint8_t *p = screen.row(y);
        for (int x = 0; x < screen.w; ++x, p += 4) {
            p[0] = uint8_t(std::clamp(p[0] + redBlue, 0, 255));
            p[1] = uint8_t(std::clamp(p[1] + green, 0, 255));
            p[2] = uint8_t(std::clamp(p[2] + redBlue, 0, 255));
        }
    }
}

void MainMenu::brighten() {
    // The screen's own fade times the gamma (0x558780), the fade going
    // evenly from 1 to 0 as it fades out (inferred).
    float fade = 1.0f;
    if (_fadeOutStart)
        fade = 1.0f - std::min(1.0f, float(_sys.getMillis() - *_fadeOutStart) / float(kFadeOutMs));
    brightenScreen(_screen, _options.brightness * fade);
}

} // namespace reluva::stawayteam
