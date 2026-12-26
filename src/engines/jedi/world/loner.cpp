// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/loner.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>

namespace reluva::jedi {

Task Loner::rest(uint32_t ticks) {
    co_await _turns.pause(ticks, _stage.state.cheats.isStill);
    _isTold = _turns.message() != Turns::kNothing;
}

void Loner::leave() {
    _isGone = true;
    _stage.remove(_number);
}

int Loner::play(const char *sound) const {
    return _stage.host.playSoundAt(sound, object().place, false);
}

int Loner::angleToPlayer() const {
    const Vector3 way = player().place - object().place;
    return angleOf(way.x, way.z);
}

Fixed Loner::flatDistanceToPlayer() const {
    const Vector3 way = player().place - object().place;
    return roughDistance(way.x, way.z);
}

Fixed Loner::distanceToPlayer() const {
    return add(flatDistanceToPlayer(), std::abs(subtract(object().place.y, player().place.y)));
}

void Loner::hitPlayer() const {
    Notice blow;
    blow.kind = Notice::Kind::kBlow;
    blow.harm = 20 * kOne;
    _stage.tell(_stage.state.object, blow);
}

void LoneEnemy::move() {
    _drive.runLoose();
    if (object().kind != SceneObject::Kind::kSprite || _playing.isOver)
        return;
    object().action = _playing.action;
    Actor::advance(_playing, object(), _stage.clock);
}

std::optional<int> LoneEnemy::heed(const Notice &notice) {
    if (notice.kind != Notice::Kind::kHit && notice.kind != Notice::Kind::kBlast)
        return std::nullopt;
    _notice = notice;
    _thrownBack.reset();
    tell(kNoticed);
    return _thrownBack;
}

Task LoneEnemy::live() {
    while (_isAlive) {
        _isTold = false;
        co_await act();
    }
    while (_isTold)
        co_await rest(0);
    leave();
}

Task LoneEnemy::pause(uint32_t ticks) {
    do {
        co_await rest(ticks);
        co_await suffer();
    } while (_isTold);
}

Task LoneEnemy::pauseTillPlayed() {
    do {
        co_await rest(0);
        co_await suffer();
    } while (!_playing.isOver || _isTold);
}

Task LoneEnemy::endure() {
    do
        co_await rest(0);
    while (!_playing.isOver || _isTold);
}

Task LoneEnemy::doze(int awake) {
    do {
        co_await rest(kLookEvery);
        co_await suffer();
        if (_isTold) {
            _state = awake;
            co_await _turns.wait(0);
            _isTold = _turns.message() != Turns::kNothing;
        }
    } while (_isTold);
}

bool LoneEnemy::lose(Fixed harm, int dying) {
    _health = subtract(_health, harm);
    if (_health > 0)
        return false;
    _state = dying;
    _isTold = false;
    return true;
}

void LoneEnemy::begin(int action, bool isOnce) {
    _playing.isOnce = isOnce;
    Actor::begin(_playing, _stage, object(), action);
}

bool Hunter::sees() {
    if (!hasSightOfPlayer())
        return false;
    _lastSeen = {player().place.x, player().place.z};
    return true;
}

void Hunter::charge(int turnSpeed, Fixed speed) {
    constexpr int kAnywhere = 0x3fd2;
    head(_stage.state.dead ? _stage.dice.upTo(kAnywhere) : angleToPlayer(), turnSpeed, speed);
}

void Hunter::head(int yaw, int turnSpeed, Fixed speed) {
    course().yaw = yaw;
    course().turnSpeed = turnSpeed;
    course().turns = true;
    course().place.x = add(object().place.x, multiply(speed, sine(object().yaw)));
    course().place.z = add(object().place.z, multiply(speed, cosine(object().yaw)));
    course().goes = true;
}

void Hunter::circle(bool isBack, Fixed distance, int aside) {
    constexpr int kFurther = 0x800;
    const Vector3 way = object().place - player().place;
    const int angle = angleOf(way.x, way.z) & (kFullTurn - 1);
    const int next = isBack ? angle - kFurther : angle + kFurther;
    course().stays = false;
    course().place.x = add(player().place.x, multiply(distance, sine(next)));
    course().place.z = add(player().place.z, multiply(distance, cosine(next)));
    course().goes = true;
    course().yaw = isBack ? angle - aside : angle + aside;
    course().turnSpeed = 0;
    course().turns = true;
}

Hunter::Search Hunter::newSearch(uint32_t longer, uint32_t longest) const {
    constexpr uint32_t kRemembers = 0x1111;
    Search search;
    search.longer = longer;
    search.longest = longest;
    search.knowsUntil = _stage.clock + kRemembers;
    return search;
}

bool Hunter::goOn(Search &search) {
    if (search.until < _stage.clock || course().isMet(object())) {
        search.isToChoose = true;
        if (course().isMet(object()))
            search.knowsUntil = 0;
    }
    if (std::exchange(search.isToChoose, false)) {
        constexpr int kSpread = 0xfff;
        const bool knows = _stage.clock < search.knowsUntil;
        const Level::Vertex target = knows ? _lastSeen : Level::Vertex{_stage.eye.x, _stage.eye.z};
        const Fixed about = std::abs(subtract(player().place.x, object().place.x)) / 4;
        int angle = angleOf(subtract(object().place.x, target.x), subtract(object().place.z, target.z));
        angle += _stage.dice.about(fromWhole(kSpread)) >> 16;
        Fixed distance = about;
        if (about / 2 != 0)
            distance = add(distance, _stage.dice.about(about / 2));
        course().place.x = add(target.x, multiply(distance, sine(angle)));
        course().place.z = add(target.z, multiply(distance, cosine(angle)));
        course().goes = true;
        course().yaw =
            angleOf(subtract(course().place.x, object().place.x), subtract(course().place.z, object().place.z));
        course().pitch = course().roll = 0;
        course().turns = true;
        search.until = _stage.clock + search.step;
    }
    if (!_drive.isBlocked(course()))
        return false;
    _drive.turnAside(course(), search.lastAside);
    search.step += search.longer;
    if (search.step > search.longest)
        search.step = Search::kShortest;
    search.until = _stage.clock + search.step;
    return true;
}

void Hunter::cry(const char *sound) {
    if (_crying != 0)
        _stage.host.stopSound(_crying);
    _crying = play(sound);
}

Task Hunter::stagger(int action, int rate) {
    const Playing before = _playing;
    begin(action, true);
    if (rate != 0)
        _playing.rate = rate;
    co_await endure();
    begin(before.action, before.isOnce);
    _isTold = true;
}

void Hunter::beThrown(int part) {
    const Vector3 by = thrownBy(_notice, object());
    _drive.knock = {by.x / part, by.y / part, by.z / part};
}

void Hunter::beginFall(const char *sound) {
    constexpr int kFalls = 2;
    course().stays = true;
    play(sound);
    begin(kFalls, true);
}

Task Hunter::settle() {
    do
        co_await rest(0);
    while (!_drive.isSettled() || _isTold);
    if (!isInWater())
        lieDead();
}

bool Hunter::isInWater() const {
    return _stage.scene.sectors[size_t(object().sector)].secondHeight > 0;
}

void Hunter::lieDead() {
    constexpr int kLies = 4;
    SceneObject remains;
    remains.kind = object().kind;
    remains.data = object().data;
    remains.place = object().place;
    remains.action = kLies;
    remains.type = SceneObject::kRemains | SceneObject::kLasting;
    const int sector = object().sector;
    _stage.machinery.enterSector(_stage.scene.addObject(std::move(remains)), sector);
}

void Hunter::announceDeath() const {
    if (object().isBoss)
        _stage.machinery.tellNamed(object().logic == "D_TROOP3" ? "mohc" : "boss", {});
}

} // namespace reluva::jedi
