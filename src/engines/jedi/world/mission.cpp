// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/mission.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace reluva::jedi {

namespace {

// The most a frame counts for, however long it was: a quarter of a second.
constexpr Fixed kLongestFrame = kOne / 4;

// How much less each flash of colour is with each tick (0x1efb0).
constexpr Fixed kRedFades = 0x1999;
constexpr Fixed kGreenFades = 0x3333;
constexpr Fixed kBlueFades = 0x9999;

// Messages in TEXT.MSG.
constexpr int kMissionComplete = 461;
constexpr int kPressEscape = 462;
constexpr uint32_t kToPressEscape = 0x246;
constexpr uint32_t kToSayAgain = 0x1111;

constexpr int kLeastSupplies = 100; // of energy, shields and health, as a mission starts (0x29594)
constexpr int kBrightest = 31;

// 0x29a10
void takeGear(MissionState &state) {
    Belongings &has = state.carried;
    state.taken = has;
    has.things.fill(false);
    std::fill_n(has.supplies.begin(), size_t(Supply::kShields), 0);
    has.weapon = Weapon::kFist;
}

// 0x29594, 0x2f678
MissionState stateFor(const Scene &scene, const Belongings &carried) {
    MissionState state;
    state.object = scene.start.object;
    state.carried = carried;
    Belongings &has = state.carried;
    for (const Thing thing : {Thing::kRedKey, Thing::kYellowKey, Thing::kBlueKey})
        has.things[size_t(thing)] = false;
    if (has.weapon < 0 || has.weapon >= Weapon::kKinds) // in a damaged file of agents
        has.weapon = Weapon::kFist;
    has.set(Supply::kShields, std::max(has.count(Supply::kShields), kLeastSupplies));
    has.set(Supply::kHealth, Belongings::kFullHealth);
    has.set(Supply::kBattery, Belongings::kFullBattery);
    has.highestWeapon = std::max(has.highestWeapon, has.weapon);
    if (scene.takesGear)
        takeGear(state);
    return state;
}

} // namespace

Mission::Mission(Scene scene, const LevelScript &script, MissionHost &host, const Belongings &carried)
    : _scene(std::move(scene)), _host(host), _state(stateFor(_scene, carried)), _machinery(_scene, _state, host),
      _stage{_scene, _machinery, _state, host}, _player(_scene, _machinery, _state, host), _animations(_stage),
      _blasts(_stage, _animations), _shots(_stage, _animations, _blasts), _weapon(_stage, _shots), _gear(_stage),
      _items(_stage, _animations,
             {[this] { _gear.protect(); }, [this] { _weapon.charge(); },
              [this] {
                  _player.revive(Belongings::kMostShields);
                  _state.dead = false;
              },
              [this] { _weapon.showAgain(); }}),
      _actors(_stage, {_animations, _shots, _blasts, _items}),
      _loners(_stage, {_animations, _shots, _blasts, _items}, _actors), _flights(_stage), _drifters(_stage) {
    _stage.tell = [this](int object, const Notice &notice) { return tell(object, notice); };
    _stage.remove = [this](int object) {
        _animations.forget(object);
        _drifters.forget(object);
        // A land mine is both of these.
        _shots.forget(object);
        _actors.forget(object);
        _loners.forget(object);
        _scene.removeObject(object);
    };
    _player.onTouch([this](int object) { _items.take(object); });
    _machinery.onObjects([this](int sector, MachineMessage message) {
        if (message == MachineMessage::kWakeUp)
            _flights.wake(sector);
        else
            _loners.turnOn(sector, message == MachineMessage::kMasterOn);
    });
    _blasts.onMine([this](int object, int ticks) { _shots.light(object, ticks); });
    _state.secrets = int(std::ranges::count_if(
        _scene.sectors, [](const SceneSector &sector) { return (sector.flags[0] & Level::kSectorSecret) != 0; }));
    prepareObjects();
    _machinery.build(script);
    for (const Machinery::Ambience &sound : _machinery.ambience()) {
        int less = sound.period;
        while ((_stage.dice.roll() & 3) != 0) // so that they don't all start at once
            less /= 2;
        _ambience.insert(_ambience.begin(), {sound.sound, sound.period, sound.period - less});
    }
}

