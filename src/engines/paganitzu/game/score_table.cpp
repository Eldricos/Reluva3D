// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/game/score_table.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/save_replace.h"
#include "common/stream.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace reluva::paganitzu {

namespace {

constexpr int kFirstStep = 1111; // the last of the first scores, and between each and the next (0x3f7d)

} // namespace

ScoreTable::ScoreTable(int part, std::filesystem::path saves, std::filesystem::path game)
    : _name("P" + std::to_string(part) + "_HIGH.SCO"), _saves(std::move(saves)), _game(std::move(game)) {
}

void ScoreTable::load(const std::array<std::string, 5> &firstPlayers) {
    for (const std::filesystem::path &folder : {_saves, _game}) {
        const std::optional<std::filesystem::path> file = folder.empty() ? std::nullopt : fs::findFile(folder, _name);
        std::vector<uint8_t> data;
        if (!file || !readFile(*file, data))
            continue;
        const Error err = readHighScores(data, _scores);
        if (!err)
            return;
        log::warning("paganitzu: %s %s", _name.c_str(), err.message.c_str());
    }
    for (size_t i = 0; i < _scores.size(); ++i)
        _scores.at(i) = {firstPlayers.at(i), int(_scores.size() - i) * kFirstStep};
}

// 0x46be
Error ScoreTable::add(const std::string &name, int score) {
    const auto place = std::ranges::find_if(_scores, [&](const HighScore &other) { return other.score < score; });
    if (place == _scores.end())
        return Error::success();
    std::move_backward(place, _scores.end() - 1, _scores.end());
    *place = {name, score};
    const auto file = fs::findFile(_saves, _name);
    return replaceSaveFile(file.value_or(_saves / _name), writeHighScores(_scores))
               ? Error::success()
               : Error::fail(_name + " can't be written");
}

} // namespace reluva::paganitzu
