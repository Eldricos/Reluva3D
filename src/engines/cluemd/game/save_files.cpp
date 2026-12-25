// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/save_files.h"

#include "common/fs.h"
#include "common/save_replace.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/cluemd/game/game_data.h"

#include <algorithm>
#include <chrono>
#include <optional>
#include <system_error>

namespace reluva::cluemd {

namespace stdfs = std::filesystem;

namespace {

constexpr size_t kLongestExtension = 3;

// Neither a link nor a folder.
bool isPlainFile(const stdfs::path &file) {
    std::error_code ec;
    return stdfs::symlink_status(file, ec).type() == stdfs::file_type::regular;
}

int64_t writtenAt(const stdfs::path &file) {
    std::error_code ec;
    const auto time = stdfs::last_write_time(file, ec);
    if (ec)
        return 0;
    const auto ago = stdfs::file_time_type::clock::now() - time;
    const auto then = std::chrono::system_clock::now() - ago;
    return std::chrono::duration_cast<std::chrono::seconds>(then.time_since_epoch()).count();
}

} // namespace

bool isSaveNameLetter(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           std::string_view("!#$%&'()-@^_`{}~").find(c) != std::string_view::npos;
}

bool isSaveName(std::string_view name) {
    const size_t dot = std::min(name.find('.'), name.size());
    const std::string_view stem = name.substr(0, dot);
    const std::string_view extension = name.substr(std::min(dot + 1, name.size()));
    if (stem.empty() || stem.size() > kLongestSaveName - kLongestExtension - 1 ||
        extension.size() > kLongestExtension || name.ends_with('.') || !std::ranges::all_of(stem, isSaveNameLetter) ||
        !std::ranges::all_of(extension, isSaveNameLetter))
        return false;
    // Windows still has these, whatever the extension.
    const bool numbered =
        stem.size() == 4 && (stem.starts_with("COM") || stem.starts_with("LPT")) && stem[3] >= '0' && stem[3] <= '9';
    return !numbered && stem != "CON" && stem != "PRN" && stem != "AUX" && stem != "NUL";
}

std::vector<std::string> saveNames(const stdfs::path &folder, const Board &board) {
    std::vector<std::string> names;
    std::error_code ec;
    for (stdfs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        const std::u8string found = it->path().filename().u8string();
        const std::string name = text::toUpper(std::string(found.begin(), found.end()));
        SavedGame game;
        if (isSaveName(name) && std::ranges::find(names, name) == names.end() &&
            !loadSavedGame(folder, name, board, game))
            names.push_back(name);
    }
    std::ranges::sort(names);
    return names;
}

Error loadSavedGame(const stdfs::path &folder, std::string_view name, const Board &board, SavedGame &out) {
    const std::optional<stdfs::path> file = isSaveName(name) ? fs::findFile(folder, name) : std::nullopt;
    if (!file)
        return Error::fail("There's no saved game " + std::string(name));
    std::error_code ec;
    std::vector<uint8_t> bytes;
    if (!isPlainFile(*file) || stdfs::file_size(*file, ec) != kSavedGameSize || ec || !readFile(*file, bytes))
        return Error::fail(std::string(name) + " isn't a saved game");
    if (const Error err = readSavedGame(bytes, board, out))
        return Error::fail(std::string(name) + ": " + err.message);
    return Error::success();
}

Error storeSavedGame(const stdfs::path &folder, std::string_view name, const SavedGame &game) {
    if (folder.empty() || !isSaveName(name))
        return Error::fail("No game can be saved as " + std::string(name));
    const stdfs::path file = fs::findFile(folder, name).value_or(folder / name);
    return replaceSaveFile(file, writeSavedGame(game)) ? Error::success()
                                                       : Error::fail(std::string(name) + " can't be written");
}

std::vector<SavedGameInfo> describeSavedGames(const stdfs::path &dir, const stdfs::path &folder) {
    std::vector<SavedGameInfo> out;
    ProgramData program;
    if (folder.empty() || loadProgramData(dir, program))
        return out;
    for (const std::string &name : saveNames(folder, program.board)) {
        SavedGame game;
        if (loadSavedGame(folder, name, program.board, game))
            continue;
        std::string label = name + ": choosing the players";
        if (game.match) {
            const Player &player = game.players[size_t(game.match->current)];
            label = name + ": " + program.text.suspects[size_t(game.match->current)] +
                    (player.name.empty() ? "" : " (" + player.name + ")") + " to move";
        }
        out.push_back({name, label, writtenAt(*fs::findFile(folder, name))});
    }
    return out;
}

} // namespace reluva::cluemd
