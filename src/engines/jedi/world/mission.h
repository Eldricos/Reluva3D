// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/machinery.h"
#include "engines/jedi/world/mission_state.h"
#include "engines/jedi/world/player.h"
#include "engines/jedi/world/scene.h"

#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace reluva::jedi {

/** A level being played: its machines, the player in it, and what they pick up. */
class Mission {
public:
    /** @param scene With the player's place in it. */
    Mission(Scene scene, const LevelScript &script, MissionHost &host);
    Mission(const Mission &) = delete;
    Mission &operator=(const Mission &) = delete;

    /** One frame, some clock ticks after the last one. */
    void run(const PlayerControls &controls, int ticks);

    /** Puts the player somewhere else in the level, as if they had walked there. @return Whether that's in it. */
    bool putPlayer(const Vector3 &place, int yaw);

    const Scene &scene() const { return _scene; }
    const MissionState &state() const { return _state; }
    Player &player() { return _player; }
    const Player &player() const { return _player; }
    uint32_t clock() const { return _clock; }

private:
    /** 0x31a11 */
    void take(int object);
    void playAmbience();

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
    Player _player;
    std::vector<Ambience> _ambience;
    std::mt19937 _random;
    uint32_t _clock = 0;
    uint32_t _nextAmbience = 0;
    uint32_t _nextWord = 0; // of the mission being over
    bool _hasSaidComplete = false;
};

} // namespace reluva::jedi
