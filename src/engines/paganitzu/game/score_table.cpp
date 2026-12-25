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
#include <vector>

namespace reluva::paganitzu {

namespace {

const char *const kFileName = "P1_HIGH.SCO";
constexpr int kFirstStep = 1111; // the last of the first scores, and between each and the next (0x3f7d)

} // namespace

void ScoreTable::load(const std::array<std::string, 5> &firstPlayers) {
    for (const std::filesystem::path &folder : {_saves, _game}) {
        const std::optional<std::filesystem::path> file =
            folder.empty() ? std::nullopt : fs::findFile(folder, kFileName);
        std::vector<uint8_t> data;
        if (!file || !readFile(*file, data))
            continue;
        const Error err = readHighScores(data, _scores);
        if (!err)
            return;
        log::warning("paganitzu: %s %s", kFileName, err.message.c_str());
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
    const auto file = fs::findFile(_saves, kFileName);
    return replaceSaveFile(file.value_or(_saves / kFileName), writeHighScores(_scores))
               ? Error::success()
               : Error::fail(std::string(kFileName) + " can't be written");
}

} // namespace reluva::paganitzu
