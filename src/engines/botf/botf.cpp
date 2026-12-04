// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Birth of the Federation: the engine's MetaEngine (its name, the
// releases it recognises, making an Engine to run one) and its Engine,
// which so far runs the main menu and its screens (the options, loading and
// saving, the Hall of Fame, multiplayer setup) and the start of a new game: the game setup screen, then the empire selection screen
// (docs/engines/botf/systems/screens.md).

#include "common/zip.h"
#include "common/input_actions.h"
#include <cmath>
#include <deque>
#include "engines/botf/formats/lexicon.h"
#include "engines/botf/game_files.h"
#include "engines/botf/menu_audio.h"
#include "engines/botf/ui/assets.h"
#include "engines/botf/ui/empire_screen.h"
#include "engines/botf/ui/fame_screen.h"
#include "engines/botf/ui/load_save_screen.h"
#include "engines/botf/ui/main_menu.h"
#include "engines/botf/ui/multiplayer_screen.h"
#include "engines/botf/ui/options_screen.h"
#include "engines/botf/ui/setup_screen.h"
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
    // stbof.res as on the CD's GERMAN folder; german.snd isn't hashed yet.
    {"botf",
     "Star Trek: Birth of the Federation",
     "de",
     "windows",
     {{"stbof.res", "21df64c3479690c70f50bfc0bed3792b", 79385299}, {"german.snd", "", -1}}},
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

// These are interface actions, not commands for unimplemented strategy play.
std::vector<InputAction> interfaceActions() {
    return {{"left", "Pointer left", "interface", {"axis:0-"}, true},
            {"right", "Pointer right", "interface", {"axis:0+"}, true},
            {"up", "Pointer up", "interface", {"axis:1-"}, true},
            {"down", "Pointer down", "interface", {"axis:1+"}, true},
            {"select", "Select / drag", "interface", {"pad:GamepadFaceDown"}, false},
            {"accept", "Accept dialog", "interface", {"pad:GamepadStart"}, false},
            {"cancel", "Cancel dialog", "interface", {"pad:GamepadFaceRight"}, false},
            {"next_field", "Next text field", "interface", {"pad:GamepadR1"}, false}};
}

class InterfaceInput {
public:
    explicit InterfaceInput(const std::map<std::string, std::string> &settings) {
        auto actions = interfaceActions();
        for (auto &action : actions) {
            action.exclusive = true;
            const auto it = settings.find("binding." + action.context + "." + action.id);
            if (it != settings.end()) {
                const auto tokens = input::bindings(it->second);
                _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
            }
        }
        _resolver.configure(actions, settings);
        _resolver.setContext("interface");
    }

