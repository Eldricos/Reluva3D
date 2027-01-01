// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a tool does to a game it plays: input given at times, pictures
// saved, and when it ends (play.cpp, together.cpp).

#pragma once

#include "engines/hasbroclassic/host/player.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::hasbroclassic {

/** Something to do this many seconds after the start. */
struct Step {
    double at = 0;
    enum class Kind { kShot, kMove, kPress, kRelease, kKeyDown, kKeyUp } kind = Kind::kShot;
    std::string file; // a shot's
    int x = 0;
    int y = 0;
    uint32_t key = 0;
};

/** Places clicked in turn, over and over, for as long as the game goes on. */
struct Sweep {
    double from = 0;
    double every = 0;
    std::vector<std::pair<int, int>> places;
    size_t next = 0;
    bool held = false; // the button is down, on `next`
};

/** What a player is given on the command line, and does as the game runs. */
class Script {
public:
    std::string saveDir;
    double seconds = 60;
    bool withCd = true;
    bool skipMovies = false;
    bool hurried = false;

    /**
     * Reads the option at `args[a]`, moving `a` to its last word.
     * @return False, with the reason in `error`, if it isn't one of these
     *         or lacks something.
     */
    bool parse(const std::vector<std::string> &args, size_t &a, std::string &error);
    /** Once all are read, before the first turn(): false, with the reason in `error`, if one is missing. */
    bool ready(std::string &error);
    /** Sets `player` up as the options say, before its start(). */
    void setUp(Player &player) const;
    /** Gives the input that's due `now` seconds after the start, and saves the pictures. */
    void turn(Player &player, double now, const std::vector<uint32_t> &picture);
    /** Saves the last picture, if asked to. */
    void end(const std::vector<uint32_t> &picture);

private:
    void lookForEnd(double now);

    std::vector<Step> _steps;
    std::vector<Sweep> _sweeps;
    std::string _lastShot;
    double _afterPlayed = -1; // seconds to go on for once a game is over; below 0: to the end of the run
    int _playedBefore = 0;
    double _nextLook = 0;
    size_t _next = 0;
};

} // namespace reluva::hasbroclassic
