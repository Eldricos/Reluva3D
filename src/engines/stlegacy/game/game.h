// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The native game: a mission's map made into the world, its DLLs hosted,
// and both run a game cycle at a time. See
// docs/engines/stlegacy/systems/native-game.md.

#include "common/types.h"
#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/game/mission_host.h"
#include "engines/stlegacy/game/world.h"
#include "engines/stlegacy/game_files.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/**
 * The first mission of the campaign the shell starts (campaign/Legacy/
 * Legacy.xml, its first element's `file`), or nothing when the file isn't
 * there or names none.
 */
std::optional<std::string> firstCampaignMission(const GameFiles &files);

/** A mission played natively. */
class Game : public MissionGame {
public:
    /**
     * A game cycle's length. The single-player game's is the frame's own
     * time, 1 to 200 ms (0x5be5a1, 0x5be5c4); here it is fixed, as the
     * menus' is (cfg_MainMenuFakeDtPC, 0.02 s, 0x74df6c), so that a run
     * goes the same way each time.
     */
    static constexpr int kCycleMs = 20;
    /** Game seconds a real one: cfg_SP_GAME_SPEED (0x74c60c) over 3 (0x6b54c4), as the cycle scales it (0x474a20). */
    static constexpr float kGameSpeed = 1;

    Game();
    ~Game() override;

    /** Told of each call the mission makes, and each fault. */
    void setLog(std::function<void(const std::string &)> log);
    /** Told of the objects at the first cycle, then of the mission's trace lines (MissionHost::trace). */
    void setTrace(std::function<void(const std::string &)> trace);

    /**
     * Reads the mission's map (a .sol by its name, as in the campaign's
     * list), makes its objects, loads its DLLs and starts them.
     * @return An error for a map that can't be read or DLLs that won't
     *         load; a map without a mission is played without one.
     */
    Error open(const GameFiles &files, const std::string &mission);
    /** One game cycle: the mission's pass (0x419380), then the game's time moved on. */
    void cycle();
    /**
     * A cycle of `seconds` of the game rather than kCycleMs: to follow a
     * trace of the hosted program, whose cycles are as long as its frames.
     */
    void cycle(float seconds);

    const SolMap &map() const { return _map; }
    /** The map's file, read whole: what's drawn is read from it. */
    const std::vector<uint8_t> &mapBytes() const { return _mapBytes; }
    const World &world() const { return _world; }
    World &world() { return _world; }
    /** The mission's host; null when the map has none. */
    MissionHost *mission() { return _mission.get(); }
    const MissionHost *mission() const { return _mission.get(); }
    uint64_t cycles() const { return _cycles; }
    /** The game's seconds since the mission started, a float as the program keeps it ([0x7629a8]). */
    float time() const { return _time; }
    /**
     * The ship the camera follows: the first craft of team 1, a stand-in
     * (how the program picks the player's isn't traced); null when there's none.
     */
    const GameObject *player() const;

    /** The calls the native game answers itself, as the program's interface does. */
    bool answer(MissionHost &host, MissionCall &call) override;

    /** The options' Tutorial, which the missions ask of (+0x660); on, as in a fresh copy of the game. */
    bool tutorial = true;

private:
    SolMap _map;
    std::vector<uint8_t> _mapBytes;
    World _world;
    std::unique_ptr<MissionHost> _mission;
    std::function<void(const std::string &)> _log;
    std::function<void(const std::string &)> _trace;
    uint64_t _cycles = 0;
    float _time = 0;
    // The room in the missions' process each object's position is given in (+0x350), by id; 0 for the zeros.
    std::map<int32_t, uint32_t> _positions;

    uint32_t positionOf(MissionHost &host, const GameObject *o);
};

} // namespace reluva::stlegacy
