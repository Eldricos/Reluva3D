// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/actors.h"
#include "engines/jedi/world/blasts.h"
#include "engines/jedi/world/cheats.h"
#include "engines/jedi/world/drifters.h"
#include "engines/jedi/world/flights.h"
#include "engines/jedi/world/gear.h"
#include "engines/jedi/world/items.h"
#include "engines/jedi/world/loners.h"
#include "engines/jedi/world/machinery.h"
#include "engines/jedi/world/mission_state.h"
#include "engines/jedi/world/player.h"
#include "engines/jedi/world/scene.h"
#include "engines/jedi/world/shots.h"
#include "engines/jedi/world/stage.h"
#include "engines/jedi/world/weapon.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::jedi {

/** A level being played: its machines, the player in it, and all that they meet. */
class Mission {
public:
    /** @param scene With the player's place in it. @param carried What they come with. */
    Mission(Scene scene, const LevelScript &script, MissionHost &host, const Belongings &carried = Belongings::first());
    Mission(const Mission &) = delete;
    Mission &operator=(const Mission &) = delete;

    /** One frame, some clock ticks after the last one. */
    void run(const PlayerControls &controls, int ticks);
    /** Says which objects were in the frame's picture: the player's shots turn a little towards the enemies there. */
    void saw(std::vector<int> objects) { _stage.seen = std::move(objects); }

    /** Puts the player somewhere else in the level, as if they had walked there. @return Whether that's in it. */
    bool putPlayer(const Vector3 &place, int yaw);
    /** Takes a weapon in hand, by Weapon's number for it, if the player has it. */
    void wield(int weapon);
    /** What cheats have turned on in earlier missions. */
    void setCheats(const Cheats &cheats) { _state.cheats = cheats; }
    /** Does what a cheat says, but for those that end the mission or go by the map. */
    void cheat(Cheat cheat);
    /**
     * Puts the player on the floor of a place on the map.
     * @param layer The one it has to be on, if any. @return Whether there's such a place (0x1c6c2).
     */
    bool putOnFloor(const Level::Vertex &place, std::optional<int> layer);
    /** The random numbers all of it draws from; whoever compares missions sets them. */
    ///@{
    const Dice &dice() const { return _stage.dice; }
    void setDice(const Dice &dice) { _stage.dice = dice; }
    ///@}
    /** Has a dead player go on, for one of their lives (0x2f010). @return Whether they can. */
    bool startAgain();

    const Scene &scene() const { return _scene; }
    const MissionState &state() const { return _state; }
    const Machinery &machinery() const { return _machinery; }
    Player &player() { return _player; }
    const Player &player() const { return _player; }
    Weapon &weapon() { return _weapon; }
    const Weapon &weapon() const { return _weapon; }
    Gear &gear() { return _gear; }
    uint32_t clock() const { return _stage.clock; }
    /** How long the last frame was, at most what's allowed for one. */
    Fixed seconds() const { return _stage.seconds; }
    /** Where the player sees from, and by what light. */
    Camera camera() const;

private:
    void prepareObjects();
    /** Has a thing do what its logic says, or takes away one that can't. */
    void prepareLogic(int object);
    std::optional<int> tell(int object, const Notice &notice);
    /** What the headlight and the weapon give now, of Camera::light's most. */
    int light() const;
    void pullTriggers(const PlayerControls &controls);
    /** What the player asked for with a key, or got from an item that was picked up (0x2e7aa). */
    void takeNextWeapon();
    void playAmbience();
    /** The part of a frame that comes after what the loners think. */
    void runOthers(bool isFirst);
    /** Makes the player whole, alive again too, with something more. */
    void restock(void (*give)(Belongings &));

    /** A level's sound, and how many ticks it's to the next time. */
    struct Ambience {
        std::string sound;
        int period = 0;
        int left = 0;
    };

    Scene _scene;
    MissionHost &_host;
    MissionState _state;
    Machinery _machinery;
    Stage _stage;
    Player _player;
    Animations _animations;
    Blasts _blasts;
    Shots _shots;
    Weapon _weapon;
    Gear _gear;
    Items _items;
    Actors _actors;
    Loners _loners;
    Flights _flights;
    Drifters _drifters;
    std::vector<Ambience> _ambience;
    bool _isFiring = false;
    bool _isFiringSecond = false;
    uint32_t _nextAmbience = 0;
    uint32_t _nextWord = 0; // of the mission being over
    bool _hasSaidComplete = false;
};

} // namespace reluva::jedi