void Mission::prepareObjects() {
    for (size_t i = 0; i < _scene.objects.size(); ++i) {
        const SceneObject &object = _scene.objects[i];
        if (object.isAnimated)
            _animations.start(int(i), 0);
        if (!object.carried)
            _drifters.start(int(i));
        prepareLogic(int(i));
    }
}

void Mission::prepareLogic(int number) {
    const SceneObject &object = _stage.object(number);
    if (_actors.make(number))
        return;
    _loners.make(number);
    if (object.logic == "LAND_MINE") {
        const int sector = object.sector;
        const Vector3 place = object.place;
        _stage.remove(number);
        _actors.makeMine(_shots.make(Shot::kLandMine, sector, place).object);
    }
}

std::optional<int> Mission::tell(int object, const Notice &notice) {
    if (object == _state.object)
        return _player.heed(notice);
    if (_actors.tell(object, notice))
        return std::nullopt;
    return _loners.tell(object, notice);
}

void Mission::run(const PlayerControls &controls, int ticks) {
    const bool isFirst = _stage.clock == 0;
    if (!isFirst) // what came before the player's first frame doesn't count (0x2ab3a)
        for (int i = 0; i < ticks; ++i)
            _player.tick(controls);
    for (int i = 0; i < ticks; ++i)
        _weapon.tick();
    _state.red = std::max(_state.red - ticks * kRedFades, 0);
    _state.green = std::max(_state.green - ticks * kGreenFades, 0);
    _state.blue = std::max(_state.blue - ticks * kBlueFades, 0);
    _stage.clock += uint32_t(ticks);
    _stage.seconds = std::min(divide(fromWhole(ticks), fromWhole(kClockRate)), kLongestFrame);
    // 0x12a65
    if (_state.complete && _stage.clock >= _nextWord) {
        _host.showMessage(_hasSaidComplete ? kPressEscape : kMissionComplete);
        _nextWord = _stage.clock + (_hasSaidComplete ? kToSayAgain : kToPressEscape);
        _hasSaidComplete = !_hasSaidComplete;
    }
    _stage.eye = _player.camera().place;
    _machinery.startFrame(_stage.clock, _stage.seconds);

    const bool wasDead = _state.dead;
    _gear.run();
    _player.run(controls, _stage.clock, _stage.seconds);
    _gear.drain();
    _stage.light = light();
    pullTriggers(controls);
    if (!_state.dead)
        takeNextWeapon();
    _drifters.run();
    _animations.run();
    playAmbience();
    _flights.run();
    if (_loners.think())
        runOthers(isFirst);
    if (_state.dead && !wasDead)
        _gear.takeOffMask();
}

void Mission::runOthers(bool isFirst) {
    _stage.fight.run(_stage.clock);
    _blasts.run();
    _loners.move();
    isFirst ? _actors.start() : _actors.run();
    _items.run();
    _machinery.run();
    if (!isFirst) // in which their task only starts too
        _shots.run(_player.camera().place);
    _weapon.run();
    _weapon.runCharge();
}

// 0x2e53f. A trigger that's let go of while the other is held leaves it to that one.
void Mission::pullTriggers(const PlayerControls &controls) {
    const bool first = controls.fire && !_state.dead;
    const bool second = controls.fireSecond && !_state.dead;
    const bool wasFirst = std::exchange(_isFiring, first);
    if (first && !wasFirst)
        _weapon.pull(false);
    else if (!first && wasFirst)
        _isFiringSecond ? _weapon.pull(true) : _weapon.letGo();
    const bool wasSecond = std::exchange(_isFiringSecond, second);
    if (second && !wasSecond)
        _weapon.pull(true);
    else if (!second && wasSecond)
        first ? _weapon.pull(false) : _weapon.letGo();
}

void Mission::takeNextWeapon() {
    if (const int next = std::exchange(_state.nextWeapon, -1); next >= 0)
        _weapon.choose(next);
}

// 0x2e65b
void Mission::wield(int weapon) {
    if (!_state.dead && Weapon::isCarried(_state.carried, weapon))
        _state.nextWeapon = weapon;
}

