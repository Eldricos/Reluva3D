// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sfc/host/pilot.h"

#include "common/events.h"

#include <cmath>
#include <cstdio>

namespace reluva::sfc {

namespace {

using Action = Pilot::Action;

Action press(uint32_t key) {
    return Action{key, 0, 0};
}

// The game's keys (Assets/specs/bindings.ini, and the readme's list).
constexpr uint32_t kRedAlert = 'r';
constexpr uint32_t kFaster = 's';
constexpr uint32_t kFire = 'z';
constexpr uint32_t kNearestEnemy = '`';
// The keypad's shield keys, by the shield facing the enemy: forward, then
// round to the right (ReinforceForwardShield, ...RightShield, ...).
constexpr uint32_t kReinforce[6] = {key::kKp0 + 8, key::kKp0 + 9, key::kKp0 + 3,
                                    key::kKp0 + 2, key::kKp0 + 1, key::kKp0 + 7};

// The helm's own steering: hold course on the target (HelmHold). Pressed
// again every so often, as the inputs that won Convoy Escort did, so that
// it follows whatever the target now is. Steering by clicks on the view
// let raiders sit off the beam as often.
constexpr uint32_t kFollow = key::kKpMultiply;

// It fires with the target within kFireArc degrees of the bow, at any
// range (the game fires what bears, is ready and reaches, a frigate's
// photons from far off): when its phasers are at least kVolley charged,
// and every kPhotonEvery frames whatever their charge. Firing at every
// chance left a damaged frigate's phasers at a quarter, its shots soaked
// by a raider that repaired as fast. Holding fire for range or a narrow
// arc, or breaking off when hurt, lost fights: raiders are faster.
constexpr float kFireArc = 90.0f;
constexpr float kVolley = 0.75f;

// Frames between shots, choices of target and presses of follow.
constexpr uint64_t kFireEvery = 30;
constexpr uint64_t kPhotonEvery = 240;
constexpr uint64_t kSelectEvery = 4;
constexpr uint64_t kReselectEvery = 120;
constexpr uint64_t kFollowEvery = 60;
// Presses of S go on, the speed the helm is given rising a step a press:
// the first, as a mission starts, can come before its helm takes them.
constexpr uint64_t kSpeedEvery = 90;

} // namespace

std::set<int> Pilot::hostiles(const std::vector<Battle::Object> &ships, int player) {
    // As the game reckons the sides (Battle::Object::relation): neutrals,
    // as a peace conference's delegates, are left alone.
    std::set<int> foes;
    for (const Battle::Object &s : ships)
        if (s.id != player && s.hostile())
            foes.insert(s.id);
    return foes;
}

std::optional<Pilot::Action> Pilot::step(uint64_t frame) {
    // One input a frame: the game reads them as Windows' messages and
    // drops presses that come together (six presses of S in one frame
    // left the speed at 1).
    for (const Action &a : decide(frame))
        _queue.push_back(a);
    if (_queue.empty())
        return std::nullopt;
    const Action a = _queue.front();
    _queue.pop_front();
    return a;
}

std::vector<Pilot::Action> Pilot::decide(uint64_t frame) {
    std::vector<Action> out;
    _note.clear();
    if (!_battle.running() || !_queue.empty())
        return out;
    const int playerId = _battle.playerId();
    std::vector<Battle::Object> ships;
    for (const Battle::Object &o : _battle.objects())
        if (o.ship)
            ships.push_back(o);
    const Battle::Object *player = nullptr;
    for (const Battle::Object &s : ships)
        if (s.id == playerId)
            player = &s;
    if (!player)
        return out;
    if (playerId != _playerId) {
        // A new ship to fly: the player's was lost and the game moved them.
        _playerId = playerId;
        _started = false;
        _shield = -1;
    }
    if (!_started) {
        _started = true;
        _lastSelect = frame;
        return {press(kRedAlert), press(kFaster), press(kFaster), press(kFaster),
                press(kFaster),   press(kFaster), press(kFaster), press(kNearestEnemy)};
    }

    // The game's own "nearest enemy" picks the target: again when the one
    // held isn't hostile, and every so often, as others come nearer.
    const std::set<int> foes = hostiles(ships, playerId);
    const bool held = foes.count(player->target) != 0;
    if ((!held && frame - _lastSelect >= kSelectEvery) || frame - _lastSelect >= kReselectEvery) {
        _lastSelect = frame;
        return {press(kNearestEnemy)};
    }
    const Battle::Object *target = nullptr;
    for (const Battle::Object &s : ships)
        if (s.id == player->target && held)
            target = &s;
    if (!target)
        return out;

    const float range = Battle::range(*player, *target);
    // Where the target bears, in degrees from the bow, positive to the
    // right: the heading turned a quarter clockwise is the right.
    const float dx = target->x - player->x;
    const float dy = target->y - player->y;
    const float ahead = dx * player->headingX + dy * player->headingY;
    const float right = dx * player->headingY - dy * player->headingX;
    const float bearing = std::atan2(right, ahead) * 57.29578f;

    if (frame >= _nextFollow) {
        _nextFollow = frame + kFollowEvery;
        out.push_back(press(kFollow));
    }
    // The shield the target faces, of six, each 60 degrees from the bow's.
    const int shield = static_cast<int>(std::floor((bearing + 30.0f + 360.0f) / 60.0f)) % 6;
    if (shield != _shield) {
        _shield = shield;
        out.push_back(press(kReinforce[shield]));
    }
    if (frame >= _nextSpeed) {
        _nextSpeed = frame + kSpeedEvery;
        out.push_back(press(kFaster));
    }
    const float charge = player->phaserCapacity > 0 ? player->phaserCharge / player->phaserCapacity : 1.0f;
    if (std::fabs(bearing) <= kFireArc && frame >= _nextFire && (charge >= kVolley || frame >= _nextPhoton)) {
        _nextFire = frame + kFireEvery;
        _nextPhoton = frame + kPhotonEvery;
        out.push_back(press(kFire));
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "pilot: ship %d health %.2f phasers %.0f/%.0f, target %d health %.2f at range %.0f bearing %.0f, %zu "
                  "hostile",
                  playerId, double(player->health), double(player->phaserCharge), double(player->phaserCapacity),
                  target->id, double(target->health), double(range), double(std::round(bearing / 10.0f) * 10.0f),
                  foes.size());
    if (_lastNote != line)
        _note = _lastNote = line;
    return out;
}

} // namespace reluva::sfc
