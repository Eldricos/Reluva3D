// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Birth of the Federation: the engine's MetaEngine (its name, the
// releases it recognises, making an Engine to run one) and its Engine,
// which so far runs the main menu and its screens (the options, loading and
// saving, the Hall of Fame, multiplayer setup) and the start of a new game: the game setup screen, then the empire selection screen
// (docs/engines/botf/systems/screens.md).

#include "common/detection.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/save_replace.h"
#include "common/settings.h"
#include "common/verify.h"
#include "common/zip.h"
#include "common/input_actions.h"
#include "engines/botf/interface_input.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include "engines/botf/formats/lexicon.h"
#include "engines/botf/game_files.h"
#include "engines/botf/menu_audio.h"
#include "engines/botf/ui/assets.h"
#include "engines/botf/ui/empire_screen.h"
#include "engines/botf/ui/fame_screen.h"
#include "engines/botf/ui/galaxy_screen.h"
#include "engines/botf/ui/game_menu.h"
#include "engines/botf/ui/load_save_screen.h"
#include "engines/botf/ui/main_menu.h"
#include "engines/botf/ui/multiplayer_screen.h"
#include "engines/botf/ui/options_screen.h"
#include "engines/botf/ui/setup_screen.h"
#include "engines/botf/ui/system_screen.h"
#include "engines/engine.h"
#include "audio/wav.h"
#include "video/movie.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace reluva::botf {

namespace {

// Detection keys on the data files: trek.exe is only SafeDisc's loader
// (docs/engines/botf/README.md), and a patched or replaced one shouldn't
// stop a copy being recognised.
const std::vector<GameVariant> kVariants = {
    {"botf",
     "Star Trek: Birth of the Federation",
     "en",
     "windows",
     {{"stbof.res", "2e888c1eaefa901da9e2dbd6229798a5", 79901501},
      {"english.snd", "806bf768303d60745c792fae58ec506f", 39509316}}},
    // stbof.res and german.snd as on the CD's GERMAN folder.
    {"botf",
     "Star Trek: Birth of the Federation",
     "de",
     "windows",
     {{"stbof.res", "21df64c3479690c70f50bfc0bed3792b", 79385299},
      {"german.snd", "030d8ae9f04942ffa08cb8c3c08467b7", 40316228}}},
};

// The same game by its files' names alone, for releases not in kVariants:
// used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {"botf",
     "Star Trek: Birth of the Federation (unknown release)",
     "",
     "windows",
     {{"stbof.res", "", -1}, {"sfx.snd", "", -1}}},
};

// How long the typing cursors (Save Game, Multiplayer Setup) are shown,
// then hidden: measured on a recording of the game, frame by frame.
constexpr uint64_t kCursorFlashMillis = 300;

constexpr int kScreenW = 800; // the game's own resolution
constexpr int kScreenH = 600;

// The file `name` (lower case) in `dir`, in any case, if it's there.
std::optional<std::filesystem::path> saveFile(const std::filesystem::path &dir, const std::string &name) {
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
        std::string file = entry.path().filename().string();
        for (char &c : file)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        if (file == name)
            return entry.path();
    }
    return std::nullopt;
}

// Where the saves and Stbof.ini are: the game keeps them in its install,
// but what Reluva writes goes in its own folder for the game
// (GameTarget::savePath), which a backup takes. A file is read from there
// first, then from the install, so the install's own saves still show.
// Without a savePath, the install is both.
struct SaveFolders {
    std::filesystem::path own;
    std::filesystem::path install;

    std::optional<std::filesystem::path> find(const std::string &name) const {
        if (!own.empty())
            if (auto path = saveFile(own, name))
                return path;
        return saveFile(install, name);
    }

    // Where `name` is written: the file in any case, else `name` as
    // spelled; its folder made if it isn't there yet.
    std::filesystem::path forWriting(const std::string &name) const {
        const std::filesystem::path &dir = own.empty() ? install : own;
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        return saveFile(dir, fs::toLower(name)).value_or(dir / name);
    }
};

// Whether there's an autosave Continue can go on from: auto.sav (any case)
// holding a saved game, not a fresh install's empty file. Without it the
// game's Continue is dimmed; last.sav makes no difference (the user, in
// the game).
bool hasAutosave(const SaveFolders &folders) {
    SaveSummary save;
    const auto path = folders.find("auto.sav");
    return path && !readSaveSummary(*path, save);
}