    // Native pointer coordinates always take precedence when the mouse moves.
    void event(const Event &ev, bool textEntry) {
        if (!textEntry || (ev.type != EventType::kKeyDown && ev.type != EventType::kKeyUp))
            _resolver.event(ev);
        if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
            _x = std::clamp(float(ev.mouseX), 0.0f, float(kScreenW - 1));
            _y = std::clamp(float(ev.mouseY), 0.0f, float(kScreenH - 1));
            _virtualPointer = false;
        }
    }

    bool reserves(const Event &ev, bool textEntry) const {
        if (!textEntry && (ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp))
            return ev.key != key::kEscape && input::reservesNativeKey(_reserved, ev.key);
        if (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
            const char *token = ev.button == MouseButton::kLeft ? "mouse:left" :
                                ev.button == MouseButton::kRight ? "mouse:right" :
                                ev.button == MouseButton::kMiddle ? "mouse:middle" : "";
            return input::reservesNativeBinding(_reserved, token, {});
        }
        if (ev.type == EventType::kMouseWheel && ev.wheelY != 0)
            return input::reservesNativeBinding(_reserved, ev.wheelY > 0 ? "wheel:up" : "wheel:down", {});
        return false;
    }

    void reset() {
        _resolver.clear();
        _armed = false;
        _heldSelect = false;
        for (bool &held : _heldKeys)
            held = false;
        _last = 0;
    }

    void sample(System &sys, std::deque<Event> &events, bool dialog, bool fields, bool nativeDown) {
        const uint64_t now = sys.getMillis();
        const float dt = _last ? std::min(.05f, float(now - _last) / 1000.0f) : 0;
        _last = now;
        input::BindingAliases aliases;
        if (sys.normalizedJoystickEvents())
            for (int player = 0; player < 2; ++player)
                input::addNormalizedEventAliases(aliases, player);
        _resolver.setBindingAliases(aliases);
        for (int player = 0; player < 2; ++player) {
            GamepadState pad;
            _resolver.controller(player, sys.readGamepad(player, pad) ? &pad : nullptr);
        }
        bool neutral = true;
        for (const auto &a : interfaceActions())
            neutral &= std::abs(_resolver.value(a.id)) < .05f;
        if (!_armed)
            _armed = neutral;
        auto value = [&](const char *id) {
            return _armed ? std::clamp(std::abs(_resolver.value(id)), 0.0f, 1.0f) : 0.0f;
        };
        const float dx = 500 * dt * (value("right") - value("left"));
        const float dy = 500 * dt * (value("down") - value("up"));
        if ((dx || dy) && !nativeDown) {
            _virtualPointer = true;
            _x = std::clamp(_x + dx, 0.0f, float(kScreenW - 1));
            _y = std::clamp(_y + dy, 0.0f, float(kScreenH - 1));
            events.push_back(pointerEvent(EventType::kMouseMove));
        }
        const bool select = value("select") != 0;
        if (!nativeDown && select != _heldSelect) {
            _virtualPointer = true;
            Event ev = pointerEvent(select ? EventType::kMouseDown : EventType::kMouseUp);
            ev.button = MouseButton::kLeft;
            ev.clicks = 1;
            events.push_back(ev);
            _heldSelect = select;
        }
        const char *ids[] = {"accept", "cancel", "next_field"};
        const uint32_t keys[] = {key::kReturn, key::kEscape, key::kTab};
        for (int i = 0; i < 3; ++i) {
            const bool down = value(ids[i]) != 0;
            if (down && !_heldKeys[i] && !nativeDown && !_heldSelect && ((i < 2 && dialog) || (i == 2 && fields))) {
                Event ev;
                ev.type = EventType::kKeyDown;
                ev.key = keys[i];
                events.push_back(ev);
            }
            _heldKeys[i] = down;
        }
        _resolver.beginFrame();
    }

    bool virtualPointer() const { return _virtualPointer; }
    bool heldSelect() const { return _heldSelect; }
    // Draw onto a presentation copy so moving the marker cannot damage the
    // cached menu or leave trails. The system cursor is hidden in this mode.
    void drawPointer(Surface &screen) const {
        for (int y = 0; y < 15; ++y)
            for (int x = 0; x <= y / 2; ++x) {
                const int px = int(_x) + x;
                const int py = int(_y) + y;
                if (px >= screen.w || py >= screen.h)
                    continue;
                uint8_t *p = screen.row(py) + 4 * px;
                const uint8_t c = (x == 0 || x == y / 2 || y == 14) ? 0 : 255;
                p[0] = p[1] = p[2] = c;
                p[3] = 255;
            }
    }

private:
    Event pointerEvent(EventType type) const {
        Event ev;
        ev.type = type;
        ev.mouseX = int(_x);
        ev.mouseY = int(_y);
        return ev;
    }
    input::Resolver _resolver;
    std::vector<std::string> _reserved;
    float _x = kScreenW / 2.0f;
    float _y = kScreenH / 2.0f;
    bool _virtualPointer = false;
    bool _armed = false;
    bool _heldSelect = false;
    bool _heldKeys[3] = {};
    uint64_t _last = 0;
};

// Whether the install has an autosave Continue can go on from: auto.sav
// (any case) holding a saved game, not a fresh install's empty file.
// Without it the game's Continue is dimmed; last.sav makes no difference
// (the user, in the game).
bool hasAutosave(const std::filesystem::path &dir) {
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
        std::string name = entry.path().filename().string();
        for (char &c : name)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        SaveSummary save;
        if (name == "auto.sav" && !readSaveSummary(entry.path(), save))
            return true;
    }
    return false;
}

// The saved games in the install's slots, game0.sav to game11.sav (any
// case). Only the install's own: the CD has the tutorials' saves too, but a
// slot emptied in the install should stay empty. A save that can't be read
// shows as an empty slot.
LoadSaveScreen::Slots findSaves(const std::filesystem::path &dir) {
    LoadSaveScreen::Slots slots;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
        std::string name = entry.path().filename().string();
        for (char &c : name)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        for (int i = 0; i < LoadSaveScreen::kSlots; ++i)
            if (name == "game" + std::to_string(i) + ".sav") {
                SaveSummary save;
                if (!readSaveSummary(entry.path(), save))
                    slots[size_t(i)] = save;
            }
    }
    return slots;
}

