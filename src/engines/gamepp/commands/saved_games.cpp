// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/saved_games.h"

#include "common/fs.h"
#include "common/save_replace.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/zip.h"
#include "engines/gamepp/commands/values.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kSaveGame = 0x382;
constexpr uint32_t kMagic = 0x47534647; // "GFSG"
constexpr uint32_t kVersion = 3;        // another one's games can't be read
constexpr uint32_t kLongestName = 256;

bool readHeader(ReadStream &in, std::string &name) {
    Serializer s(&in, nullptr);
    uint32_t magic = 0;
    uint32_t version = 0;
    s.syncAsUint32(magic);
    s.syncAsUint32(version);
    if (magic != kMagic || version != kVersion)
        return false;
    s.syncString(name);
    return !s.err() && name.size() <= kLongestName;
}

} // namespace

std::optional<std::string> savedGameName(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    std::vector<uint8_t> start(3 * sizeof(uint32_t) + kLongestName);
    in.read(reinterpret_cast<char *>(start.data()), std::streamsize(start.size()));
    start.resize(size_t(in.gcount()));
    MemoryReadStream from(std::move(start));
    std::string name;
    return readHeader(from, name) ? std::optional(name) : std::nullopt;
}

std::filesystem::path savedGamesIn(const std::filesystem::path &saveFolder) {
    return saveFolder / "Saved Games";
}

std::vector<SavedGameInfo> savedGames(const std::filesystem::path &saveFolder) {
    std::vector<SavedGameInfo> out;
    const auto now = std::filesystem::file_time_type::clock::now();
    const auto today = std::chrono::system_clock::now().time_since_epoch();
    for (int32_t i = 0; i < SavedGameCommands::kSlots; ++i) {
        const std::filesystem::path file = SavedGameCommands::fileOf(savedGamesIn(saveFolder), i);
        const auto name = savedGameName(file);
        std::error_code failed;
        const auto when = std::filesystem::last_write_time(file, failed);
        if (name && !failed)
            out.push_back({std::to_string(i), *name,
                           std::chrono::duration_cast<std::chrono::seconds>(when - now + today).count()});
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const SavedGameInfo &a, const SavedGameInfo &b) { return a.modified > b.modified; });
    return out;
}

std::filesystem::path SavedGameCommands::fileOf(const std::filesystem::path &folder, int32_t slot) {
    return folder / text::format("save%02d.reluva", slot);
}

SavedGameCommands::SavedGameCommands(ScriptMachine &machine, std::filesystem::path folder)
    : _folder(std::move(folder)) {
    const auto isSlot = [](int32_t slot) { return slot >= 0 && slot < kSlots; };
    list();
    machine.setCommand(kSaveGame, 0xa, [this](ScriptCall &) { list(); });
    machine.setCommand(kSaveGame, 0x14, [](ScriptCall &c) { *c.at(0) = uint32_t(kSlots); });
    machine.setCommand(kSaveGame, 0x1e, [this, isSlot](ScriptCall &c) {
        const int32_t slot = c.integer(kPart);
        c.machine.setString(c.at(0), isSlot(slot) ? _names[size_t(slot)] : std::string());
    });
    machine.setCommand(kSaveGame, 0x28, [this, isSlot](ScriptCall &c) {
        if (isSlot(c.integer(0)))
            _load = c.integer(0);
    });
    // Its last two values are always 0 in the game's scripts.
    machine.setCommand(kSaveGame, 0x32, [this, isSlot](ScriptCall &c) {
        if (isSlot(c.integer(kPart)))
            _save = Request{c.integer(kPart), c.string(0).substr(0, kLongestName)};
    });
    machine.setCommand(kSaveGame, 0x3c, [this, isSlot](ScriptCall &c) {
        const int32_t slot = c.integer(0);
        if (!isSlot(slot) || _names[size_t(slot)].empty())
            return;
        std::error_code ignored;
        std::filesystem::remove(fileOf(_folder, slot), ignored);
        _names[size_t(slot)].clear();
    });
}

void SavedGameCommands::list() {
    for (int32_t i = 0; i < kSlots; ++i)
        _names[size_t(i)] = savedGameName(fileOf(_folder, i)).value_or(std::string());
}

Error SavedGameCommands::write(const Request &request, const std::vector<uint8_t> &game) {
    MemoryWriteStream out;
    Serializer s(nullptr, &out);
    uint32_t magic = kMagic;
    uint32_t version = kVersion;
    std::string name = request.name;
    s.syncAsUint32(magic);
    s.syncAsUint32(version);
    s.syncString(name);
    uint32_t check = crc32(game.data(), game.size());
    s.syncAsUint32(check);
    const std::filesystem::path file = fileOf(_folder, request.slot);
    if (!replaceSaveFile(file, out.data(), game))
        return Error::fail(file.string() + " can't be written");
    _names[size_t(request.slot)] = name;
    return Error::success();
}

Error SavedGameCommands::read(int32_t slot, std::vector<uint8_t> &game) const {
    const std::filesystem::path file = fileOf(_folder, slot);
    if (!readFile(file, game))
        return Error::fail(file.string() + " can't be read");
    MemoryReadStream in(game);
    std::string name;
    if (!readHeader(in, name))
        return Error::fail(file.string() + " isn't a saved game of this version");
    uint32_t check = 0;
    Serializer(&in, nullptr).syncAsUint32(check);
    game.erase(game.begin(), game.begin() + ptrdiff_t(in.pos()));
    if (check != crc32(game.data(), game.size()))
        return Error::fail(file.string() + " is damaged");
    return Error::success();
}

} // namespace reluva::gamepp
