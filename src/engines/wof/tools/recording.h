// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What tools/wof-re/screens.py records of the original, for the commands
// that have Reluva do the same.

#include "common/types.h"
#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/player.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::wof {

/** A line of a recording: what it's of, then its arguments. */
struct RecordedLine {
    std::vector<std::string> words;

    /** Its kind. */
    const std::string &kind() const { return words[0]; }
    /** An argument, from 1; empty or 0 if it isn't there. */
    ///@{
    std::string text(size_t i) const { return i < words.size() ? words[i] : std::string(); }
    int number(size_t i) const;
    ///@}
    /** An argument that's a board: its 52 characters in rows. */
    std::array<std::string, kBoardRows> board(size_t i) const;
    /** The three players, from argument `i` on, five each. */
    Players players(size_t i) const;
};

/** A folder screens.py wrote. */
class Recording {
public:
    /** Reads one of its lists, calls.txt or rounds.txt. @return False if there's nothing in it. */
    bool open(const std::filesystem::path &folder, const std::string &list);

    /** The list's lines. */
    const std::vector<RecordedLine> &lines() const { return _lines; }
    /** The screen a line names; empty if there's none. */
    Surface frame(int number) const;
    /** Saves a picture there, in the game's colours. */
    void save(const std::string &name, const Surface &picture) const;

private:
    std::filesystem::path _folder;
    std::vector<RecordedLine> _lines;
    std::vector<uint8_t> _frames;
};

} // namespace reluva::wof