// Opens the saved game at `path` on the galaxy screen, as its player sees
// it, with its empire's game menu and system screen; fails if the save
// can't be read.
Error openSavedGame(const std::filesystem::path &path, GalaxyScreen &galaxy, GameMenu &menu, SystemScreen &system) {
    GameState game;
    if (Error err = GameState::load(path, game))
        return err;
    if (game.data().summary.empire < 0)
        return Error::fail(path.string() + ": the player's empire isn't one of the five");
    if (Error err = galaxy.load(game.player()))
        return err;
    if (Error err = menu.load(game.player()))
        return err;
    if (Error err = system.load(game.player()))
        return err;
    galaxy.open(std::move(game));
    return Error::success();
}

// Saves the galaxy's game in Save Game's slot `slot`, with `description`
// (UTF-8): into the slot's file in Reluva's folder, whatever its case, or
// a new gameN.sav.
Error saveGame(const SaveFolders &folders, int slot, const std::string &description, GalaxyScreen &galaxy) {
    const std::string name = "game" + std::to_string(slot) + ".sav";
    const std::filesystem::path path = folders.forWriting(name);
    GameState &game = galaxy.state();
    const std::string was = game.data().summary.description;
    game.data().summary.description = description;
    if (Error err = game.save(path)) {
        game.data().summary.description = was;
        return err;
    }
    game.data().summary.name = name;
    return Error::success();
}

// The saved games in the slots, game0.sav to game11.sav (any case), each
// Reluva's if it has saved one there, else the install's. Not the CD's:
// it has the tutorials' saves too, but a slot emptied in the install
// should stay empty. A save that can't be read shows as an empty slot.
LoadSaveScreen::Slots findSaves(const SaveFolders &folders) {
    LoadSaveScreen::Slots slots;
    for (int i = 0; i < LoadSaveScreen::kSlots; ++i) {
        SaveSummary save;
        if (const auto path = folders.find("game" + std::to_string(i) + ".sav"); path && !readSaveSummary(*path, save))
            slots[size_t(i)] = save;
    }
    return slots;
}

// The opening movie, as the game plays it before the main menu: the
// CD's open.avi (Cinepak, 800x300, no sound), in the middle of the 800x600
// screen, with the install's intro.wav as its sound (the same 75 seconds);
// a key or a click skips it. Stbof.ini's MOVIEON=OFF leaves it out
// (docs/engines/botf/systems/movies.md). False if the window was closed.
bool playOpening(System &sys, const GameFiles &files, const std::map<std::string, std::string> &ini,
                 audio::Mixer *mixer) {
    if (auto it = ini.find("MOVIEON"); it != ini.end() && it->second == "OFF")
        return true;
    const auto movie = files.find("open.avi");
    if (!movie)
        return true;
    video::MovieOptions options;
    options.screenWidth = kScreenW;
    options.screenHeight = kScreenH;
    if (const auto wav = files.find("intro.wav")) {
        std::ifstream in(*wav, std::ios::binary);
        const std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        auto sound = std::make_shared<audio::Sound>();
        if (!audio::decodeWav(data, *sound))
            options.soundtrack = std::move(sound);
    }
    bool quit = false;
    video::playMovie(sys, mixer, *movie, quit, options);
    return !quit;
}

