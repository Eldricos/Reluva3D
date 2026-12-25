// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/game/game.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace reluva::familyfeud {

/** Ends the command: a script that doesn't fit the game says nothing of the rules. */
[[noreturn]] inline void stop(const std::string &why) {
    std::fprintf(stderr, "%s\n", why.c_str());
    std::exit(1);
}

/** Prints the champions and the sets of questions asked, as a script's games have left them. */
inline void printRecords(const Records &records) {
    for (const Champion &champion : records.champions)
        std::printf("champion %d %s\n", champion.winnings, champion.name.c_str());
    const std::vector<uint8_t> asked = writeQuestionFlags(records.asked);
    std::printf("asked %s\n", std::string(asked.begin(), asked.end()).c_str());
}

/** What the players do and the clock says, a line each: a word, and what goes with it. */
class Script {
public:
    explicit Script(const std::string &path) : _file(path) {
        if (!_file)
            stop(path + " can't be read");
        advance();
    }

    bool atEnd() const { return _word.empty(); }
    /** The next line, if it's that word: what comes after it. */
    std::optional<std::string> take(const std::string &word) {
        if (_word != word)
            return std::nullopt;
        std::string rest = _rest;
        advance();
        return rest;
    }
    /** The same, where nothing else will do. */
    std::string need(const std::string &word) {
        if (const auto rest = take(word))
            return *rest;
        stop("line " + std::to_string(_line) + " is \"" + _word + "\", where the game wants \"" + word + "\"");
    }
    int needNumber(const std::string &word) { return std::atoi(need(word).c_str()); }

private:
    void advance() {
        std::string line;
        std::getline(_file, line);
        ++_line;
        const size_t space = line.find(' ');
        _word = line.substr(0, space);
        _rest = space == std::string::npos ? "" : line.substr(space + 1);
    }

    std::ifstream _file;
    std::string _word;
    std::string _rest;
    int _line = 0;
};

} // namespace reluva::familyfeud
