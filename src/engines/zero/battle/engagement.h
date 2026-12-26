// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/battle.h"
#include "engines/zero/battle/battlefield.h"
#include "engines/zero/battle/computer_soldiers.h"
#include "engines/zero/battle/conquest.h"
#include "engines/zero/battle/fixtures.h"
#include "engines/zero/battle/soldier_camera.h"
#include "engines/zero/battle/statistics.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace reluva::zero {

/** What a person does in one moment: all that a battle ever learns of them. */
struct Orders {
    Controls controls;
    bool firstPerson = true; ///< Whether they see by their soldier's own eyes, and aim by them.
    bool dying = false;      ///< Gives their soldier up.
    /** What they've chosen, while they aren't on the map. */
    ///@{
    bool ready = false;
    int team = 1;
    int unit = 0;
    int post = -1;
    ///@}
};

/**
 * A battle with everything that decides how it goes: what's fought, the
 * rules, the map's vehicles, the computer's soldiers, and what people have
 * theirs do. The same orders in the same steps from the same seed always
 * give the same battle, on every machine, which is how a battle is played
 * over a network (docs/engines/zero/games/swbf/systems/multiplayer.md).
 */
class Engagement {
public:
    /** What it's fought by, but for the mission's own. */
    struct Rules {
        std::array<int, kTeams> skills{}; ///< How good each team's computers' soldiers are, 1 to 20.
        uint32_t seed = 1;
        float friendlyFire = 1; ///< Battle::setFriendlyFire.
        int mostComputers = -1; ///< Conquest::setMostComputers.
    };
    /** Somebody who plays, and the soldier they are. */
    struct Person {
        int character = -1; ///< In the rules; -1 for one who left.
        int fighter = -1;   ///< The one they are or last were.
        SoldierCamera camera;
        Orders orders; ///< For each update until they're changed.
    };

    /** Everything given must outlive it. @param file The map's. */
    Engagement(const Catalog &catalog, const Battlefield &field, const MissionSetup &setup, size_t file,
               const Rules &rules);
    Engagement(const Engagement &) = delete;
    Engagement &operator=(const Engagement &) = delete;

    /** Gives a person one of a team's soldiers. @return Their number, or -1 where it has none. */
    int addPerson(int team);
    /** Has one more join a team while it's fought. @return Their number. */
    int join(int team);
    /** Takes a person out, and their soldier with them; their number can be another's then. */
    void leave(int person);
    const std::vector<Person> &people() const { return _people; }
    const Person &person(int number) const { return _people[size_t(number)]; }
    /** What a person does from now on. */
    Orders &orders(int person) { return _people[size_t(person)].orders; }

    /** Goes on by `seconds`. */
    void update(float seconds);
    /** What's done to the battle in each update, for tests; the same on every machine of a session. */
    void setHelp(std::function<void(Battle &, float)> help) { _help = std::move(help); }
    /** Takes what people chose, without time passing. */
    void takeChoices();
    /** What happened in the last update. */
    ///@{
    const std::vector<BattleEvent> &events() const { return _events; }
    const std::vector<ConquestEvent> &news() const { return _news; }
    ///@}

    ClassBook &book() { return _book; }
    Battle &battle() { return _battle; }
    const Battle &battle() const { return _battle; }
    const Conquest &conquest() const { return _conquest; }
    const Statistics &statistics() const { return _statistics; }
    const Fixtures &fixtures() const { return _fixtures; }
    /** The fighter a person is or last was; null once that's gone from the map. */
    Fighter *fighterOf(int person);
    /** A number that differs, but for rare chance, between battles that aren't the same now. */
    uint32_t checksum() const;

private:
    int seat(int character);
    void obey(Person &person);
    void choose(const Person &person);

    const Battlefield &_field;
    ClassBook _book;
    Battle _battle;
    Conquest _conquest;
    Statistics _statistics;
    Fixtures _fixtures;
    ComputerSoldiers _minds;
    std::vector<Person> _people;
    std::vector<BattleEvent> _events;
    std::vector<ConquestEvent> _news;
    std::function<void(Battle &, float)> _help;
};

} // namespace reluva::zero