// The opening movie, as the game plays it before the main menu: the
// CD's open.avi (Cinepak, 800x300, no sound), in the middle of the 800x600
// screen, with the install's intro.wav as its sound (the same 75 seconds);
// a key or a click skips it. Stbof.ini's MOVIEON=OFF leaves it out
// (docs/engines/botf/systems/movies.md). False if the window was closed.
bool playOpening(System &sys, const GameFiles &files, audio::Mixer *mixer) {
    if (auto it = files.ini().find("MOVIEON"); it != files.ini().end() && it->second == "OFF")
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

// Sets `values` in the install's Stbof.ini, as the game does when the
// options or a new game's setup are accepted; without the file, nothing.
void writeStbofIni(const GameFiles &files, const std::map<std::string, std::string> &values) {
    if (!files.iniPath())
        return;
    std::string text;
    {
        std::ifstream in(*files.iniPath(), std::ios::binary);
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    const std::string updated = updateStbofIni(text, values);
    if (updated != text)
        std::ofstream(*files.iniPath(), std::ios::binary).write(updated.data(), std::streamsize(updated.size()));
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
 * The game running: the main menu, its options, Load Game and Hall of Fame
 * screens, and
 * from its New Single Player Game the game setup screen, then the empire
 * selection screen. There's no game to start or load yet, so the empire
 * screen's Accept and Load Game's come back to the main menu.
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
        _options = optionsFromIni(files.ini());
        // A new game's setup starts from the last one: Stbof.ini's, then the
        // last accepted.
        GameSetup lastSetup = setupFromIni(files.ini());
        Assets assets(_stbof);
        MainMenu menu(assets, _lexicon);
        OptionsScreen options(assets, _lexicon);
        LoadSaveScreen loading(assets, _lexicon);
        FameScreen fame(assets, _lexicon);
        MultiplayerScreen multiplayer(assets, _lexicon);
        SetupScreen setup(assets, _lexicon);
        EmpireScreen empires(assets, _lexicon);
        if (Error err = menu.load())
            return err;
        if (auto it = files.ini().find("VERSION"); it != files.ini().end())
            menu.setVersion(it->second);
        menu.setGameInProgress(false, hasAutosave(_target.path));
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
        audio.open(files);
        audio.setMovieVolume(_options);
        if (!playOpening(_sys, files, audio.mixer()))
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
        enum class Showing { kMenu, kOptions, kLoad, kFame, kMultiplayer, kSetup, kEmpires };
        Showing showing = Showing::kMenu;
        Showing shown = showing; // before the event
        bool redraw = true;
        bool cursorShown = true;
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
            nativeDown = false;
            redraw = true;
        };
        while (true) {
            Event ev;
            std::deque<Event> mapped;
            bool sampled = false;
            while (true) {
                if (_sys.pollEvent(ev)) {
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
                            continue;
                        }
                        if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) {
                            if (input.heldSelect()) {
                                cancelPointer();
                                input.reset();
                            }
                            nativeDown = true;
                        }
                        if (ev.type == EventType::kMouseUp && ev.button == MouseButton::kLeft) {
                            if (!nativeDown)
                                continue;
                            nativeDown = false;
                        }
                        input.event(ev, textEntry);
                    }
                } else {
                    if (!sampled) {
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
                    // Esc on the main menu leaves, as its Quit Game does: a
                    // convenience the game hasn't got.
                    if (ev.type == EventType::kKeyDown && ev.key == key::kEscape)
                        return Error::success();
                    const MainMenu::Choice c = menu.handle(ev);
                    // Continue would load the autosave, but saved games can't
                    // be loaded yet: it stays on the main menu.
                    if (c == MainMenu::Choice::kQuit)
                        return Error::success();
                    if (c == MainMenu::Choice::kNewSinglePlayer) {
                        setup.setup() = lastSetup;
                        preferencesToSetup(_options, setup.setup());
                        showing = Showing::kSetup;
                        audio.play(MenuAudio::Move::kToSetup);
                    }
                    if (c == MainMenu::Choice::kLoadGame) {
                        loading.open(findSaves(_target.path), LoadSaveScreen::Mode::kLoad);
                        showing = Showing::kLoad;
                        audio.play(MenuAudio::Move::kToLoad);
                    }
                    // Only with a game in progress, which there can't be yet:
                    // its description would be the last empire chosen's, at
                    // its first turn, in the last setup's galaxy.
                    if (c == MainMenu::Choice::kSaveGame) {
                        loading.open(findSaves(_target.path), LoadSaveScreen::Mode::kSave,
                                     saveDescription(_lexicon, std::max(empires.chosen(), 0), 0, lastSetup.galaxySize,
                                                     lastSetup.galaxyShape),
                                     std::max(empires.chosen(), 0));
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
                        writeStbofIni(files, optionsIniValues(_options));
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
                    // Nothing is saved or loaded yet: there's no game.
                    if (loading.handle(ev) != LoadSaveScreen::Result::kOpen) {
                        _sys.setTextInput(false);
                        showing = Showing::kMenu;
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
                        writeStbofIni(files, values);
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
                    cancelPointer();
                    input.reset();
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
            if ((showing == Showing::kMenu && menu.pulsing()) || (showing == Showing::kEmpires && empires.pulsing()))
                redraw = true;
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
                else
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
    GameOptions _options; // from Stbof.ini; changes aren't written back yet
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a BotfEngine to run one.
 */
class BotfMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "botf"; }
    const char *name() const override { return "Star Trek: Birth of the Federation"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), kVariants, dir);
        if (found.empty())
            found = detectFromTable(id(), kFallback, dir);
        return found;
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "botf";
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
