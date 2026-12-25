// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The creatures' part of Rules: spiders, snakes and spikes
// (docs/engines/paganitzu/systems/creatures.md).

#include "engines/paganitzu/game/rules.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <utility>

namespace reluva::paganitzu {

namespace {

constexpr int kSpiderPoints = 100;
constexpr std::array<int, 4> kAround{kStepUp, kStepRight, kStepDown, kStepLeft};

/** Whether a gem comes of it, next to a trapped spider. */
bool turnsToGem(int what) {
    return what == thing::kFloor || what == thing::kBoulder || what == thing::kRubble ||
           (what >= thing::kFirstStraightPipe && what <= thing::kLastStraightPipe);
}

} // namespace

Outcome Rules::creaturesTurn() {
    _show.creaturesTurn();
    for (Creature &creature : _state.creatures) {
        Outcome outcome = Outcome::kGoesOn;
        switch (creature.kind) {
        case Creature::Kind::kNone:
            break;
        case Creature::Kind::kSpider:
            outcome = moveSpider(creature);
            break;
        case Creature::Kind::kSnake:
            outcome = watchFor(creature);
            break;
        case Creature::Kind::kSpikes:
            outcome = raiseSpear(creature);
            break;
        }
        if (outcome != Outcome::kGoesOn)
            return outcome; // those after it miss their turn
    }
    return Outcome::kGoesOn;
}

Outcome Rules::moveSpider(Creature &spider) {
    if (spider.halfWay) {
        spider.halfWay = false;
        _show.spiderArrives(spider);
        return Outcome::kGoesOn;
    }
    const auto isOpen = [&](int step) { return _state.cell(spider.cell + step) == thing::kFloor; };
    const int way = spider.way;
    if (isOpen(spider.side)) {
        spider.way = std::exchange(spider.side, -way);
    } else if (isOpen(way)) {
        // straight on
    } else if (isOpen(-spider.side)) {
        spider.way = -spider.side;
        spider.side = way;
    } else if (std::ranges::none_of(kAround, isOpen)) {
        trapSpider(spider);
        return Outcome::kGoesOn;
    } else {
        spider.way = -way;
        spider.side = -spider.side;
        return Outcome::kGoesOn;
    }

    const int apart = std::abs(_state.al - spider.cell);
    if (!_state.dead && !_unkillable && (apart <= 1 || apart == kRoomColumns)) {
        die(Death::kSpider);
        return Outcome::kDied;
    }
    const int from = spider.cell;
    const int left = _state.cell(from);
    if (left == thing::kFloor || (left >= thing::kFirstSpider && left <= thing::kLastSpider))
        _state.setCell(from, thing::kFloor);
    spider.cell += spider.way;
    _state.setCell(spider.cell, thing::kSpider);
    spider.halfWay = true;
    _show.spiderSetsOff(spider, from);
    return Outcome::kGoesOn;
}

void Rules::trapSpider(Creature &spider) {
    std::array<int, kAround.size()> around{};
    std::ranges::transform(kAround, around.begin(), [&](int step) { return _state.cell(spider.cell + step); });
    const auto makeGem = [&](int cell) {
        _state.setCell(cell, thing::kGem);
        if (_state.gemCount < int(_state.gems.size()))
            _state.gems.at(size_t(_state.gemCount++)) = cell;
        _show.gemAppears(cell);
    };
    spider.kind = Creature::Kind::kNone;
    makeGem(spider.cell);
    for (size_t i = 0; i < around.size(); ++i)
        if (turnsToGem(around.at(i)))
            makeGem(spider.cell + kAround.at(i));
    spider.cell = 1;
    addScore(kSpiderPoints * _worth);
}

Outcome Rules::watchFor(const Creature &snake) {
    const int al = _state.al;
    // All the snakes share where they look, so one in Al's column looks where the one before does (0x59b2).
    if (columnOf(al) != columnOf(snake.cell))
        _snakesLookRight = columnOf(al) > columnOf(snake.cell);
    if (rowOf(al) == rowOf(snake.cell) && !_unkillable && !_state.dead) {
        const int step = _snakesLookRight ? kStepRight : kStepLeft;
        int cell = snake.cell + step;
        while (cell != al && _state.cell(cell) == thing::kFloor)
            cell += step;
        if (cell == al) {
            finishStep();
            _show.snakeSpits(snake.cell, _snakesLookRight);
            die(Death::kSnake);
            return Outcome::kDied;
        }
    }
    _show.snakeSways(snake.cell, _snakesLookRight);
    return Outcome::kGoesOn;
}

Outcome Rules::raiseSpear(Creature &spikes) {
    if (!spikes.spearRising && spikes.cell > _state.al && columnOf(spikes.cell) == columnOf(_state.al)) {
        spikes.spearRising = true;
        spikes.spear = spikes.cell;
        for (int cell = spikes.cell + kStepUp; cell >= _state.al + kStepDown; cell += kStepUp)
            if (_state.cell(cell) != thing::kFloor)
                spikes.spearRising = false;
    }
    if (!spikes.spearRising)
        return Outcome::kGoesOn;
    _state.setCell(spikes.spear, thing::kSpearShaft);
    spikes.spear += kStepUp;
    // The original has a second spear take him from the first, and with something solid above them, for ever.
    if (spikes.spear == _state.al && !_unkillable && !_speared) {
        spikes.spearRising = false;
        liftAl(spikes);
        return Outcome::kDied;
    }
    if (_state.cell(spikes.spear) != thing::kFloor) {
        spikes.spearRising = false;
        _state.setCell(spikes.spear + kStepDown, thing::kSpikes);
        _show.sound(SoundEffect::kStop);
        return Outcome::kGoesOn;
    }
    _state.setCell(spikes.spear, thing::kSpikes);
    _show.spearRises(spikes.spear);
    return Outcome::kGoesOn;
}

void Rules::liftAl(Creature &spikes) {
    _speared = true;
    do {
        finishStep();
        _show.spearLiftsAl(_state.al);
        _state.al += kStepUp;
        _state.setCell(spikes.spear, thing::kSpearShaft);
        spikes.spear += kStepUp;
    } while (_state.cell(_state.al) == thing::kFloor);
    _state.al += kStepDown;
    _state.setCell(_state.al, thing::kSpikes);
    die(Death::kSpear);
}

void Rules::die(Death death) {
    _state.dead = true;
    finishStep();
    _show.alDies(death);
    if (death == Death::kSpider)
        creaturesTurn(); // once more as he crumbles, before the halves go on (0x281d)
}

} // namespace reluva::paganitzu
