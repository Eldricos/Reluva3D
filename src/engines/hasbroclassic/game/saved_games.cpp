// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/game/saved_games.h"

#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <system_error>

namespace reluva::hasbroclassic {

namespace {

namespace stdfs = std::filesystem;

const char *const kFolder = "saved games";
const char *const kPlayersFile = "Player_Card9.dat";
constexpr uintmax_t kMostBytes = uintmax_t(1) << 20;

// `relative` as the program finds it: what it has written, or what was there before.
std::optional<stdfs::path> findIn(const stdfs::path &gameDir, const stdfs::path &saveDir, const std::string &relative) {
    if (auto found = fs::findFile(saveDir, relative))
        return found;
    return fs::findFile(gameDir, relative);
}

Error readSmall(const stdfs::path &file, std::vector<uint8_t> &data) {
    std::error_code ec;
    const uintmax_t size = stdfs::file_size(file, ec);
    if (ec || size > kMostBytes || !readFile(file, data))
        return Error::fail(file.filename().string() + " can't be read");
    return Error::success();
}

std::vector<std::string> playersIn(const stdfs::path &gameDir, const stdfs::path &saveDir) {
    std::vector<std::string> names;
    std::vector<uint8_t> data;
    const auto file = findIn(gameDir, saveDir, kPlayersFile);
    if (!file || readSmall(*file, data) || readPlayers(data, names))
        names.clear();
    return names;
}

// The file the program looks for, for that player and game (0x55fde7).
std::string fileName(const SavedGame &save) {
    return save.player + "." + cardGames()[size_t(save.game)].saveEnding;
}

Error open(const stdfs::path &file, const std::vector<std::string> &players, SavedGame &save, int &player) {
    std::vector<uint8_t> data;
    if (Error e = readSmall(file, data))
        return e;
    if (Error e = readSavedGame(data, save))
        return Error::fail(file.filename().string() + ": " + e.message);
    if (fs::toLower(file.filename().string()) != fs::toLower(fileName(save)))
        return Error::fail(file.filename().string() + " isn't named after its player and game");
    player = findPlayer(players, save.player);
    if (player < 0)
        return Error::fail(save.player + " is no longer one of the game's players");
    return Error::success();
}

int64_t writtenAt(const stdfs::path &file) {
    std::error_code ec;
    const auto written = stdfs::last_write_time(file, ec);
    if (ec)
        return 0;
    return std::chrono::duration_cast<std::chrono::seconds>((written - stdfs::file_time_type::clock::now()) +
                                                            std::chrono::system_clock::now().time_since_epoch())
        .count();
}

} // namespace

std::vector<SavedGameInfo> savedGames(const stdfs::path &gameDir, const stdfs::path &saveDir) {
    std::vector<SavedGameInfo> saves;
    const std::vector<std::string> players = playersIn(gameDir, saveDir);
    if (players.empty())
        return saves;
    for (const stdfs::path &dir : {saveDir, gameDir}) {
        const auto folder = fs::findDirectory(dir, kFolder);
        if (!folder)
            continue;
        std::error_code ec;
        for (stdfs::directory_iterator it(*folder, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code kindError;
            if (!it->is_regular_file(kindError))
                continue;
            SavedGame save;
            int player = -1;
            const std::string id = it->path().filename().string();
            const auto taken = [&id](const SavedGameInfo &other) { return fs::toLower(other.id) == fs::toLower(id); };
            if (std::any_of(saves.begin(), saves.end(), taken) || open(it->path(), players, save, player))
                continue;
            saves.push_back({id, save.player + ", " + cardGames()[size_t(save.game)].name, writtenAt(it->path())});
        }
    }
    std::stable_sort(saves.begin(), saves.end(), [](const SavedGameInfo &a, const SavedGameInfo &b) {
        return a.modified != b.modified ? a.modified > b.modified : a.id < b.id;
    });
    return saves;
}

Error openSavedGame(const stdfs::path &gameDir, const stdfs::path &saveDir, const std::string &id, SavedGame &save,
                    int &player) {
    const auto file = id.find_first_of("/\\") == std::string::npos
                          ? findIn(gameDir, saveDir, std::string(kFolder) + "/" + id)
                          : std::nullopt;
    if (!file)
        return Error::fail("The saved game " + id + " is no longer there.");
    if (Error e = open(*file, playersIn(gameDir, saveDir), save, player))
        return Error::fail("The saved game can't be loaded: " + e.message + ".");
    return Error::success();
}

} // namespace reluva::hasbroclassic
