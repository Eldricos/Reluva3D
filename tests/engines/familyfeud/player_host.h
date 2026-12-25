// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A player for tests of Family Feud's screens, whose time takes none: it
// answers what the game asks from lists, and notes what's shown and heard.

#include "engines/familyfeud/ui/host.h"

#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::test {

/** The host the screens run on, and the player at it, who leaves when there's nothing left to press. */
class PlayerHost : public familyfeud::Host {
public:
    /** Keys to press when asked for: a choice, a champion, ringing in, and any key at all. */
    ///@{
    void press(familyfeud::Asked asked, std::initializer_list<familyfeud::Key> keys) {
        _keys[asked].insert(_keys[asked].end(), keys);
    }
    void press(familyfeud::Asked asked, const std::string &keys) {
        _keys[asked].insert(_keys[asked].end(), keys.begin(), keys.end());
    }
    ///@}
    /** Types a line, with Return after it. */
    void type(const std::string &line) { press(familyfeud::Asked::kLine, line + '\r'); }
    /** Lets the time for a line run out, before the next one. */
    void letTimePass() { press(familyfeud::Asked::kLine, {kNothing}); }
    /** Lets the computer's family have that many looks before ringing in. */
    void waitToRing(int looks) {
        _keys[familyfeud::Asked::kRing].insert(_keys[familyfeud::Asked::kRing].end(), size_t(looks), kNothing);
    }
    /** Leaves once this many keys, waits and looks for a key have been. */
    void leaveAfter(int steps) { _steps = steps; }

    bool left() const override { return _steps == 0; }
    void wait(const Surface &picture, int sixteenths) override {
        if (!step(picture))
            return;
        waited += sixteenths;
        // A clock that's run out on a line ends it: the next key is for the next.
        if (_passing && sixteenths != 1) {
            _keys[familyfeud::Asked::kLine].pop_front();
            _passing = false;
        }
    }
    familyfeud::Key key(const Surface &picture, familyfeud::Asked asked) override {
        if (!step(picture))
            return familyfeud::kOtherKey;
        const auto key = next(asked);
        if (!key)
            _steps = 0;
        return key.value_or(familyfeud::kOtherKey);
    }
    std::optional<familyfeud::Key> pressed(const Surface &picture, familyfeud::Asked asked) override {
        // Nothing's pressed before it's asked for.
        if (asked == familyfeud::Asked::kAnything || !step(picture))
            return std::nullopt;
        std::deque<familyfeud::Key> &keys = _keys[asked];
        if (asked == familyfeud::Asked::kLine && !keys.empty() && keys.front() == kNothing) {
            _passing = true;
            return std::nullopt;
        }
        const auto key = next(asked);
        return key == kNothing ? std::nullopt : key;
    }
    void play(familyfeud::TuneId tune) override {
        if (!left())
            tunes.push_back(tune);
    }
    void silence() override { ++silenced; }
    void startClock() override { clockRuns = true; }
    void stopClock() override { clockRuns = false; }
    uint16_t ticks() const override { return clock; }

    std::vector<familyfeud::TuneId> tunes;
    int silenced = 0;
    int waited = 0; // sixteenths of a second
    bool clockRuns = false;
    uint16_t clock = 0;
    int shown = 0; // pictures, each time one is
    Surface picture;

private:
    static constexpr familyfeud::Key kNothing = -1;

    bool step(const Surface &showing) {
        if (left())
            return false;
        --_steps;
        ++shown;
        picture = showing;
        return true;
    }
    std::optional<familyfeud::Key> next(familyfeud::Asked asked) {
        std::deque<familyfeud::Key> &keys = _keys[asked];
        if (keys.empty())
            return std::nullopt;
        const familyfeud::Key key = keys.front();
        keys.pop_front();
        return key;
    }

    std::map<familyfeud::Asked, std::deque<familyfeud::Key>> _keys;
    int _steps = -1; // as many as there are
    bool _passing = false;
};

} // namespace reluva::test
