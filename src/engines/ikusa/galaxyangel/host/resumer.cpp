// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/host/resumer.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/ikusa/galaxyangel/formats/saved_game.h"
#include "engines/ikusa/galaxyangel/host/screens.h"

#include <chrono>
#include <cstdio>
#include <system_error>

namespace reluva::ikusa::galaxyangel {

namespace {

constexpr int kRows = 11; // in the game's list, a file each
constexpr int kFirstRowY = 88;
constexpr int kRowHeight = 30;
constexpr Resumer::Click kList = {320, 317}; // in the title screen's button whether the album's is below it or not
constexpr Resumer::Click kYes = {260, 247};

constexpr int kSettleFrames = 20; // a screen has to come up before it takes a click
constexpr int kAgainFrames = 45;
constexpr int kMostClicks = 20;
constexpr int kMostFrames = 3600;

} // namespace

std::vector<SavedGameInfo> savedGames(const std::filesystem::path &savePath) {
    std::vector<SavedGameInfo> out;
    for (int row = 1; row <= kRows; ++row) {
        char name[24];
        std::snprintf(name, sizeof name, "save/ga%02d.sav", row);
        const auto path = fs::findFile(savePath, name);
        std::vector<uint8_t> file;
        SavedGame game;
        if (!path || !readFile(*path, file) || readSavedGame(file, game))
            continue;
        std::error_code ec;
        const auto written = std::filesystem::last_write_time(*path, ec);
        int64_t modified = 0;
        if (!ec) {
            const auto age = std::filesystem::file_time_type::clock::now() - written;
            const auto when = std::chrono::system_clock::now() - age;
            modified = std::chrono::duration_cast<std::chrono::seconds>(when.time_since_epoch()).count();
        }
        out.push_back({std::to_string(row), "Chapter " + std::to_string(game.chapter) + ", row " + std::to_string(row),
                       modified});
    }
    return out;
}

std::optional<Resumer::Click> Resumer::next(const x86::Cpu &cpu) {
    if (_state != State::kLoading)
        return std::nullopt;
    const uint32_t kind = shownScreen(cpu).kind;
    if (kind != _kind) {
        _kind = kind;
        _wait = kSettleFrames;
        _clicks = 0;
    }
    // The logo is a movie, and so may be what the saved game goes on with.
    const bool isOnTheWay =
        kind == 0 || kind == kTitle || (kind == kMovie && !_answered) || kind == kSavedGames || kind == kQuestion;
    if (!isOnTheWay) {
        _state = State::kLoaded;
        return std::nullopt;
    }
    if (++_frames > kMostFrames || _clicks > kMostClicks) {
        _state = State::kFailed;
        return std::nullopt;
    }
    if (kind == 0 || --_wait > 0)
        return std::nullopt;
    _wait = kAgainFrames;
    ++_clicks;
    switch (kind) {
    case kSavedGames:
        return Click{kList.x, kFirstRowY + kRowHeight * (_row - 1)};
    case kQuestion:
        _answered = true;
        return kYes;
    default:
        return kList;
    }
}

} // namespace reluva::ikusa::galaxyangel
