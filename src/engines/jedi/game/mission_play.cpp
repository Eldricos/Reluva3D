// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/mission_play.h"

#include "engines/jedi/game/extras.h"
#include "engines/jedi/menus/mission_menu.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace reluva::jedi {

namespace {

// How often the clock ticks: the PC's timer counts to 8192 for each.
constexpr double kTicksPerMilli = 1193182.0 / 8192 / 1000;
// The original shows no frame before the display has refreshed twice since the last.
constexpr int kLeastTicks = 2;

// Messages in TEXT.MSG.
constexpr int kHeadMovesOn = 14;
constexpr int kHeadMovesOff = 15;
constexpr int kMountsOff = 23;
constexpr int kMountsOn = 24;
// The first cheats' and the last ones', by their order.
constexpr int kClimbWords = 700;
constexpr int kSuppliesWords = 708;

// The weapon that each number key takes in hand, from 1 (0x2e4b8).
constexpr int kWeapons[] = {0, 1, 2, 3, 4, 5, 7, 6, 8, 9};

/** What the original shows behind its menu: the picture in greys (0x4ead8). */
std::vector<uint8_t> greysOf(const std::vector<uint8_t> &pixels, const Scene &scene) {
    constexpr int kBlack = 63; // up to white, 31 entries before it, in every palette of the game
    std::vector<uint8_t> out;
    out.reserve(pixels.size());
    for (const uint8_t pixel : pixels) {
        const Color c = scene.palette.colors()[pixel];
        // Of the 6 bits a colour has on the card.
        out.push_back(uint8_t(kBlack - ((c.r >> 4) + (c.g >> 3) + (c.b >> 4)) / 2));
    }
    return out;
}

} // namespace

MissionPlay::MissionPlay(System &system, const GameFiles &files, MenuScreen &screen, audio::Mixer *mixer,
                         audio::ImusePlayer &musicPlayer, PlayerFiles &player, Cheats &cheats,
                         const std::map<std::string, std::string> &bindings)
    : _system(system), _files(files), _screen(screen), _musicPlayer(musicPlayer), _player(player), _cheats(cheats),
      _controls(bindings), _sounds(mixer, files), _isSmooth(isSmooth(bindings)) {
}

Error MissionPlay::run(const std::string &level, int number, Difficulty difficulty, Belongings &carried,
                       Outcome &outcome) {
    Scene scene;
    LevelScript script;
    if (Error err = loadMission(_files, level, int(difficulty) + 1, scene, script))
        return err;
    if (Error err = _view.open(_files, _screen.size()))
        return err;
    _dataPad.open(_files, level);
    Mission mission(std::move(scene), script, *this, carried);
    _music.emplace(_musicPlayer, _files, number);
    mission.setCheats(_cheats);
    _view.begin(mission, _player.settings, _isSmooth);
    applySettings(mission);
    _music->setMood(MissionMood::kStalk);
    _view.status().show(_player.settings.statusDisplay);
    _sounds.listenFrom(mission.camera());
    takeScreen();
    outcome = play(mission);
    _music.reset();
    carried = mission.state().carried;
    _system.setRelativeMouse(false);
    if (_changedSettings)
        keepSettings();
    return Error::success();
}

void MissionPlay::applySettings(Mission &mission) {
    const GameSettings &settings = _player.settings;
    _controls.set(settings);
    _sounds.setVolume(settings.soundVolume);
    _view.set(settings);
    _music->setVolume(settings.musicVolume);
    mission.player().setSuperShield(settings.superShield);
    mission.player().setHeadMoves(settings.headMoves);
    mission.weapon().setAutomatic(settings.mountsWeapons);
}

void MissionPlay::keepSettings() {
    if (const Error err = _player.writeSettings())
        _system.showError("Star Wars: Dark Forces", err.message + "\n\nThe settings may be lost.");
    _changedSettings = false;
}

void MissionPlay::turnOver(bool &setting, int onMessage, int offMessage) {
    setting = !setting;
    _changedSettings = true;
    showMessage(setting ? onMessage : offMessage);
}