bool Mission::putPlayer(const Vector3 &place, int yaw) {
    const int sector = _scene.sectorAt(place);
    if (sector < 0)
        return false;
    SceneObject &body = _scene.objects[size_t(_state.object)];
    body.place = place;
    body.yaw = _state.yaw = yaw;
    _state.feet = place.y;
    _machinery.enterSector(_state.object, sector);
    _player.standIn(sector);
    return true;
}

bool Mission::startAgain() {
    if (_state.carried.lives == 0 || !_player.startAgain())
        return false;
    --_state.carried.lives;
    _state.worn.headlight = false;
    _gear.endProtection();
    _weapon.endCharge();
    return true;
}

void Mission::cheat(Cheat cheat) {
    using Protection = MissionState::Protection;
    Cheats &cheats = _state.cheats;
    switch (cheat) {
    case Cheat::kMap:
        cheats.map = Cheats::Map((int(cheats.map) + 1) % (int(Cheats::Map::kAllLines) + 1));
        break;
    case Cheat::kClimb:
        cheats.climbsAll = !cheats.climbsAll;
        break;
    case Cheat::kCharge:
        _weapon.charge();
        break;
    case Cheat::kNoHarm:
        _state.protection = _state.protection == Protection::kCheat ? Protection::kNone : Protection::kCheat;
        break;
    case Cheat::kPlace:
        cheats.showsPlace = !cheats.showsPlace;
        break;
    case Cheat::kInsect:
        cheats.isInsect = !cheats.isInsect;
        break;
    case Cheat::kStill:
        cheats.isStill = !cheats.isStill;
        break;
    case Cheat::kSupplies:
        restock(giveSupplies);
        break;
    case Cheat::kWeapons:
        restock(giveWeapons);
        break;
    case Cheat::kInventory:
        giveInventory(_state.carried);
        break;
    case Cheat::kAll:
        giveInventory(_state.carried);
        restock(giveWeapons);
        break;
    default:
        break;
    }
}

void Mission::restock(void (*give)(Belongings &)) {
    give(_state.carried);
    _player.revive(Belongings::kMostShields);
    _state.dead = false;
    _weapon.lookAgain();
}

bool Mission::putOnFloor(const Level::Vertex &place, std::optional<int> layer) {
    constexpr int kSteps = 20;
    constexpr Fixed kStep = 10 * kOne;
    const auto isRight = [&](int sector) {
        return sector >= 0 && (!layer || _scene.sectors[size_t(sector)].layer == *layer);
    };
    int sector = _scene.sectorAt(place);
    if (sector < 0)
        return false;
    // The smallest one may have others over or under it.
    const Fixed floor = _scene.sectors[size_t(sector)].floorHeight;
    for (int i = 1; !isRight(sector); ++i) {
        if (i > kSteps)
            return false;
        sector = _scene.sectorAt({place.x, add(floor, i * kStep), place.z});
        if (!isRight(sector))
            sector = _scene.sectorAt({place.x, subtract(floor, i * kStep), place.z});
    }
    const Fixed height = _scene.sectors[size_t(sector)].floorHeight;
    _scene.moveObject(_state.object, sector);
    _stage.object(_state.object).place = {place.x, height, place.z};
    _state.feet = height;
    return true;
}

Camera Mission::camera() const {
    Camera camera = _player.camera();
    camera.hasGoggles = _state.worn.goggles;
    camera.light = _stage.light;
    return camera;
}

// 0x2e2c0. A weapon lights what's near from the frame after it's fired.
int Mission::light() const {
    const int battery = std::min(_state.carried.count(Supply::kBattery), kOne);
    const int headlight = _state.worn.headlight ? std::min(battery * 64 >> 16, kBrightest) : 0;
    return std::max(headlight, _weapon.light() + _scene.glow);
}

// 0x15457, 0x1533d
void Mission::playAmbience() {
    if (_stage.clock < _nextAmbience)
        return;
    int uneven = 0;
    for (Ambience &sound : _ambience) {
        uneven = int(_stage.dice.roll() & 0x7f) - 0x40;
        sound.left -= kClockRate + uneven;
        if (sound.left >= 0)
            continue;
        _host.playSound(sound.sound);
        sound.left = sound.period;
    }
    _nextAmbience = _stage.clock + uint32_t(kClockRate + uneven); // the last sound's
}

} // namespace reluva::jedi
