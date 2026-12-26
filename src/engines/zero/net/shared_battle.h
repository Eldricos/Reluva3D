// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/engagement.h"
#include "engines/zero/net/session.h"

#include <array>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero {

/**
 * Plays a session's battle on this machine: gives the player's moves to the
 * session, and everybody's to the battle as the beats come, at an even
 * pace. The player's own soldier is worked out ahead of that, so that they
 * don't feel how far the host is
 * (docs/engines/zero/games/swbf/systems/multiplayer.md).
 */
class SharedBattle {
public:
    /** The player's soldier as they're to see it now, and where from. */
    struct Ahead {
        Fighter fighter;
        SoldierCamera camera;
    };

    /** Both must outlive it. @param engagement New, with nobody in it. */
    SharedBattle(Session &session, Engagement &engagement, const Obstacles &world)
        : _session(session), _engagement(engagement), _world(world) {}

    /** Goes on for a frame, in which the player does this; their turns are the frame's. */
    void update(float seconds, const Orders &own);
    /** What happened in the frame. */
    ///@{
    const std::vector<BattleEvent> &events() const { return _events; }
    const std::vector<ConquestEvent> &news() const { return _news; }
    ///@}
    /** The player in the battle; -1 before they are. */
    int person() const { return _session.seat() < 0 ? -1 : _people[size_t(_session.seat())]; }
    /** Who a character is; empty for nobody who plays. */
    std::string nameOf(int character) const;
    /** Whether it has yet to come up to where the others are, and how far it has, 0 to 1. */
    ///@{
    bool isBehind() const { return _isBehind; }
    float progress() const;
    ///@}
    /** Whether more people are waited for. */
    bool isStill() const { return _beat.isStill; }
    /** How many beats have been played. */
    uint32_t beats() const { return _beats; }
    /** The last checksum that was reported, and after how many beats. */
    const std::pair<uint32_t, uint32_t> &checked() const { return _checked; }
    /** The character somebody in the session is; -1 for none yet. */
    int characterOf(int seat) const;
    /**
     * Has the battle hold the player's soldier as ahead() has it, for
     * looking at and listening to, until the next update().
     */
    void showAhead();
    /** The player's soldier ahead of the battle; none for one who isn't on foot. */
    const std::optional<Ahead> &ahead() const { return _ahead; }

private:
    void act(float seconds, const Orders &own);
    void play(float seconds);
    void step();
    void beginBeat();
    void lookAhead(float seconds);
    void swapOwn();

    Session &_session;
    Engagement &_engagement;
    const Obstacles &_world;
    std::vector<BattleEvent> _events;
    std::vector<ConquestEvent> _news;

    Orders _due;               // since the last beat of the player's own
    float _sinceAct = 0;       // seconds
    std::deque<Moves> _unseen; // sent, and in no beat played yet
    uint32_t _firstUnseen = 0; // the number of the first of those

    BeatCoder _coder;
    std::deque<Session::Dealt> _waiting;
    Beat _beat;
    std::optional<Moves> _ownInBeat; // if any of the player's are in it
    int _steps = kBeatSteps;         // of the beat, played
    uint32_t _beats = 0;
    std::pair<uint32_t, uint32_t> _checked;
    float _toPlay = 0; // steps, by the time
    float _pace = 1;
    size_t _fewest = 0; // steps that waited, lately
    float _sincePace = 0;
    bool _isBehind = true;

    std::array<int, kMostPeople> _people = everyone(-1);
    std::array<std::string, kMostPeople> _names;
    std::optional<Ahead> _ahead;
    bool _isShown = false; // the two are swapped

    static std::array<int, kMostPeople> everyone(int value) {
        std::array<int, kMostPeople> out{};
        out.fill(value);
        return out;
    }
};

} // namespace reluva::zero
