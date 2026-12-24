// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/game/game_data.h"

#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>

namespace reluva::starfighter {

Error GameData::open(const std::filesystem::path &dir) {
    _packfiles.clear();
    _files.clear();
    const auto game = fs::findDirectory(dir, "Game");
    if (!game)
        return Error::fail("Star Wars: Starfighter's files aren't in " + dir.string());
    for (const char *name : {"english.pak", "resource.pak", "common.pak"}) {
        Packfile pak;
        if (Error err = pak.open(fs::findFile(*game, name).value_or(*game / name)))
            return Error::fail(std::string(name) + ": " + err.message);
        for (const Packfile::Entry &entry : pak.entries()) {
            const std::string file = entry.name.substr(entry.name.rfind('\\') + 1);
            _files.emplace(fs::toLower(file), File{file, _packfiles.size(), entry, {}});
        }
        _packfiles.push_back(std::move(pak));
    }
    std::vector<std::filesystem::path> streams;
    std::error_code ec;
    if (const auto folder = fs::findDirectory(*game, "Streams"))
        for (const auto &item : std::filesystem::recursive_directory_iterator(*folder, ec))
            if (item.is_regular_file(ec))
                streams.push_back(item.path());
    std::stable_sort(streams.begin(), streams.end(), [](const auto &a, const auto &b) {
        return fs::windowsNameLess(a.generic_string(), b.generic_string());
    });
    for (const std::filesystem::path &path : streams) {
        const std::string file = path.filename().string();
        _files.emplace(fs::toLower(file), File{file, kOnDisk, {}, path});
    }
    return Error::success();
}

std::vector<const GameData::File *> GameData::filesEnding(std::string_view ending) const {
    std::vector<const File *> out;
    for (const auto &[name, file] : _files)
        if (name.ends_with(ending))
            out.push_back(&file);
    return out;
}

const GameData::File *GameData::find(std::string_view name) const {
    const auto it = _files.find(fs::toLower(name));
    return it != _files.end() ? &it->second : nullptr;
}

Error GameData::read(const File &file, std::vector<uint8_t> &out) const {
    if (file.packfile != kOnDisk)
        return _packfiles[file.packfile].read(file.entry, out);
    return readFile(file.onDisk, out) ? Error::success() : Error::fail("Couldn't read " + file.onDisk.string());
}

Error GameData::readText(const File &file, std::string &out) const {
    std::vector<uint8_t> bytes;
    Error err = read(file, bytes);
    out.assign(bytes.begin(), bytes.end());
    return err;
}

} // namespace reluva::starfighter
