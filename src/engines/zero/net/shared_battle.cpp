// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/net/shared_battle.h"

#include <algorithm>
#include <utility>

namespace reluva::zero {

namespace {

constexpr float kStep = kBeat / kBeatSteps;
constexpr size_t kFarBehind = 45;    // steps: more, and it's made up for at once
constexpr size_t kAtOnce = 120;      // steps in a frame then
constexpr float kWatch = 1;          // seconds between changes of the pace
constexpr size_t kSpare = 3;         // steps that needn't wait
constexpr uint32_t kCheckEvery = 30; // beats

} // namespace

void SharedBattle::act(float seconds, const Orders &own) {
    const Controls before = _due.controls;
    const Controls &now = own.controls;
    const bool dying = _due.dying || own.dying;
    _due = own;
    _due.dying = dying;
    Controls &due = _due.controls;
    due.turn = before.turn + now.turn;
    due.look = before.look + now.look;
    // What was pressed only for a moment counts for the beat.
    due.jump = before.jump || now.jump;
    due.posture = before.posture || now.posture;
    due.fire = before.fire || now.fire;
    due.fireOther = before.fireOther || now.fireOther;
    due.reload = before.reload || now.reload;
    due.use = before.use || now.use;
    due.change = std::clamp(before.change + now.change, -1, 1);
    due.changeOther = std::clamp(before.changeOther + now.changeOther, -1, 1);
    due.changeSeat = std::clamp(before.changeSeat + now.changeSeat, -1, 1);
    for (_sinceAct += seconds; _sinceAct >= kBeat; _sinceAct -= kBeat) {
        const Moves moves = Moves::of(_due);
        _session.act(moves);
        _unseen.push_back(moves);
        const bool firstPerson = _due.firstPerson;
        const Orders chosen = _due;
        _due = {};
        _due.firstPerson = firstPerson;
        _due.ready = chosen.ready;
        _due.team = chosen.team;
        _due.unit = chosen.unit;
        _due.post = chosen.post;
        _due.controls.forward = now.forward;
        _due.controls.strafe = now.strafe;
        _due.controls.zoom = now.zoom;
    }
}

void SharedBattle::beginBeat() {
    const Session::Dealt dealt = std::move(_waiting.front());
    _waiting.pop_front();
    _coder.read(dealt.beat, _beat);
    _steps = 0;
    for (const Beat::Change &change : _beat.changes) {
        int &person = _people[change.seat];
        if (person >= 0)
            _engagement.leave(person);
        person = change.comes ? _engagement.join(change.team) : -1;
        _names[change.seat] = change.name;
    }
    _ownInBeat.reset();
    for (; _firstUnseen < dealt.taken && !_unseen.empty(); ++_firstUnseen, _unseen.pop_front())
        _ownInBeat = _ownInBeat ? _ownInBeat->with(_unseen.front()) : _unseen.front();
}

void SharedBattle::step() {
    if (_steps == kBeatSteps)
        beginBeat();
    for (size_t seat = 0; seat < kMostPeople; ++seat)
        if (_people[seat] >= 0)
            _engagement.orders(_people[seat]) = _beat.moves[seat].ordersFor(_steps);
    if (_beat.isStill) {
        _engagement.takeChoices();
    } else {
        _engagement.update(kStep);
        const auto &events = _engagement.events();
        const auto &news = _engagement.news();
        _events.insert(_events.end(), events.begin(), events.end());
        _news.insert(_news.end(), news.begin(), news.end());
    }
    if (++_steps < kBeatSteps)
        return;
    ++_beats;
    if (_beats % kCheckEvery != 0)
        return;
    _checked = {_beats, _engagement.checksum()};
    _session.report(_checked.first, _checked.second);
}

void SharedBattle::play(float seconds) {
    for (Session::Dealt &dealt : _session.takeBeats())
        _waiting.push_back(std::move(dealt));
    size_t there = _waiting.size() * kBeatSteps + size_t(kBeatSteps - _steps);
    // A guest who has just come knows of more beats than have arrived.
    const size_t left = size_t(_session.newest() - std::min(_session.newest(), _beats)) * kBeatSteps;
    _isBehind = left > kFarBehind || (_isBehind && (left > kBeatSteps * kSpare || _beats == 0));
    _toPlay += seconds * _pace / kStep;
    size_t count = size_t(_toPlay);
    _toPlay -= float(count);
    if (_isBehind)
        count = kAtOnce;
    // It waits for beats that are late, and has more of them waiting from then on.
    count = std::min(count, there);
    there -= count;
    for (; count > 0; --count)
        step();
    if (_isBehind) {
        // Nobody sees or hears what went before.
        _events.clear();
        _news.clear();
    }
    _fewest = std::min(_fewest, there);
    if ((_sincePace += seconds) < kWatch)
        return;
    constexpr float kFaster = 1.03f;
    _pace = _fewest > kSpare ? kFaster : 1;
    _fewest = there;
    _sincePace = 0;
}

void SharedBattle::lookAhead(float seconds) {
    Fighter *now = person() < 0 ? nullptr : _engagement.fighterOf(person());
    if (!now || now->vehicle >= 0 || !now->body.alive() || _isBehind) {
        _ahead.reset();
        return;
    }
    if (!_ahead || _ahead->fighter.id != now->id)
        _ahead = Ahead{*now, _engagement.person(person()).camera};
    else
        _ahead->fighter = *now;
    Soldier &body = _ahead->fighter.body;
    const Battle::Surroundings around(_engagement.battle(), -1);
    const auto go = [&](const Orders &orders, float time) {
        if (body.alive() && time > 0)
            body.update(time, orders.controls, around, now->zoom());
    };
    if (_ownInBeat)
        for (int i = _steps; i < kBeatSteps; ++i)
            go(_ownInBeat->ordersFor(i), kStep);
    for (const Moves &moves : _unseen)
        for (int i = 0; i < kBeatSteps; ++i)
            go(moves.ordersFor(i), kStep);
    go(Moves::of(_due).ordersFor(1, true), std::max(_sinceAct, 1e-4f));
    _ahead->camera.update(seconds, _ahead->fighter, _world, _due.firstPerson);
}

void SharedBattle::update(float seconds, const Orders &own) {
    if (std::exchange(_isShown, false))
        swapOwn();
    _events.clear();
    _news.clear();
    act(seconds, own);
    play(seconds);
    lookAhead(seconds);
}

float SharedBattle::progress() const {
    return _session.newest() == 0 ? 0 : std::min(1.0f, float(_beats) / float(_session.newest()));
}

void SharedBattle::swapOwn() {
    std::swap(*_engagement.fighterOf(person()), _ahead->fighter);
}

void SharedBattle::showAhead() {
    if (!_ahead || _isShown)
        return;
    _isShown = true;
    swapOwn();
}

int SharedBattle::characterOf(int seat) const {
    const int person = _people[size_t(seat)];
    return person < 0 ? -1 : _engagement.person(person).character;
}

std::string SharedBattle::nameOf(int character) const {
    for (size_t seat = 0; seat < kMostPeople; ++seat)
        if (_people[seat] >= 0 && _engagement.person(_people[seat]).character == character)
            return _names[seat];
    return {};
}

} // namespace reluva::zero
