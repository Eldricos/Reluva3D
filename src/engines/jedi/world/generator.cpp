// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/generator.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <utility>

namespace reluva::jedi {

Generator::Generator(Stage &stage, const Arms &arms, Actors &actors, int number)
    : Loner(stage, arms, number), _actors(actors), _source(stage.scene.sources.at(number)), _left(_source.count),
      _isOn(_source.isOn) {
    // It draws one for the settings it would have without any, and then one for its own.
    constexpr uint32_t kUsual = 0xb61;
    constexpr int kUsualMore = 0x2d8;
    _interval = kUsual + uint32_t(_stage.dice.upTo(fromWhole(kUsualMore)) >> 16);
    if (_source.interval)
        _interval = uint32_t(*_source.interval * kClockRate) +
                    uint32_t(_stage.dice.upTo(fromWhole(*_source.interval / 2)) >> 16);
}

void Generator::miss(int object) {
    if (std::ranges::find(_alive, object) != _alive.end())
        tell(kLost, object);
}

// 0x33c58
Task Generator::live() {
    do
        co_await rest(uint32_t(_source.delay * kClockRate));
    while (_isTold);
    while (true) {
        co_await rest(_interval);
        while (_left == 0 && !_isTold) {
            co_await _turns.listen();
            _isTold = _turns.message() != Turns::kNothing;
        }
        if (!_isTold) {
            make();
            continue;
        }
        if (_turns.message() == kLost)
            std::erase(_alive, _turns.argument());
        else
            _isOn = _turns.message() == kSwitchedOn;
    }
}

void Generator::make() {
    if (!_isOn || int(_alive.size()) >= _source.mostAlive)
        return;
    constexpr Fixed kHeadHeight = 7 * kOne;
    SceneObject made;
    made.place = object().place;
    made.yaw = int(_stage.dice.roll() & uint32_t(kFullTurn - 1));
    const Fixed distance = distanceToPlayer();
    if (distance < _source.nearest || distance > _source.farthest)
        return;
    made.height = kHeadHeight;
    made.sector = object().sector;
    if (canSee(_stage.scene, made, player()))
        return;
    made.sector = -1;
    made.kind = _source.kind;
    made.data = _source.data;
    if (const SceneSprite *sprite = _stage.scene.spriteOf(made))
        made.radius = sprite->radius;
    made.logic = _source.logic;
    made.type = _source.type;
    const int number = _stage.scene.addObject(std::move(made));
    _stage.machinery.enterSector(number, object().sector);
    uint32_t sleepsAt = Part::kNever;
    constexpr int kUsuallyWander = 0x4446;
    const int about = _source.wanders ? *_source.wanders * kClockRate : kUsuallyWander;
    if (!_source.wanders || *_source.wanders >= 0) {
        sleepsAt = _stage.clock + uint32_t(about) + uint32_t(_stage.dice.upTo(fromWhole(about / 2)) >> 16);
    }
    _actors.makeAwake(number, sleepsAt);
    --_left;
    _alive.push_back(number);
    clearBody();
}

void Generator::clearBody() {
    const std::vector<SceneSector> &sectors = _stage.scene.sectors;
    const size_t first = size_t(_stage.dice.upTo(fromWhole(int(sectors.size()) - 1)) >> 16);
    for (size_t i = 0; i < sectors.size(); ++i) {
        for (const int number : sectors[(first + i) % sectors.size()].objects) {
            if (number < 0)
                continue;
            const SceneObject &body = _stage.object(number);
            if (!(body.type & SceneObject::kRemains) || (body.type & SceneObject::kLasting) ||
                canSee(_stage.scene, body, player()))
                continue;
            _stage.remove(number);
            return;
        }
    }
}

} // namespace reluva::jedi
