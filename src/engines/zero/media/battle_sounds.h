// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/battle.h"
#include "engines/zero/battle/battlefield.h"
#include "engines/zero/formats/foley.h"
#include "engines/zero/media/sound_player.h"

#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::zero {

/** What a battle sounds like, through a player that has learnt its map's sounds. */
class BattleSounds {
public:
    /** The player, catalog and field must outlive it. @param file The map's. */
    BattleSounds(SoundPlayer &player, const Catalog &catalog, const Battlefield &field, size_t file, Foley foley)
        : _player(player), _catalog(catalog), _field(field), _file(file), _foley(std::move(foley)) {}
    ~BattleSounds();
    BattleSounds(const BattleSounds &) = delete;
    BattleSounds &operator=(const BattleSounds &) = delete;

    /** Goes on by `seconds` after the battle has, with what happened in it; before the player's own. */
    void update(float seconds, const Battle &battle, const std::vector<BattleEvent> &events);
    /** Someone's foot comes down. */
    void step(const Fighter &fighter, bool left);
    /** The sounds asked for that the map's sound level doesn't have. */
    const std::set<std::string> &unknown() const { return _unknown; }

private:
    // What sounds as long as it lasts.
    struct Loop {
        PlayId playing = kNotPlayed;
        bool wanted = false;
    };

    bool knows(const std::string &name);
    void play(const std::string &name, const gfx::Vec3 &place);
    void take(const Battle &battle, const BattleEvent &event);
    void takeWeapon(const Battle &battle, const BattleEvent &event);
    void takeVehicle(const Battle &battle, const BattleEvent &event);
    void takeSoldier(const Battle &battle, const BattleEvent &event);
    void keepVehicles(const Battle &battle);
    void keepTurrets(float seconds, const Battle &battle);
    void keep(int owner, const std::string &name, const gfx::Vec3 &place, const gfx::Vec3 &velocity);
    void playFoley(const Fighter &fighter, FoleyMove move);
    const std::string &groundUnder(const Fighter &fighter);

    SoundPlayer &_player;
    const Catalog &_catalog;
    const Battlefield &_field;
    size_t _file;
    Foley _foley;
    std::map<std::pair<int, std::string>, Loop> _loops; // by whose and the name
    std::map<int, SoldierState> _states;                // droidekas', the last time
    struct Aim {                                        // of a seat, the last time
        float yaw = 0;
        float pitch = 0;
        std::array<float, 2> gain{}; // how loud it turns, across and up or down
    };
    std::map<std::pair<int, size_t>, Aim> _aims; // by vehicle and seat
    std::map<int, bool> _running;                // vehicles' engines, the last time
    std::set<std::string> _unknown;
    std::map<int, std::string> _grounds; // things' groups, by their number
};

} // namespace reluva::zero