// Stbof.ini's text: Reluva's copy if it has written one, else the
// install's; empty without either.
std::string readStbofIni(const SaveFolders &folders) {
    const auto path = folders.find("stbof.ini");
    if (!path)
        return {};
    std::ifstream in(*path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Sets `values` in Stbof.ini, as the game does when the options or a new
// game's setup are accepted: in Reluva's copy, the install's the first
// time; without either file, nothing.
void writeStbofIni(const SaveFolders &folders, const std::map<std::string, std::string> &values) {
    const std::string text = readStbofIni(folders);
    if (text.empty())
        return;
    const std::string updated = updateStbofIni(text, values);
    if (updated != text) {
        const auto bytes = std::span(reinterpret_cast<const uint8_t *>(updated.data()), updated.size());
        if (!replaceSaveFile(folders.forWriting("Stbof.ini"), bytes))
            log::warning("Could not update STBOF.INI");
    }
}

// The settings the game setup screen and the options screen share: the
// manual says each can change them.
void preferencesToSetup(const GameOptions &o, GameSetup &s) {
    s.strategicTimer = o.strategicTimer;
    s.tacticalTimer = o.tacticalTimer;
    s.randomEvents = o.randomEvents;
    s.manualCombat = o.manualCombat;
}

void preferencesToOptions(const GameSetup &s, GameOptions &o) {
    o.strategicTimer = s.strategicTimer;
    o.tacticalTimer = s.tacticalTimer;
    o.randomEvents = s.randomEvents;
    o.manualCombat = s.manualCombat;
}

/**
 * The game running: the main menu, its options, Load Game, Save Game and
 * Hall of Fame screens; from its New Single Player Game the game setup
 * screen, then the empire selection screen; and a loaded game's galaxy and
 * system screens. A new game can't be started yet, so the empire screen's
 * Accept comes back to the main menu.
 */
class BotfEngine : public Engine {
public:
    BotfEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        const GameFiles files(_target.path);
        const auto stbof = files.find("stbof.res");
        if (!stbof)
            return Error::fail("No stbof.res in " + _target.path.string());
        if (Error err = _stbof.open(*stbof))
            return err;
        // Without lexicon.dic the screens show their English words.
        std::vector<uint8_t> data;
        if (!_stbof.read("lexicon.dic", data))
            _lexicon.load(data);
        const SaveFolders folders{_target.savePath, _target.path};
        // The options and the last setup as Reluva last wrote them, else
        // as the install has them; where the files are is the install's.
        const auto ini = parseStbofIni(readStbofIni(folders));
        _options = optionsFromIni(ini);
        // A new game's setup starts from the last one: Stbof.ini's, then the
        // last accepted.
        GameSetup lastSetup = setupFromIni(ini);
        Assets assets(_stbof);
        MainMenu menu(assets, _lexicon);
        OptionsScreen options(assets, _lexicon);
        LoadSaveScreen loading(assets, _lexicon);
        GalaxyScreen galaxy(assets, _lexicon);
        GameMenu gameMenu(assets);
        SystemScreen systemScreen(assets, _lexicon);
        FameScreen fame(assets, _lexicon);
        MultiplayerScreen multiplayer(assets, _lexicon);
        SetupScreen setup(assets, _lexicon);
        EmpireScreen empires(assets, _lexicon);
        if (Error err = menu.load())
            return err;
        if (auto it = files.ini().find("VERSION"); it != files.ini().end())
            menu.setVersion(it->second);
        menu.setGameInProgress(false, hasAutosave(folders));
        if (Error err = options.load())
            return err;
        if (Error err = loading.load())
            return err;
        if (Error err = fame.load())
            return err;
        if (Error err = multiplayer.load())
            return err;
        if (Error err = setup.load())
            return err;
        if (Error err = empires.load())
            return err;

        if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
            return err;
        MenuAudio audio(_sys);
        if (audio::Mixer *mixer = audio.mixer())
            mixer->setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        audio.open(files);
        audio.setMovieVolume(_options);
        if (!playOpening(_sys, files, ini, audio.mixer()))
            return Error::success();
        audio.setVolumes(_options);
        audio.startMusic();
        const auto sounds = [&audio](UiSound s) { audio.play(s); };
        options.setSoundHandler(sounds);
        loading.setSoundHandler(sounds);
        fame.setSoundHandler(sounds);
        multiplayer.setSoundHandler(sounds);
        setup.setSoundHandler(sounds);
        empires.setSoundHandler(sounds);
        _sys.setWindowTitle(("Reluva - " + _target.description).c_str());
        Surface screen;
        screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
        enum class Showing { kMenu, kOptions, kLoad, kFame, kMultiplayer, kSetup, kEmpires, kGalaxy, kSystem };
        Showing showing = Showing::kMenu;
        Showing shown = showing; // before the event
        struct PausePolicy {
            System &sys;
            ~PausePolicy() {
                sys.setFocusPauseAllowed(true);
                sys.setFrameLimitAllowed(true);
            }
        } pausePolicy{_sys};
        _sys.setFocusPauseAllowed(true);
        _sys.setFrameLimitAllowed(true);
        bool redraw = true;
        bool cursorShown = true;
        // A game is in progress once one is opened on the galaxy screen: the
        // main menu's Continue goes back to it, and Save Game saves it.
        bool inGame = false;
        // The game's screen shown last, the galaxy's or the system's, which
        // Continue and saving go back to.
        Showing gameScreen = Showing::kGalaxy;
        // The game menu's choice: the galaxy screen, the system screen (the
        // selected system if the player holds it, else the home system), or
        // the main menu, the game paused. The others aren't drawn yet.
        const auto choose = [&](GameMenu::Choice choice) {
            if (choice == GameMenu::Choice::kMainMenu) {
                menu.setGameInProgress(true);
                showing = Showing::kMenu;
            } else if (choice == GameMenu::Choice::kGalaxy) {
                showing = gameScreen = Showing::kGalaxy;
            } else if (choice == GameMenu::Choice::kSystem) {
                const GameState &state = galaxy.state();
                const auto [x, y] = galaxy.selected();
                const int system = state.systemToShow(state.player(), x, y);
                if (system < 0)
                    return;
                // The strip along its foot is the galaxy's, showing it.
                for (int sy = 0; sy < state.galaxy().height; ++sy)
                    for (int sx = 0; sx < state.galaxy().width; ++sx)
                        if (state.galaxy().at(sx, sy).system == system && (sx != x || sy != y))
                            galaxy.select(sx, sy);
                systemScreen.open(state, system);
                showing = gameScreen = Showing::kSystem;
            }
        };
        uint64_t galaxyFrame = 0; // the galaxy's strip's frame last drawn
        InterfaceInput input(_target.settings);
        Surface presentation;
        bool focused = true;
        bool nativeDown = false;
        bool virtualCursor = false;
        auto cancelPointer = [&] {
            menu.cancelPointerInput();
            options.cancelPointerInput();
            loading.cancelPointerInput();
            fame.cancelPointerInput();
            multiplayer.cancelPointerInput();
            setup.cancelPointerInput();
            empires.cancelPointerInput();
            galaxy.cancelPointerInput();
            systemScreen.cancelPointerInput();
            nativeDown = false;
            redraw = true;
        };
        while (true) {
            Event ev;
            std::deque<Event> mapped;
            bool sampled = false;
            while (true) {
                input.setGameScreen(showing == Showing::kGalaxy || showing == Showing::kSystem);
                if (mapped.empty() && _sys.pollEvent(ev)) {
                    if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained) {
                        focused = ev.type == EventType::kFocusGained;
                        cancelPointer();
                        input.reset();
                        mapped.clear();
                        continue;
                    }
                    if (ev.type != EventType::kQuit && ev.type != EventType::kReturnToLauncher) {
                        if (!focused)
                            continue;
                        // Preserve typing on multiplayer and save/load screens.
                        const bool textEntry = showing == Showing::kMultiplayer || showing == Showing::kLoad;
                        if (input.reserves(ev, textEntry)) {
                            input.event(ev, textEntry);
                            input.eventOutputs(ev, mapped, showing != Showing::kMenu, showing == Showing::kMultiplayer,
                                               nativeDown);
                            continue;
                        }
                        if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) {
                            if (input.heldSelect()) {
                                cancelPointer();
                                input.reset(true);
                            }
                            nativeDown = true;
                        }
                        if (ev.type == EventType::kMouseUp && ev.button == MouseButton::kLeft) {
                            if (!nativeDown)
                                continue;
                            nativeDown = false;
                        }
                        input.event(ev, textEntry);
                        input.eventOutputs(ev, mapped, showing != Showing::kMenu, showing == Showing::kMultiplayer,
                                           nativeDown);
                    }
                } else {
                    if (mapped.empty() && !sampled) {
                        sampled = true;
                        if (focused)
                            input.sample(_sys, mapped, showing != Showing::kMenu, showing == Showing::kMultiplayer,
                                         nativeDown);
                    }
                    if (mapped.empty())
                        break;
                    ev = mapped.front();
                    mapped.pop_front();
                }
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (showing == Showing::kMenu) {
                    // Esc on the main menu goes back to the game in progress,
                    // or leaves, as its Quit Game does: conveniences the game
                    // hasn't got.
                    if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
                        if (!inGame)
                            return Error::success();
                        showing = shown = gameScreen;
                        redraw = true;
                        continue;
                    }
                    const MainMenu::Choice c = menu.handle(ev);
                    // Continue goes back to the game in progress, or opens
                    // the autosave's galaxy.
                    if (c == MainMenu::Choice::kContinue && inGame) {
                        showing = gameScreen;
                    } else if (c == MainMenu::Choice::kContinue) {
                        if (const auto path = folders.find("auto.sav")) {
                            if (Error err = openSavedGame(*path, galaxy, gameMenu, systemScreen)) {
                                log::warning("%s", err.message.c_str());
                            } else {
                                showing = gameScreen = Showing::kGalaxy;
                                inGame = true;
                            }
                        }
                    }
                    if (c == MainMenu::Choice::kQuit)
                        return Error::success();
                    if (c == MainMenu::Choice::kNewSinglePlayer) {
                        setup.setup() = lastSetup;
                        preferencesToSetup(_options, setup.setup());
                        showing = Showing::kSetup;
                        audio.play(MenuAudio::Move::kToSetup);
                    }
                    if (c == MainMenu::Choice::kLoadGame) {
                        loading.open(findSaves(folders), LoadSaveScreen::Mode::kLoad);
                        showing = Showing::kLoad;
                        audio.play(MenuAudio::Move::kToLoad);
                    }
                    // Only with a game in progress: an empty slot is given its
                    // description, as the game's.
                    if (c == MainMenu::Choice::kSaveGame && inGame) {
                        const SaveSummary &game = galaxy.state().data().summary;
                        const int size = game.galaxySize >= 0 ? game.galaxySize : galaxy.state().galaxy().size;
                        loading.open(findSaves(folders), LoadSaveScreen::Mode::kSave,
                                     saveDescription(_lexicon, galaxy.state().player(), game.turn, size,
                                                     std::max(game.galaxyShape, 0)),
                                     galaxy.state().player());
                        _sys.setTextInput(true);
                        showing = Showing::kLoad;
                        audio.play(MenuAudio::Move::kToSave);
                    }
                    if (c == MainMenu::Choice::kNewMultiplayer) {
                        multiplayer.open();
                        _sys.setTextInput(true);
                        showing = Showing::kMultiplayer;
                        audio.play(MenuAudio::Move::kToMultiplayer);
                    }
                    if (c == MainMenu::Choice::kHallOfFame) {
                        // Reluva's own list, empty until it can finish a
                        // game: the game's first ten entries aren't in its
                        // files (docs/engines/botf/KNOWN_DIFFERENCES.md).
                        fame.open({});
                        showing = Showing::kFame;
                        audio.play(MenuAudio::Move::kToHallOfFame);
                    }
                    if (c == MainMenu::Choice::kOptions) {
                        options.open(_options);
                        showing = Showing::kOptions;
                        audio.play(MenuAudio::Move::kToOptions);
                    }
                } else if (showing == Showing::kOptions) {
                    const OptionsScreen::Result r = options.handle(ev);
                    if (r == OptionsScreen::Result::kAccepted) {
                        _options = options.options();
                        writeStbofIni(folders, optionsIniValues(_options));
                    }
                    if (r != OptionsScreen::Result::kOpen)
                        showing = Showing::kMenu;
                } else if (showing == Showing::kMultiplayer) {
                    // There's no one to connect to yet: only Cancel leaves.
                    if (multiplayer.handle(ev) != MultiplayerScreen::Result::kOpen) {
                        _sys.setTextInput(false);
                        showing = Showing::kMenu;
                    }
                } else if (showing == Showing::kFame) {
                    if (fame.handle(ev))
                        showing = Showing::kMenu;
                } else if (showing == Showing::kLoad) {
                    // Loading opens the chosen game's galaxy; saving writes
                    // the game in progress and goes back to it, as the
                    // manual says ("to save the game and to resume play").
                    const LoadSaveScreen::Result r = loading.handle(ev);
                    if (r != LoadSaveScreen::Result::kOpen) {
                        _sys.setTextInput(false);
                        showing = Showing::kMenu;
                    }
                    if (r == LoadSaveScreen::Result::kAccepted && loading.mode() == LoadSaveScreen::Mode::kSave) {
                        if (Error err = saveGame(folders, loading.chosen(), loading.description(), galaxy)) {
                            log::warning("%s", err.message.c_str());
                        } else {
                            showing = gameScreen;
                            audio.play(MenuAudio::Move::kSaved);
                        }
                    }
                    if (r == LoadSaveScreen::Result::kAccepted && loading.mode() == LoadSaveScreen::Mode::kLoad) {
                        const std::string name = "game" + std::to_string(loading.chosen()) + ".sav";
                        if (const auto path = folders.find(name)) {
                            if (Error err = openSavedGame(*path, galaxy, gameMenu, systemScreen)) {
                                log::warning("%s", err.message.c_str());
                            } else {
                                showing = gameScreen = Showing::kGalaxy;
                                inGame = true;
                            }
                        }
                    }
                } else if (showing == Showing::kGalaxy) {
                    // A right click opens the game menu, how the game moves
                    // between its screens; while it's open it takes the
                    // events. Its main menu button pauses the game there.
                    // Escape, with the menu closed, goes there too: a
                    // convenience the game hasn't got.
                    const bool rightClick = ev.type == EventType::kMouseDown && ev.button == MouseButton::kRight;
                    galaxy.setToolTips(_options.toolTips);
                    if (gameMenu.isOpen()) {
                        choose(gameMenu.handle(ev));
                    } else if (rightClick) {
                        gameMenu.setToolTips(_options.toolTips);
                        galaxy.hideToolTip();
                        gameMenu.open(ev.mouseX, ev.mouseY);
                    } else if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
                        menu.setGameInProgress(true);
                        showing = Showing::kMenu;
                    } else {
                        (void)galaxy.handle(ev);
                    }
                } else if (showing == Showing::kSystem) {
                    // As the galaxy screen: the game menu on a right click.
                    // The pointer over the strip shows a planet's details.
                    const bool rightClick = ev.type == EventType::kMouseDown && ev.button == MouseButton::kRight;
                    if (gameMenu.isOpen()) {
                        choose(gameMenu.handle(ev));
                    } else if (rightClick) {
                        gameMenu.setToolTips(_options.toolTips);
                        gameMenu.open(ev.mouseX, ev.mouseY);
                    } else if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
                        menu.setGameInProgress(true);
                        showing = Showing::kMenu;
                    } else {
                        (void)systemScreen.handle(ev);
                        if (ev.type == EventType::kMouseMove)
                            (void)galaxy.pointStrip(ev.mouseX, ev.mouseY);
                    }
                } else if (showing == Showing::kSetup) {
                    const SetupScreen::Result r = setup.handle(ev);
                    if (r == SetupScreen::Result::kCancelled)
                        showing = Showing::kMenu;
                    if (r == SetupScreen::Result::kAccepted) {
                        preferencesToOptions(setup.setup(), _options);
                        lastSetup = setup.setup();
                        // The game keeps a new game's setup, and the
                        // preferences it shares with the options.
                        auto values = setupIniValues(lastSetup);
                        values.merge(optionsIniValues(_options));
                        writeStbofIni(folders, values);
                        showing = Showing::kEmpires;
                        audio.play(MenuAudio::Move::kToEmpires);
                        empires.reset();
                        empires.setLevels(setup.setup().civilization);
                    }
                } else {
                    const EmpireScreen::Result r = empires.handle(ev);
                    if (r == EmpireScreen::Result::kAccepted)
                        showing = Showing::kMenu;
                    if (r == EmpireScreen::Result::kCancelled)
                        showing = Showing::kSetup;
                }
                if (showing != shown && showing == Showing::kMenu) {
                    menu.forgetPointer();
                    audio.play(MenuAudio::Move::kToMenu);
                }
                if (showing != shown) {
                    const bool local = showing != Showing::kMultiplayer;
                    _sys.setFocusPauseAllowed(local);
                    _sys.setFrameLimitAllowed(local);
                    cancelPointer();
                    input.reset(true);
                    mapped.clear();
                }
                shown = showing;
                redraw = redraw || ev.type != EventType::kKeyUp;
            }
            // The options' volumes as they're set, so a volume's sample, and
            // the music, are heard at the new one; Cancel puts them back.
            audio.setVolumes(showing == Showing::kOptions ? options.options() : _options);
            audio.update();
            // A pulsing button changes with time: the main menu's, and the
            // empire selection screen's names.
            menu.setTime(_sys.getMillis());
            empires.setTime(_sys.getMillis());
            galaxy.setTime(_sys.getMillis());
            gameMenu.setTime(_sys.getMillis());
            systemScreen.setTime(_sys.getMillis());
            if ((showing == Showing::kMenu && menu.pulsing()) || (showing == Showing::kEmpires && empires.pulsing()))
                redraw = true;
            // The galaxy's selected system turns: drawn again at its star's
            // rate, the fastest of its animations.
            if ((showing == Showing::kGalaxy || showing == Showing::kSystem) &&
                _sys.getMillis() / GalaxyScreen::kFastestFrameMillis != galaxyFrame) {
                galaxyFrame = _sys.getMillis() / GalaxyScreen::kFastestFrameMillis;
                redraw = true;
            }
            // A timer's arrow held steps on.
            if (showing == Showing::kSetup && setup.tick(_sys.getMillis()))
                redraw = true;
            if (showing == Showing::kOptions && options.tick(_sys.getMillis()))
                redraw = true;
            if (showing == Showing::kLoad || showing == Showing::kMultiplayer) {
                const bool cursor = _sys.getMillis() / kCursorFlashMillis % 2 == 0;
                if (cursor != cursorShown) {
                    cursorShown = cursor;
                    loading.setCursorShown(cursor);
                    multiplayer.setCursorShown(cursor);
                    redraw = true;
                }
            }
            if (redraw) {
                std::fill(screen.pixels.begin(), screen.pixels.end(), uint8_t(0));
                if (showing == Showing::kMenu)
                    menu.draw(screen);
                else if (showing == Showing::kOptions)
                    options.draw(screen);
                else if (showing == Showing::kLoad)
                    loading.draw(screen);
                else if (showing == Showing::kFame)
                    fame.draw(screen);
                else if (showing == Showing::kMultiplayer)
                    multiplayer.draw(screen);
                else if (showing == Showing::kSetup)
                    setup.draw(screen);
                else if (showing == Showing::kGalaxy) {
                    galaxy.draw(screen);
                    gameMenu.draw(screen);
                } else if (showing == Showing::kSystem) {
                    systemScreen.draw(screen);
                    galaxy.drawStrip(screen);
                    gameMenu.draw(screen);
                } else
                    empires.draw(screen);
                redraw = false;
            }
            if (virtualCursor != input.virtualPointer()) {
                virtualCursor = input.virtualPointer();
                _sys.setMouseCursorVisible(!virtualCursor);
            }
            if (virtualCursor) {
                presentation = screen;
                input.drawPointer(presentation);
                _sys.updateScreen(presentation);
            } else {
                _sys.updateScreen(screen);
            }
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    ZipArchive _stbof;
    Lexicon _lexicon;
    GameOptions _options; // from Stbof.ini, and written back to it when accepted
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a BotfEngine to run one.
 */
