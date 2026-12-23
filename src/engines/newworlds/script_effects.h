// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/savestate.h"
#include "engines/newworlds/ai_sides.h"
#include "engines/newworlds/economy.h"
#include "engines/newworlds/mission_script.h"
#include "engines/newworlds/world.h"

#include <array>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::newworlds {

// The game's script effects, carried out in play
// (docs/formats/newworlds/exe.md#script-effects): stock given, taken and
// topped up; a group damaged, beamed up, driven along a route; units
// spawned; meteor and electrical storms over a zone; the disease. And the
// events the game's area, build-and-hold and disease monitors give:
// inside / outside <who> <zone>, beamed-up <group>, standing <what>
// <seconds>, infection <percent>, cured.
class ScriptEffects {
public:
    std::array<float, 4> zoneRect(const std::string& zone) const; // world x0, y0, x1, y1
    // A savestate's part (docs/savestates.md): what play changes, saved or
    // loaded; the rest is made again as the mission starts.
    void syncState(save::Serializer& s);
    ScriptEffects(int playerSlot, World& world, AiSides* ai, Economy* economy, const MissionScript* script);

    // A script output: an effect (verb and its arguments), or stock
    // (give / take <material> <amount>).
    void apply(const std::string& verb, const std::string& args);

    std::vector<ScriptEvent> advance(double seconds);
    // The units meteors landed on since the last call (each a hit, as a
    // shot's: 0x5fdb5c -> 0x5c4b20).
    std::vector<int> takeStruck() { return std::exchange(struck_, {}); }

    // What to draw: meteors falling and storm flashes, by world position
    // and age (seconds); kind 0 a meteor, 1 a flash, 2 a beam (spawn or
    // beam-up).
    // A meteor (STNW.exe's type 215, 0x5b7360): from 40000 up, along
    // (300, 400, -500) x speed a tick, speed 0.5-1.5; (x, y) where it lands,
    // ground its height there, flight the seconds it falls; hit what it
    // struck on landing (0 nothing; -1 not landed yet).
    struct Spark {
        float x, y;
        int kind;
        double age = 0;
        float speed = 1, ground = 0;
        double flight = 0;
        int hit = -1;
        int serial = 0; // (one per spark, for the screen's sounds)
        friend void syncState(save::Serializer& s, Spark& v) {
            s(v.x)(v.y)(v.kind)(v.age)(v.speed)(v.ground)(v.flight)(v.hit)(v.serial);
        }
    };
    const std::vector<Spark>& sparks() const { return sparks_; }
    int infection() const { return int(infection_); } // percent
    int infected() const { return infected_; }        // people (the dead among them stay counted, as the game's)
    // The colony's plain crew's health, summed (each out of 256), for the
    // sickbay's average.
    int64_t healthSum() const;

private:
    std::vector<int> struck_; // (taken each step: never saved)
    struct Storm {
        std::string zone;
        double every = 0, clock = 0; // meteors: seconds between; 0 a storm's flashes
        bool meteors = false;
        friend void syncState(save::Serializer& s, Storm& v) { s(v.zone)(v.every)(v.clock)(v.meteors); }
    };
    struct Route {
        std::vector<std::pair<float, float>> points;
        size_t next = 0;
        bool loop = false;
        friend void syncState(save::Serializer& s, Route& v) { s(v.points)(v.next)(v.loop); }
    };
    int slotNamed(const std::string& side) const;
    void tick(std::vector<ScriptEvent>& out);
    void zones(std::vector<ScriptEvent>& out);

    int player_;
    World& world_;
    AiSides* ai_;
    Economy* economy_;
    const MissionScript* script_;
    Stock topUp_{};
    bool toppingUp_ = false;
    std::vector<Storm> storms_;
    std::map<int, Route> routes_; // by unit
    std::vector<Spark> sparks_;
    int nextSpark_ = 1;
    std::vector<std::string> beaming_; // groups beamed up, to report
    std::map<std::string, std::set<std::string>> inside_; // per zone: who was inside
    bool zonesSeen_ = false;
    std::map<std::string, double> standing_; // what: seconds standing
    double infection_ = 0;
    int infected_ = 0, crewAtStart_ = 0;
    // The disease (exe.md#script-effects): each of the crew's health (256
    // whole), the health they had when they caught it, and whether they
    // have it; visited one a tick in turn.
    struct Person {
        int health = 256, saved = 0;
        bool ill = false;
        friend void syncState(save::Serializer& s, Person& v) { s(v.health)(v.saved)(v.ill); }
    };
    std::vector<Person> people_;
    size_t visit_ = 0;
    void disease(std::vector<ScriptEvent>& out, int roll);
    int infecting_ = 0; // 1 spreading, -1 being cured, 0 neither
    double clock_ = 0, second_ = 0, topUpClock_ = 0;
    uint32_t random_ = 2024;
};

} // namespace reluva::newworlds
