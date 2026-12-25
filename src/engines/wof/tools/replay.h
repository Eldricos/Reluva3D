// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Games played again by the keys someone pressed: for the commands that
// compare them with the original's, and the game-files test.

#include "engines/wof/formats/champions.h"
#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/game.h"
#include "engines/wof/game_data.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::wof {

/** The original's timer isn't running while files are read and the players are asked for. */
struct Moment {
    size_t part = 0; // how often it had been started or stopped
    bool timed = false;
    int tick = 0;
};

/** A picture's checksum: FNV-1a, 64 bits, as 16 hex digits. */
std::string checksum(const std::vector<uint8_t> &pixels);

/** What was heard, and when. */
struct Heard {
    Moment at;
    std::string name;
};

/** Adds it, unless it's a silence and nothing has played since the last. */
void hear(std::vector<Heard> &sounds, Heard sound);

/** What was seen, and when. */
struct Shown {
    Moment at;
    int frame = 0; // the original's
    std::vector<uint8_t> pixels;
};

/** A key, and when it was pressed. */
struct Pressed {
    size_t shown = 0; // how many screens had been shown
    int tick = 0;     // since the last of them
    uint32_t key = 0;
    bool thrownAway = false; // it came while nothing was asked
    int seed = -1;           // what it gave the random numbers, if it did
};

/** The letter that's right, for a key of an answer: the puzzles are the game's, so they aren't written down. */
constexpr uint32_t kRightLetter = '~';

/** Everything pressed from the title on, and how it ended. */
struct Session {
    std::vector<Pressed> keys;
    bool left = false;  // whether it was left, or only stopped being watched
    size_t screens = 0; // how many there were by then
    int rest = 0;       // the ticks from the last of them until then

    /** What it began with, but for the puzzles and the pictures. */
    ///@{
    bool allUsed = false; // the puzzles, or none
    std::vector<Champion> champions;
    ///@}

    /** Reads or writes it as text. @return False if it can't be, or isn't one. */
    ///@{
    bool read(const std::filesystem::path &file);
    bool write(const std::filesystem::path &file) const;
    ///@}
};

/** Plays a session. */
class Replay {
public:
    /** `data` must outlive it. */
    explicit Replay(const GameData &data);

    /** Plays it to its end, or until nothing has happened for a minute. */
    void play(const Session &session);

    /** What came of it: ticks are counted from the title. */
    ///@{
    const std::vector<Shown> &shown() const { return _shown; }
    const std::vector<Heard> &heard() const { return _heard; }
    bool left() const { return _game.left(); }
    ///@}
    /** The keys, with those of a right answer as kRightLetter. */
    const std::vector<Pressed> &pressed() const { return _pressed; }
    /** What the game last saved. */
    ///@{
    const Puzzles &puzzles() const { return _puzzles; }
    const std::vector<Champion> &champions() const { return _champions; }
    ///@}

private:
    void press(Pressed press, uint64_t ms);
    void look();
    bool isDue(const Pressed &press) const;
    bool isUntimed() const;

    Puzzles _puzzles;
    std::vector<Champion> _champions;
    std::vector<Shown> _shown;
    std::vector<Heard> _heard;
    std::vector<Pressed> _pressed;
    int _tick = 0;
    Game _game;
};

} // namespace reluva::wof
