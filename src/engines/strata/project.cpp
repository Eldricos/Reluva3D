// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/project.h"

#include "common/config.h"
#include "common/fs.h"
#include "common/save_replace.h"
#include "engines/strata/formats/map_file.h"

#include <algorithm>
#include <system_error>

namespace reluva::strata {

Error Project::load(const std::filesystem::path &dir, Project &out) {
    out = Project();
    out.dir = dir;
    std::error_code ec;
    const auto file = dir / kProjectFile;
    if (!std::filesystem::is_regular_file(file, ec))
        return Error::fail(std::string("no ") + kProjectFile + " in " + dir.string());
    Config ini;
    if (Error e = ini.load(file))
        return Error::fail(std::string(kProjectFile) + ": " + e.message);
    if (!ini.hasSection("game"))
        return Error::fail(std::string(kProjectFile) + " has no [game] section");
    out.title = ini.get("game", "title", "Untitled");
    out.author = ini.get("game", "author");
    out.version = ini.get("game", "version");
    out.description = ini.get("game", "description");
    for (int i = 1; i <= 9; ++i) {
        const std::string section = "episode" + std::to_string(i);
        if (!ini.hasSection(section))
            continue;
        Episode e{ini.get(section, "title", "Episode " + std::to_string(i)), ini.get(section, "start")};
        if (validMapName(e.start))
            out.episodes.push_back(std::move(e));
    }
    if (out.episodes.empty()) {
        std::string start = ini.get("game", "start");
        if (!validMapName(start)) {
            const auto maps = out.maps();
            start = maps.empty() ? "map01" : maps.front();
        }
        out.episodes.push_back({out.title, start});
    }
    return Error::success();
}

Error Project::save() const {
    std::string text = "[game]\n";
    text += "title=" + title + "\n";
    if (!author.empty())
        text += "author=" + author + "\n";
    if (!version.empty())
        text += "version=" + version + "\n";
    if (!description.empty())
        text += "description=" + description + "\n";
    if (episodes.size() == 1) {
        text += "start=" + episodes[0].start + "\n";
    } else {
        for (size_t i = 0; i < episodes.size(); ++i)
            text += "\n[episode" + std::to_string(i + 1) + "]\ntitle=" + episodes[i].title +
                    "\nstart=" + episodes[i].start + "\n";
    }
    if (!replaceSaveFile(dir / kProjectFile, std::span(reinterpret_cast<const uint8_t *>(text.data()), text.size())))
        return Error::fail(std::string(kProjectFile) + " can't be written");
    return Error::success();
}

std::vector<std::string> Project::maps() const {
    std::vector<std::string> out;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(dir / kMapsFolder, ec)) {
        if (!entry.is_regular_file(ec) || fs::toLower(entry.path().extension().string()) != kMapExtension)
            continue;
        const std::string name = entry.path().stem().string();
        if (validMapName(name))
            out.push_back(name);
    }
    std::stable_sort(out.begin(), out.end());
    return out;
}

std::filesystem::path Project::mapFile(const std::string &name) const {
    // A map's name is matched in any case, as on Windows.
    if (const auto found = fs::findFile(dir / kMapsFolder, name + kMapExtension))
        return *found;
    return dir / kMapsFolder / (name + kMapExtension);
}

bool validMapName(const std::string &name) {
    if (name.empty() || name.size() > 32)
        return false;
    return std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

} // namespace reluva::strata
