// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/agi/game/save_folder.h"

#include "common/fs.h"
#include "common/stream.h"

#include <system_error>
#include <vector>

namespace reluva::agi {

// 0x5a97
std::string saveFileName(const std::string &gameId, int number) {
    return gameId + "SG." + std::to_string(number);
}

// 0x8ac4
std::array<SaveFolder::Slot, kSaveSlots> SaveFolder::slots(const std::string &gameId) const {
    std::array<Slot, kSaveSlots> found;
    for (size_t i = 0; i < found.size(); ++i) {
        Slot &slot = found[i];
        slot.number = int(i) + 1;
        const auto path = usable() ? fs::findFile(_dir, saveFileName(gameId, slot.number)) : std::nullopt;
        std::vector<uint8_t> file;
        if (!path || !readFile(*path, file))
            continue;
        const SaveHeader header = readSaveHeader(file);
        if (header.gameId != gameId)
            continue;
        std::error_code error;
        slot.taken = true;
        slot.description = header.description;
        slot.time = std::filesystem::last_write_time(*path, error);
    }
    return found;
}

Error SaveFolder::read(const std::string &gameId, int number, SavedGame &out) const {
    const std::string name = saveFileName(gameId, number);
    const auto path = fs::findFile(_dir, name);
    std::vector<uint8_t> file;
    if (!path || !readFile(*path, file))
        return Error::fail(name + " can't be read");
    const Error err = parseSave(file, out);
    return err ? Error::fail(name + ": " + err.message) : err;
}

Error SaveFolder::write(int number, const SavedGame &game) const {
    const std::string name = saveFileName(game.gameId, number);
    const auto inside = fs::pathInside(_dir, name);
    const std::vector<uint8_t> file = writeSave(game);
    if (!usable() || !inside || file.empty())
        return Error::fail(name + " can't be written");
    std::error_code error;
    std::filesystem::create_directories(_dir, error);
    // One copied from the original may be in small letters.
    const std::filesystem::path path = fs::findFile(_dir, name).value_or(*inside);
    std::filesystem::path unfinished = path;
    unfinished += ".new";
    if (!writeFile(unfinished, file))
        return Error::fail(name + " can't be written");
    std::filesystem::rename(unfinished, path, error);
    return error ? Error::fail(name + " can't be written: " + error.message()) : Error::success();
}

bool holdsSaves(const std::string &gameId, const std::filesystem::path &dir) {
    for (int number = 1; number <= kSaveSlots; ++number)
        if (fs::findFile(dir, saveFileName(gameId, number)))
            return true;
    return false;
}

void copySavesOnce(const std::string &gameId, const std::filesystem::path &from, const std::filesystem::path &to) {
    if (to.empty() || holdsSaves(gameId, to))
        return;
    std::vector<std::filesystem::path> found;
    for (int number = 1; number <= kSaveSlots; ++number)
        if (const auto path = fs::findFile(from, saveFileName(gameId, number)))
            found.push_back(*path);
    if (found.empty())
        return;
    std::error_code error;
    std::filesystem::create_directories(to, error);
    for (const std::filesystem::path &path : found)
        std::filesystem::copy_file(path, to / path.filename(), error);
}

} // namespace reluva::agi
