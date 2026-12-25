// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/mission.h"

#include "common/random.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace reluva::jedi {

namespace {

// The most a frame counts for, however long it was: a quarter of a second.
constexpr Fixed kLongestFrame = kOne / 4;

// Messages in TEXT.MSG.
constexpr int kMissionComplete = 461;
constexpr int kPressEscape = 462;
constexpr uint32_t kToPressEscape = 0x246;
constexpr uint32_t kToSayAgain = 0x1111;

// The sector that hears of each thing a mission is about when it's found.
constexpr const char *kGoalSector = "COMPLETE";

struct Item {
    const char *name;
    int message;
    int goal = -1;
    bool MissionState::Keys::*key = nullptr;
};

constexpr Item kTaken[] = {
    {"PLANS", 400, 0},
    {"PHRIK", 401, 1},
    {"NAVA", 402, 2},
    {"DATATAPE", 406, 4},
    {"DT_WEAPON", 405, 5},
    {"PILE", 312, 6},
    {"RED", 300, -1, &MissionState::Keys::red},
    {"YELLOW", 301, -1, &MissionState::Keys::yellow},
    {"BLUE", 302, -1, &MissionState::Keys::blue},
    {"CLEATS", 304},
};

MissionState stateFor(const Scene &scene) {
    MissionState state;
    state.object = scene.start.object;
    return state;
}

} // namespace

Mission::Mission(Scene scene, const LevelScript &script, MissionHost &host)
    : _scene(std::move(scene)), _host(host), _state(stateFor(_scene)), _machinery(_scene, _state, host),
      _player(_scene, _machinery, _state, host) {
    _player.onTouch([this](int object) { take(object); });
    _machinery.build(script);
    for (const Machinery::Ambience &sound : _machinery.ambience()) {
        int less = sound.period;
        while (random::below(_random, 4) == 0) // so that they don't all start at once
            less /= 2;
        _ambience.push_back({sound.sound, sound.period, sound.period - less});
    }
}

void Mission::run(const PlayerControls &controls, int ticks) {
    if (_clock != 0) // what came before the player's first frame doesn't count (0x2ab3a)
        for (int i = 0; i < ticks; ++i)
            _player.tick(controls);
    _clock += uint32_t(ticks);
    const Fixed seconds = std::min(divide(fromWhole(ticks), fromWhole(kClockRate)), kLongestFrame);
    // 0x12a65
    if (_state.complete && _clock >= _nextWord) {
        _host.showMessage(_hasSaidComplete ? kPressEscape : kMissionComplete);
        _nextWord = _clock + (_hasSaidComplete ? kToSayAgain : kToPressEscape);
        _hasSaidComplete = !_hasSaidComplete;
    }
    _machinery.startFrame(_clock, seconds);
    _player.run(controls, _clock, seconds);
    _machinery.run();
    playAmbience();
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

void Mission::take(int object) {
    const std::string name = _scene.objects[size_t(object)].item;
    const auto item = std::ranges::find(kTaken, name, &Item::name);
    if (item == std::end(kTaken))
        return;
    _scene.moveObject(object, -1);
    _host.showMessage(item->message);
    if (item->key)
        _state.keys.*item->key = true;
    if (name == "CLEATS")
        _player.wearCleats();
    if (item->goal < 0) {
        _host.playSound("bonus.voc");
        return;
    }
    _state.itemGoals[size_t(item->goal)] = true;
    _machinery.tellNamed(kGoalSector, {});
    _host.playSound("complete.voc");
}

// 0x1533d
void Mission::playAmbience() {
    if (_clock < _nextAmbience)
        return;
    _nextAmbience = _clock + kClockRate;
    for (Ambience &sound : _ambience) {
        const int uneven = int(random::below(_random, 128)) - 64;
        sound.left -= kClockRate + uneven;
        if (sound.left >= 0)
            continue;
        _host.playSound(sound.sound);
        sound.left = sound.period;
    }
}

} // namespace reluva::jedi
