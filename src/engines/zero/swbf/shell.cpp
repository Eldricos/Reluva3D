// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/shell.h"

#include "common/fs.h"
#include "common/log.h"
#include "engines/zero/formats/texts.h"
#include "engines/zero/interface/functions.h"

#include <algorithm>
#include <utility>

namespace reluva::zero::swbf {

namespace {

constexpr const char *kShellFile = "shell/eng/shell.lvl";
constexpr const char *kFirstScript = "shell_interface";
constexpr const char *kBattleFile = "common.lvl";
constexpr const char *kBattleScript = "game_interface";
constexpr float kLoudest = 10; // of a volume the player sets
constexpr float kCursorSize = 32;

// The keys that do something in the menus (0x6f9f50, 0x6fa828).
struct MenuKey {
    uint32_t key;
    MenuInput input;
};
constexpr MenuKey kMenuKeys[] = {
    {key::kReturn, MenuInput::kAccept},
    {key::kKpEnter, MenuInput::kAccept},
    {key::kEscape, MenuInput::kStart},
    {key::kEscape, MenuInput::kBack},
    {'1', MenuInput::kMisc},
    {'2', MenuInput::kMisc2},
    {'3', MenuInput::kLeftTrigger},
    {'4', MenuInput::kRightTrigger},
    {key::kBackspace, MenuInput::kSelect},
    {'m', MenuInput::kSelect},
    {key::kSpace, MenuInput::kMisc},
    {'w', MenuInput::kUp},
    {key::kUp, MenuInput::kUp},
    {'s', MenuInput::kDown},
    {key::kDown, MenuInput::kDown},
    {'a', MenuInput::kLeft},
    {key::kLeft, MenuInput::kLeft},
    {'d', MenuInput::kRight},
    {key::kRight, MenuInput::kRight},
};

size_t fileNumber(const Catalog &catalog, const std::string &wanted) {
    for (size_t i = 0; i < catalog.files().size(); ++i)
        if (fs::toLower(fs::normalizeDosPath(catalog.files()[i])) == wanted)
            return i;
    return 0;
}

} // namespace

Shell::Shell(gfx::Renderer3D &renderer, audio::Mixer &mixer, const Catalog &catalog, ShellState state, Place place)
    : _renderer(renderer), _catalog(catalog), _place(place),
      _file(fileNumber(catalog, place == Place::kMenus ? kShellFile : kBattleFile)), _fonts(catalog, _file),
      _assets(renderer, catalog), _painter(renderer, _assets, catalog, _file), _sounds(mixer), _films(renderer, mixer),
      _state(std::move(state)) {
    _state.width = float(kShellWidth);
    _state.height = float(kShellHeight);
    _state.battle = {};
    _state.battle.on = place == Place::kBattle;
    // Those of the state before are the same.
    _state.texts.clear();
    for (const CatalogEntry &entry : catalog.entries()) {
        LoadedChunk chunk;
        if (entry.tag != tag("Locl") || catalog.load(entry, chunk))
            continue;
        Localization texts;
        if (readLocalization(chunk.chunk(), texts))
            continue;
        if (_state.language.empty())
            _state.language = texts.language;
        for (auto &[key, text] : texts.texts)
            _state.texts.try_emplace(key, std::move(text));
    }
    learnSounds();
    addFunctions();
}

Shell::~Shell() = default;

ShellState Shell::leave() {
    _state.entering = false;
    _state.soon.clear();
    _state.missions.clear();
    _state.pressed.clear();
    return std::move(_state);
}

void Shell::learnSounds() {
    // The shared buses and sounds are in the file all the game has open.
    for (const std::string file : {"core.lvl", "sound/shell.lvl", kShellFile}) {
        const size_t number = fileNumber(_catalog, file);
        for (const CatalogEntry &entry : _catalog.entries()) {
            const bool films = entry.tag == tag("mcfg");
            LoadedChunk chunk;
            ConfigItem settings;
            if (entry.file != number || (!films && entry.tag != tag("snd_")) || _catalog.load(entry, chunk) ||
                readConfig(chunk.chunk(), settings))
                continue;
            if (films)
                _films.learn(settings);
            else
                _sounds.learn(settings);
        }
    }
}

bool Shell::doFile(const std::string &name) {
    const CatalogEntry *entry = _catalog.find(tag("scr_"), name, _file);
    LoadedChunk chunk;
    if (!entry || _catalog.load(*entry, chunk)) {
        log::warning("There's no script %s", name.c_str());
        return false;
    }
    const Error err = _host.run(chunk.chunk());
    _host.collect();
    return !err;
}

void Shell::readDataFile(const std::string &name) {
    // Everything's found through the catalog; only sounds need their file.
    const std::string wanted = fs::toLower(fs::normalizeDosPath(name));
    if (!wanted.starts_with("sound/") || !_dataFiles.insert(wanted).second)
        return;
    for (const std::string &file : {wanted, std::string("sound/common.bnk")}) {
        const auto path = fs::findFile(_state.data, file);
        if (Error err = path ? _sounds.addPacks(*path) : Error::fail("There's no file " + file))
            log::warning("%s", err.message.c_str());
    }
}

void Shell::addFunctions() {
    addInterfaceFunctions(_host, {_screens, _fonts, [this](const std::string &key) { return _state.localize(key); },
                                  _state.width, _state.height});
    addTextFunctions(_host, _state);
    addSaveFunctions(_host, _state);
    addOptionFunctions(_host, _state);
    addControlFunctions(_host, _state);
    addMissionFunctions(_host, _state);
    addBattleFunctions(_host, _state, _screens);
    addNetworkFunctions(_host, _state);
    addMediaFunctions(_host, _state, _sounds, _films);
    _host.add("ScriptCB_DoFile", [this](const ScriptArgs &args) -> ScriptResults {
        doFile(args.text(0));
        return {};
    });
    for (const char *name : {"ReadDataFile", "ReadDataFileInGame", "ScriptCB_ReadDataFile"})
        _host.add(name, [this](const ScriptArgs &args) -> ScriptResults {
            readDataFile(args.text(0));
            return {};
        });
    _host.add("ScriptCB_IsFileExist", [this](const ScriptArgs &args) -> ScriptResults {
        return {fs::findFile(_state.data, fs::normalizeDosPath(args.text(0))) ? 1 : 0};
    });
    _host.add("ScriptCB_srand", [this](const ScriptArgs &args) -> ScriptResults {
        _host.seedRandom(args.isNumber(0) ? uint32_t(int64_t(args.number(0))) : uint32_t(_state.seconds * 1000));
        return {};
    });
    // A television's, a second player's, or a mission's: nothing here.
    for (const char *name :
         {"IsPAL", "IsHorizontalSplitScreen", "SetIFScreenViewport", "UpdateScreen", "SetAutoAcquireControllers",
          "UnbindController", "SetIgnoreControllerRemoval", "Freecamera", "ShouldShowDemoPostscreen"})
        addAnswer(_host, ("ScriptCB_" + std::string(name)).c_str(), {});
}

Error Shell::start() {
    const char *script = _place == Place::kMenus ? kFirstScript : kBattleScript;
    // The menus' scripts read their sounds themselves; a battle's take them to be there.
    if (_place == Place::kBattle)
        readDataFile("sound\\shell.lvl");
    // Without it they offer what's for the game's makers (0x55b8a5, 0x55db89).
    _host.setGlobal("gFinalBuild", 1);
    if (!doFile(script))
        return Error::fail("The menus' scripts didn't run: " +
                           (problems().empty() ? std::string(script) + " isn't there" : *problems().begin()));
    return Error::success();
}

void Shell::handle(const Event &event) {
    const auto hold = [this](ControlCode code, bool down) {
        std::erase(_state.pressed, code);
        if (down && code != kNoControl)
            _state.pressed.push_back(code);
    };
    switch (event.type) {
    case EventType::kKeyDown:
        if (event.repeat)
            break;
        hold(controlOfKey(event.key), true);
        for (const MenuKey &k : kMenuKeys)
            if (k.key == event.key)
                _screens.press(k.input);
        // These are typed too, as the rest of the text is; the scripts know Enter as a new line.
        if (event.key == key::kBackspace || event.key == key::kEscape)
            _screens.type(char(event.key));
        else if (event.key == key::kReturn)
            _screens.type('\n');
        break;
    case EventType::kKeyUp:
        hold(controlOfKey(event.key), false);
        for (const MenuKey &k : kMenuKeys)
            if (k.key == event.key)
                _screens.release(k.input);
        break;
    case EventType::kTextInput:
        for (const char16_t c : toUtf16(event.text))
            if (c >= 32 && c < 256)
                _screens.type(char(uint8_t(c)));
        break;
    case EventType::kMouseMove:
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        _state.pointer = {event.mouseX, event.mouseY};
        _screens.moveMouse(event.mouseX, event.mouseY);
        if (event.type == EventType::kMouseMove)
            break;
        const bool down = event.type == EventType::kMouseDown;
        const int button = event.button == MouseButton::kLeft ? 0 : event.button == MouseButton::kRight ? 1 : 2;
        hold(controlOfButton(event.button), down);
        constexpr MenuInput kButtons[] = {MenuInput::kAccept, MenuInput::kMisc, MenuInput::kLeftTrigger};
        if (down)
            _screens.press(kButtons[button]);
        break;
    }
    case EventType::kMouseWheel:
        if (event.wheelY != 0) {
            const MenuInput way = event.wheelY > 0 ? MenuInput::kUp : MenuInput::kDown;
            _screens.press(way);
            _screens.release(way);
            _wheel = controlOfWheel(event.wheelY > 0);
            hold(_wheel, true);
        }
        break;
    case EventType::kFocusLost:
        // What's let go of meanwhile isn't told.
        _state.pressed.clear();
        for (const MenuKey &k : kMenuKeys)
            _screens.release(k.input);
        break;
    default:
        break;
    }
}