// The CD's files a minimum install leaves on it: music.snd at its top, and
// in its language folder the movies and the end-of-game narration
// (docs/engines/botf/systems/game-files.md). The rest of the CD is the
// install's own files again, and its installer.
bool isBotfCd(const std::filesystem::path &dir) {
    return fs::findFile(dir, "music.snd") && !fs::findFile(dir, "trek.exe");
}

bool cdOnlyInLanguage(const std::string &relative) {
    const std::string lower = fs::toLower(relative);
    return relative.find('/') == std::string::npos &&
           (lower.ends_with(".avi") || (lower.ends_with(".wav") && lower.find("eog") != std::string::npos));
}

struct BotfParts {
    std::filesystem::path install;
    std::filesystem::path cd;
};

void addBotfParts(ImportPlan &plan, const BotfParts &parts, const std::string &language) {
    if (!parts.install.empty())
        addFolderToImport(plan, parts.install);
    if (parts.cd.empty())
        return;
    addFolderToImport(plan, parts.cd, {}, {}, [](const std::string &rel) { return fs::toLower(rel) == "music.snd"; });
    if (const auto folder = fs::findDirectory(parts.cd, language))
        addFolderToImport(plan, *folder, language, {}, cdOnlyInLanguage);
}

void noteBotfImport(ImportPlan &plan) {
    const auto has = [&](const auto &test) { return std::any_of(plan.files.begin(), plan.files.end(), test); };
    plan.notes.clear();
    plan.incomplete.clear();
    if (!has([](const ImportPlan::File &f) { return fs::toLower(f.to) == "stbof.res"; })) {
        plan.notes.push_back("The installed game isn't here: install it with its own setup, then add its folder "
                             "(the one with trek.exe). Reluva doesn't install it from the CD.");
        plan.incomplete = "Add the installed game's folder (the one with trek.exe) to import it.";
    }
    if (!has([](const ImportPlan::File &f) { return fs::toLower(f.to) == "music.snd"; }))
        plan.notes.push_back("Add the CD too (Add CD or Installed Game...) for the music and movies: a minimum "
                             "install leaves them on it, and the game plays silent without them.");
    if (plan.notes.empty())
        plan.notes.push_back("The installed game, and the CD's music and movies: everything the game has.");
}

class BotfMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "botf"; }
    const char *name() const override { return "Star Trek: Birth of the Federation"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == "botf" ? std::vector<std::string>{"trek.exe"} : std::vector<std::string>{};
    }

    // An install and the CD, in `dir` or the folders directly in it.
    BotfParts findParts(const std::filesystem::path &dir) const {
        BotfParts parts;
        std::vector<std::filesystem::path> folders = {dir};
        std::vector<std::filesystem::path> children;
        std::error_code ec;
        for (const auto &entry : std::filesystem::directory_iterator(dir, ec))
            if (entry.is_directory(ec))
                children.push_back(entry.path());
        std::sort(children.begin(), children.end(), [](const auto &a, const auto &b) {
            return fs::windowsNameLess(a.filename().string(), b.filename().string());
        });
        folders.insert(folders.end(), children.begin(), children.end());
        for (const auto &folder : folders) {
            if (parts.install.empty() && !detect(folder).empty())
                parts.install = folder;
            else if (parts.cd.empty() && isBotfCd(folder))
                parts.cd = folder;
        }
        return parts;
    }

    // The CD's folder the install plays in (Stbof.ini's LANGUAGE).
    static std::string language(const BotfParts &parts) {
        return parts.install.empty() ? std::string("ENGLISH") : GameFiles(parts.install).language();
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), kVariants, dir);
        if (found.empty())
            found = detectFromTable(id(), kFallback, dir);
        return found;
    }

    // The version is Stbof.ini's, the one the main menu draws; the
    // language is detection's.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "botf")
            return {};
        const GameFiles files(dir);
        const auto version = files.ini().find("VERSION");
        return {name(), "", version != files.ini().end() ? version->second : "", ""};
    }

    // What the installer copies besides the game
    // (docs/engines/botf/systems/game-files.md).
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != "botf")
            return {};
        return {{"tutor1.pdf", "Tutorial (PDF)", ""}, {"readme.doc", "Readme", ""}};
    }

    // The installer leaves music.snd and the movies on the CD, found where
    // Stbof.ini's CDPATH points or copied beside the game
    // (docs/engines/botf/systems/game-files.md); without them it's silent.
    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != "botf")
            return {};
        const GameFiles files(dir);
        const bool music = files.find("music.snd").has_value();
        const bool movies = files.find("open.avi").has_value();
        if (music && movies)
            return {};
        const std::string what = !music && !movies ? "Its music and movies are"
                                 : !music          ? "Its music is"
                                                   : "Its movies are";
        return what +
               " on the game's CD, and Reluva doesn't find them here or where Stbof.ini's CDPATH says. Copy "
               "music.snd and the CD's " +
               files.language() + " folder into the game's folder to have them.";
    }

    // A minimum install, with the CD's music and movies where the game
    // looks in its own folder; a full install has them already.
    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        const BotfParts parts = findParts(source);
        if (parts.install.empty() && parts.cd.empty())
            return {};
        ImportPlan plan;
        plan.game = DetectedGame{id(), "botf", "Star Trek: Birth of the Federation", "en", "windows"};
        if (!parts.install.empty())
            if (const auto found = detect(parts.install); !found.empty())
                plan.game = found.front();
        addBotfParts(plan, parts, language(parts));
        noteBotfImport(plan);
        plan.addPatchLabel.clear(); // whether 1.0.2 is a patch isn't known
        plan.addFolderLabel = "Add CD or Installed Game...";
        plan.addFolderTooltip = "Copy the game's CD too (or a copy of it), or the folder it was installed to";
        return {plan};
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        BotfParts parts = findParts(file);
        if (parts.install.empty() && parts.cd.empty()) {
            message = "not Birth of the Federation's CD, nor the folder it was installed to";
            return false;
        }
        // The language the install already in the plan says, for a CD added to it.
        std::string language = "ENGLISH";
        for (const ImportPlan::File &f : plan.files)
            if (fs::toLower(f.to) == "stbof.ini")
                language = GameFiles(f.from.parent_path()).language();
        if (!parts.install.empty())
            language = this->language(parts);
        const size_t before = plan.files.size();
        if (!parts.install.empty())
            if (const auto found = detect(parts.install); !found.empty())
                plan.game = found.front();
        addBotfParts(plan, parts, language);
        if (plan.files.size() == before) {
            message = "its files are being copied already";
            return false;
        }
        noteBotfImport(plan);
        return true;
    }

    // The release's files, and stbof.res, the zip the game's screens come from.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        auto checks = releaseChecks(kVariants, kFallback, gameId, dir);
        checks.push_back({"stbof.res", archiveTest<ZipArchive>()});
        return verifyFiles(dir, checks);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "botf";
        // Its Options screen and Stbof.ini hold no keys; strategy play's hotkeys aren't reviewed.
        if (caps.actionBindings)
            caps.nativeControls = NativeControls::kLauncherOnly;
        // The menus and a saved game's galaxy and system screens; no turns are played.
        caps.manualPause = caps.actionBindings;
        caps.maximumSafeFps = caps.actionBindings ? 60 : 0;
        caps.resumeRestriction =
            "Load Game opens a saved game's galaxy and system screens, but turns can't be played yet.";
        if (caps.actionBindings)
            caps.joystickEventMode = JoystickEventMode::kRaw;
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameplayCapabilities(gameId).actionBindings ? interfaceActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<BotfEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::botf

namespace reluva {

const MetaEngine &botfMetaEngine() {
    static const botf::BotfMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
