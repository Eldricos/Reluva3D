// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/game/game_files.h"

#include "common/fs.h"
#include "engines/stacademy/formats/dat.h"

#include <algorithm>
#include <cctype>
#include <memory>

namespace reluva::stacademy {

Error GameFiles::open(const std::filesystem::path &folder) {
    _files.clear();
    _names.clear();
    int priority = 3;
    for (const char *name : {"data.dat", "music.dat"}) {
        const auto path = fs::findFile(folder, name);
        if (!path) {
            if (priority == 3)
                return Error::fail(folder.generic_string() + " has no data.dat");
            continue;
        }
        auto archive = std::make_unique<DatArchive>();
        if (Error e = archive->open(*path))
            return e;
        _files.add(std::move(archive), --priority);
    }
    auto loose = std::make_unique<DirectoryArchive>();
    if (Error e = loose->open(folder))
        return e;
    _files.add(std::move(loose), 0);
    _names = _files.list();
    return Error::success();
}

std::vector<std::string> GameFiles::namesOf(const std::vector<std::string> &extensions) const {
    std::vector<std::string> out;
    for (const std::string &name : _names) {
        const std::string low = normalizeArchiveName(name);
        for (const std::string &extension : extensions)
            if (low.size() > extension.size() &&
                low.compare(low.size() - extension.size(), extension.size(), extension) == 0) {
                out.push_back(name);
                break;
            }
    }
    return out;
}

bool isFilmName(std::string_view name) {
    const std::string low = normalizeArchiveName(name);
    if (low.size() < 5 || low[low.size() - 4] != '.')
        return false;
    const std::string extension = low.substr(low.size() - 3);
    return extension == "mve" ||
           std::all_of(extension.begin(), extension.end(), [](char c) { return std::isdigit(uint8_t(c)) != 0; });
}

} // namespace reluva::stacademy
