// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/tools/blind_player.h"

#include <vector>

namespace reluva::zero::tools {

namespace {

using Stage = swbf::BattleGame::Stage;

constexpr float kStep = 1.0f / 30;
constexpr float kLongest = 40 * 60;

void press(swbf::BattleGame &game, uint32_t key) {
    for (const EventType type : {EventType::kKeyDown, EventType::kKeyUp}) {
        Event event;
        event.type = type;
        event.key = key;
        game.handle(event);
        game.update(kStep);
    }
}

void hold(swbf::BattleGame &game, uint32_t key) {
    Event event;
    event.type = EventType::kKeyDown;
    event.key = key;
    game.handle(event);
}

} // namespace

void helpTeam(swbf::BattleGame &game, int team) {
    std::array<int, kTeams> skills{};
    skills.fill(1);
    skills[size_t(team)] = 20;
    game.setSkills(skills);
}

void mendTeam(Battle &battle, int team, float seconds) {
    constexpr float kMends = 0.3f;  // of their health a second
    constexpr float kWears = 0.15f; // the same,
    constexpr float kWorn = 0.02f;  // down to so much: never broken by that alone
    for (const auto &fighter : battle.fighters()) {
        if (fighter->body.health() <= 0)
            continue;
        Vehicle *ridden = battle.vehicle(fighter->vehicle);
        const bool rides = ridden && ridden->alive();
        if (fighter->team == team) {
            fighter->body.heal(kMends * fighter->body.type().maxHealth * seconds);
            if (rides)
                ridden->heal(kMends * ridden->type().maxHealth * seconds);
        } else if (rides && ridden->health() > kWorn * ridden->type().maxHealth) {
            ridden->hurt(kWears * ridden->type().maxHealth * seconds);
        }
    }
}

void wearOthers(Battle &battle, int team, float seconds) {
    constexpr float kWears = 0.3f; // of their health a second,
    constexpr float kWorn = 0.1f;  // down to so much
    for (const auto &fighter : battle.fighters())
        if (battle.areEnemies(fighter->team, team) && fighter->body.health() > kWorn * fighter->body.type().maxHealth)
            fighter->body.hurt(kWears * fighter->body.type().maxHealth * seconds);
}

Played playToEnd(swbf::BattleGame &game, audio::Mixer &mixer, int helped) {
    // Heard by nobody, but sounds only end by being mixed.
    std::vector<int16_t> heard(size_t(float(mixer.outputRate()) * kStep) * 2);
    Played out;
    int last = -1;
    for (; out.seconds < kLongest && !game.isLeaving(); out.seconds += kStep) {
        const Stage stage = game.stage();
        if (int(stage) != last) {
            last = int(stage);
            ++out.stages[size_t(stage)];
        }
        if (stage == Stage::kChoosing || stage == Stage::kStats)
            press(game, stage == Stage::kStats ? key::kEscape : key::kReturn);
        else if (stage == Stage::kPlaying)
            hold(game, 'w');
        if (helped != 0) {
            mendTeam(game.battle(), helped, kStep);
            wearOthers(game.battle(), helped, kStep);
        }
        game.update(kStep);
        mixer.mix(heard.data(), int(heard.size() / 2));
    }
    out.done = game.isLeaving() && out.stages[size_t(Stage::kStats)] == 1;
    return out;
}

} // namespace reluva::zero::tools
