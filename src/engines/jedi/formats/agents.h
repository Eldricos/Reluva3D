// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/world/belongings.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::jedi {

/** The game's three, as its files number them. */
enum class Difficulty { kEasy, kMedium, kHard };

/**
 * A player's agent: a name, and how far the missions have been played.
 * What isn't understood of it, or not used yet, is kept as it is
 * (docs/engines/jedi/games/darkforces/formats/darkpilo-cfg.md).
 */
class Agent {
public:
    static constexpr int kMissions = 14;
    static constexpr size_t kSize = 0x42b;
    /** The most letters that can be typed in; the file has room for 31. */
    static constexpr size_t kNameLength = 18;

    /** Nobody yet: a place in the file for a new agent. */
    Agent();
    /** From the file's bytes. */
    explicit Agent(std::span<const uint8_t, kSize> bytes);

    /** Whether it's nobody. */
    bool empty() const { return _bytes[0] == 0; }
    std::string name() const;
    /** The mission to play next, and the furthest that can be, from 1; reached() is 0 for nobody. */
    ///@{
    int mission() const { return number(kMission); }
    int reached() const { return number(kReached); }
    ///@}
    /** What the next briefing starts with. */
    Difficulty difficulty() const { return difficultyAt(kDifficulty); }
    /** What a mission, from 1, was last finished at. */
    Difficulty finishedAt(int mission) const { return difficultyAt(kDifficulty + size_t(mission)); }

    /** Makes it a new agent, at the first mission. */
    void start(std::string_view name);
    /** What they start their mission with. */
    Belongings carried() const;
    /** Their mission is done, at their difficulty: they go on to the next, if there is one, with what they have now. */
    void finishMission(const Belongings &carried);
    /** Makes it nobody again. */
    void remove();
    void setMission(int mission) { setNumber(kMission, mission); }
    void setReached(int mission) { setNumber(kReached, mission); }
    void setDifficulty(Difficulty difficulty) { _bytes[kDifficulty] = uint8_t(difficulty); }

    const std::array<uint8_t, kSize> &bytes() const { return _bytes; }

private:
    // Where each is in its bytes.
    static constexpr size_t kMission = 0x20;
    static constexpr size_t kReached = 0x24;
    static constexpr size_t kDifficulty = 0x28; // and the 14 missions' after it
    static constexpr size_t kThings = 0x37;     // for each mission, with the weapon in hand and the lives after them
    static constexpr size_t kSupplies = 0x1f7;

    void setCarried(int mission, const Belongings &carried);
    int number(size_t at) const;
    void setNumber(size_t at, int value);
    Difficulty difficultyAt(size_t at) const;

    std::array<uint8_t, kSize> _bytes{};
};

/** All the agents there can be, empty ones among them, in the file's order. */
using Agents = std::array<Agent, 14>;

/** The agents' file (DARKPILO.CFG; docs/engines/jedi/games/darkforces/formats/darkpilo-cfg.md). */
///@{
Error parseAgents(const std::vector<uint8_t> &data, Agents &out);
std::vector<uint8_t> encodeAgents(const Agents &agents);
///@}

} // namespace reluva::jedi
