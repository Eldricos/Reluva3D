// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/formats/saves.h"

#include "common/bytes.h"
#include "engines/paganitzu/formats/bsave.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <string_view>

namespace reluva::paganitzu {

namespace {

// Where the game's variables are, in words from the first saved.
constexpr size_t kPlayerAt = 1;
constexpr size_t kExitAt = 2;
constexpr size_t kRoomNumberAt = 3;
constexpr size_t kScoreAt = 7; // a digit each, the ones first
constexpr size_t kScoreDigits = 6;

struct Layout {
    size_t words;  // in the whole file
    size_t roomAt; // the first cell's
};

constexpr std::array<Layout, 3> kLayouts{{{815, 17}, {949, 20}, {1487, 20}}};

} // namespace

Error readSavedGame(std::span<const uint8_t> file, int part, SavedGame &out) {
    std::vector<uint8_t> data;
    if (Error err = readBsave(file, data))
        return err;
    const Layout &layout = kLayouts.at(size_t(part - 1));
    if (data.size() != layout.words * 2)
        return Error::fail("isn't a saved game of Part " + std::to_string(part));
    const auto word = [&](size_t at) { return int(readLE16(&data[at * 2])); };
    SavedGame game;
    game.player = word(kPlayerAt) - 1;
    game.exit = word(kExitAt) - 1;
    game.roomNumber = word(kRoomNumberAt);
    const int cells = int(game.room.size());
    if (game.player < 0 || game.player >= cells || game.exit < 0 || game.exit >= cells)
        return Error::fail("has something outside the room");
    for (size_t i = kScoreDigits; i-- > 0;) {
        const int digit = word(kScoreAt + i);
        if (digit > 9)
            return Error::fail("has a score that isn't a number");
        game.score = game.score * 10 + digit;
    }
    for (size_t cell = 0; cell < game.room.size(); ++cell)
        game.room.at(cell) = uint16_t(word(layout.roomAt + cell));
    out = game;
    return Error::success();
}

Error readHighScores(std::span<const uint8_t> file, HighScores &out) {
    std::string_view rest(reinterpret_cast<const char *>(file.data()), file.size());
    const auto line = [&] {
        const std::string_view text = rest.substr(0, rest.find("\r\n"));
        rest.remove_prefix(std::min(text.size() + 2, rest.size()));
        return text;
    };
    HighScores scores;
    for (HighScore &score : scores)
        score.name = line();
    for (HighScore &score : scores) {
        // BASIC prints a number with a space on each side.
        std::string_view digits = line();
        digits.remove_prefix(std::min(digits.find_first_not_of(' '), digits.size()));
        const char *end = digits.data() + digits.size();
        const auto [stop, bad] = std::from_chars(digits.data(), end, score.score);
        if (bad != std::errc() ||
            std::string_view(stop, size_t(end - stop)).find_first_not_of(' ') != std::string::npos)
            return Error::fail("lacks a score, or has one that isn't a number");
    }
    out = std::move(scores);
    return Error::success();
}

std::vector<uint8_t> writeHighScores(const HighScores &scores) {
    std::string text;
    for (const HighScore &score : scores)
        text += score.name + "\r\n";
    for (const HighScore &score : scores)
        text += " " + std::to_string(score.score) + " \r\n";
    return {text.begin(), text.end()};
}

} // namespace reluva::paganitzu