void MissionPlay::resize(int by) {
    GameSettings &settings = _player.settings;
    settings.screenSize = std::clamp(settings.screenSize + by, 0, GameSettings::kMaxScreenSize);
    _changedSettings = true;
    _view.set(settings);
}

void MissionPlay::obey(Control control, Mission &mission) {
    GameSettings &settings = _player.settings;
    if (control >= Control::kWeapon1 && control <= Control::kWeapon10)
        return mission.wield(kWeapons[int(control) - int(Control::kWeapon1)]);
    switch (control) {
    case Control::kGoggles:
        return mission.gear().switchGoggles();
    case Control::kCleats:
        return mission.gear().switchCleats();
    case Control::kMask:
        return mission.gear().switchMask();
    case Control::kHeadlight:
        return mission.gear().switchHeadlight();
    case Control::kHeadMoves:
        turnOver(settings.headMoves, kHeadMovesOn, kHeadMovesOff);
        return mission.player().setHeadMoves(settings.headMoves);
    case Control::kStatusDisplay:
        settings.statusDisplay = !settings.statusDisplay;
        _changedSettings = true;
        return _view.status().slide(settings.statusDisplay);
    case Control::kStowWeapon:
        return mission.weapon().stow();
    case Control::kPreviousWeapon:
        return mission.weapon().chooseNext(false);
    case Control::kNextWeapon:
        return mission.weapon().chooseNext(true);
    case Control::kLastWeapon:
        return mission.weapon().choose(Weapon::kLast);
    case Control::kMountWeapons:
        turnOver(settings.mountsWeapons, kMountsOn, kMountsOff);
        return mission.weapon().setAutomatic(settings.mountsWeapons);
    case Control::kMap:
        return _view.map().toggle(mission);
    case Control::kMapLayers:
        if (_view.map().isShown())
            showMessage(_view.map().toggleLayers());
        return;
    case Control::kLayerUp:
    case Control::kLayerDown:
        if (_view.map().isShown())
            showMessage(_view.map().changeLayer(control == Control::kLayerUp ? 1 : -1));
        return;
    case Control::kSmallerScreen:
        return resize(1);
    case Control::kLargerScreen:
        return resize(-1);
    default:
        return;
    }
}

void MissionPlay::cheat(Cheat cheat, Mission &mission) {
    if (cheat >= Cheat::kFirstMission && cheat < Cheat::kFinish) {
        _other = int(cheat) - int(Cheat::kFirstMission) + 1;
        _cheated = Outcome::kOther;
    } else if (cheat == Cheat::kFinish) {
        _cheated = Outcome::kDone;
    } else if (cheat == Cheat::kGoToMap) {
        const Automap &map = _view.map();
        if (!mission.putOnFloor(map.middle(), map.showsAllLayers() ? std::nullopt : std::optional(map.layer())))
            _view.words().show("Sector Not Found", _clock);
    } else {
        mission.cheat(cheat);
        _cheats = mission.state().cheats;
        if (cheat != Cheat::kMap && cheat != Cheat::kPlace)
            showMessage(cheat >= Cheat::kSupplies ? kSuppliesWords + int(cheat) - int(Cheat::kSupplies)
                                                  : kClimbWords + int(cheat) - int(Cheat::kClimb));
    }
}