void Shell::update(float seconds) {
    _state.seconds += double(seconds);
    for (const auto &task : std::exchange(_state.soon, {}))
        task();
    _screens.update(seconds);
    // The wheel can't be held.
    std::erase(_state.pressed, _wheel);
    const Profile &player = _state.player();
    _sounds.setVolumes(float(player.music) / kLoudest, float(player.effects) / kLoudest, float(player.voice) / kLoudest,
                       float(player.master) / kLoudest);
    _sounds.update(seconds);
    _films.update(seconds, _state.filmBus.empty() ? 1 : _sounds.busGain(_state.filmBus));
}

Error Shell::draw() {
    _renderer.beginFrame(gfx::identity(), {}, {0, 0, 0});
    const Error err = drawOver();
    _renderer.endFrame(nullptr);
    return err;
}

Error Shell::drawOver() {
    _painter.begin();
    _films.draw(_painter);
    for (const InterfaceObject *object : _screens.shown())
        _painter.add(*object);
    if (_state.cursor) {
        const auto x = float(_state.pointer[0]);
        const auto y = float(_state.pointer[1]);
        _painter.addPicture("mousecursor", {x, y, x + kCursorSize, y + kCursorSize}, {255, 255, 255, 255});
    }
    return _painter.end();
}

} // namespace reluva::zero::swbf