// 0x10bd1
MissionPlay::Outcome MissionPlay::play(Mission &mission) {
    uint64_t started = _screen.now(); // when the clock was at 0, had it never stood still
    int length = kLeastTicks;         // of the last frame
    uint64_t lastShown = 0;
    while (true) {
        bool asksMenu = false;
        bool opensDataPad = false;
        bool startsAgain = false;
        for (Event event; _screen.poll(event);) {
            const bool isPressed = event.type == EventType::kKeyDown;
            if (isPressed && _codes.isListening()) {
                if (const std::optional<Cheat> heard = event.repeat ? std::nullopt : _codes.hear(event.key))
                    cheat(*heard, mission);
                continue;
            }
            _controls.handle(event);
            if (!isPressed || event.repeat)
                continue;
            _codes.hear(event.key);
            startsAgain |= event.key == key::kSpace;
        }
        GamepadState pad;
        const bool hasPad = _system.readGamepad(pad);
        _controls.read(hasPad ? &pad : nullptr, _clock);
        for (const Control control : _controls.takeCommands()) {
            obey(control, mission);
            opensDataPad |= control == Control::kDataPad;
            asksMenu |= control == Control::kMenu;
        }
        // 0x2f010
        if (mission.state().dead) {
            if ((startsAgain || std::exchange(asksMenu, false)) && !mission.startAgain())
                return Outcome::kDied;
        }
        if (_screen.left())
            return Outcome::kLeft;
        if (_cheated)
            return *_cheated;
        if (asksMenu || opensDataPad) {
            const uint64_t opened = _screen.now();
            if (opensDataPad)
                openDataPad(mission);
            if (Outcome outcome{}; asksMenu && !askMenu(mission, outcome))
                return outcome;
            if (_screen.left())
                return Outcome::kLeft;
            started += _screen.now() - opened;
        }

        const double time = double(_screen.now() - started) * kTicksPerMilli;
        const auto clock = uint32_t(time);
        const bool isDue = clock >= _clock + kLeastTicks;
        if (isDue) {
            length = int(clock - _clock);
            _clock = clock;
            runFrame(mission, length);
        }
        const uint64_t now = _screen.now();
        if (_isSmooth && _clock > 0 && now != lastShown) {
            // Everything is shown as it was the shortest frame ago, which is
            // always between the last two.
            lastShown = now;
            _view.drawBetween(mission, std::clamp(1 - (_clock + kLeastTicks - time) / length, 0.0, 1.0));
            _screen.presentWhole(_view.picture());
        } else if (_isSmooth) {
            _system.delayMillis(1);
        } else if (isDue) {
            _screen.presentWhole(_view.picture());
        } else {
            _screen.wait();
        }
    }
}

void MissionPlay::runFrame(Mission &mission, int ticks) {
    const Automap::Controls onMap = _controls.mapControls();
    mission.run(_controls.take(!_view.map().isShown() || !onMap.isLoose), ticks);
    _sounds.listenFrom(mission.camera());
    if (_isSmooth)
        _view.take(mission, onMap);
    else
        _view.draw(mission, onMap);
    if (_view.hasNewColors())
        _screen.useColors(_view.colors());
}

void MissionPlay::takeScreen() {
    _screen.useColors(_view.colors());
    _screen.showPointer(false);
    _system.setRelativeMouse(true);
}

void MissionPlay::beginMenu() {
    _sounds.pause(true);
    _music->pause(true);
    _system.setRelativeMouse(false);
    _screen.useColors();
    _screen.showPointer(true);
}

void MissionPlay::endMenu() {
    takeScreen();
    _sounds.pause(false);
    _music->pause(false);
}

// 0x19f88
void MissionPlay::openDataPad(Mission &mission) {
    beginMenu();
    DataPad(_screen, _dataPad, mission, _view.map()).run();
    _controls.release();
    endMenu();
}

bool MissionPlay::askMenu(Mission &mission, Outcome &outcome) {
    beginMenu();
    _screen.setBackdrop(greysOf(_view.picture().pixels, mission.scene()));
    bool changed = false;
    const MissionWish wish = MissionMenu(_screen, mission.state().complete).ask(_player.settings, changed);
    _screen.setBackdrop({});
    if (changed) {
        keepSettings();
        applySettings(mission);
        _view.status().show(_player.settings.statusDisplay);
    }
    // What was let go of meanwhile went to the menu.
    _controls.release();
    if (_screen.left() || wish == MissionWish::kQuit)
        outcome = Outcome::kLeft;
    else if (wish == MissionWish::kFinish)
        outcome = Outcome::kDone;
    else if (wish == MissionWish::kAbort)
        outcome = Outcome::kGivenUp;
    else {
        endMenu();
        return true;
    }
    return false;
}

} // namespace reluva::jedi
