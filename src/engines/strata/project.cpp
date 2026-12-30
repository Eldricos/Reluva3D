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

std::vector<std::string> splitFloors(std::string_view text) {
    std::vector<std::string> out;
    std::string name;
    for (size_t i = 0; i <= text.size(); ++i) {
        const char c = i < text.size() ? text[i] : ' ';
        if (c != ' ' && c != ',' && c != '\t') {
            name += c;
            continue;
        }
        if (!name.empty())
            out.push_back(name);
        name.clear();
    }
    return out;
}

std::string joinFloors(const std::vector<std::string> &floors) {
    std::string out;
    for (const std::string &f : floors)
        out += (out.empty() ? "" : " ") + f;
    return out;
}

namespace {

// A floors= list, those that no map could be called left out.
std::vector<std::string> floorList(const std::string &text) {
    std::vector<std::string> out;
    for (std::string &name : splitFloors(text))
        if (validMapName(name))
            out.push_back(std::move(name));
    return out;
}

} // namespace

int Episode::floorOf(std::string_view map) const {
    for (size_t i = 0; i < floors.size(); ++i)
        if (fs::toLower(floors[i]) == fs::toLower(map))
            return int(i) + 1;
    return 0;
}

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
    std::vector<std::string> sections = ini.targets();
    if (ini.hasSection(Config::kGlobalSection))
        sections.push_back(Config::kGlobalSection);
    for (const std::string &section : sections) {
        const bool episode =
            section.size() == 8 && section.rfind("episode", 0) == 0 && section[7] >= '1' && section[7] <= '9';
        std::map<std::string, std::string> rest = ini.values(section);
        if (section == "game") {
            for (const char *known : {"title", "author", "version", "description", "start", "floors"})
                rest.erase(known);
        } else if (episode) {
            for (const char *known : {"title", "start", "floors"})
                rest.erase(known);
        }
        if (!rest.empty())
            out.unknown.emplace_back(section, std::move(rest));
    }
    for (int i = 1; i <= 9; ++i) {
        const std::string section = "episode" + std::to_string(i);
        if (!ini.hasSection(section))
            continue;
        Episode e{ini.get(section, "title", "Episode " + std::to_string(i)), ini.get(section, "start"),
                  floorList(ini.get(section, "floors"))};
        if (validMapName(e.start))
            out.episodes.push_back(std::move(e));
    }
    if (out.episodes.empty()) {
        std::string start = ini.get("game", "start");
        if (!validMapName(start)) {
            const auto maps = out.maps();
            start = maps.empty() ? "map01" : maps.front();
        }
        out.episodes.push_back({out.title, start, floorList(ini.get("game", "floors"))});
    }
    return Error::success();
}

Error Project::save() const {
    for (const Episode &e : episodes) {
        if (!validMapName(e.start))
            return Error::fail("\"" + e.start + "\" can't name a map: letters, digits, _ and - only");
        for (const std::string &f : e.floors)
            if (!validMapName(f))
                return Error::fail("\"" + f + "\" can't name a map: letters, digits, _ and - only");
    }
    std::string text = "[game]\n";
    text += "title=" + title + "\n";
    if (!author.empty())
        text += "author=" + author + "\n";
    if (!version.empty())
        text += "version=" + version + "\n";
    if (!description.empty())
        text += "description=" + description + "\n";
    const auto extra = [&](const std::string &section) {
        for (const auto &[name, values] : unknown)
            if (name == section)
                for (const auto &[key, value] : values)
                    text += key + "=" + value + "\n";
    };
    // One episode named as the game needs no section of its own: load() makes it from [game].
    const bool plain = episodes.size() == 1 && episodes[0].title == title;
    const auto floors = [&](const Episode &e) {
        if (!e.floors.empty())
            text += "floors=" + joinFloors(e.floors) + "\n";
    };
    if (plain) {
        text += "start=" + episodes[0].start + "\n";
        floors(episodes[0]);
    }
    extra("game");
    if (!plain) {
        for (size_t i = 0; i < episodes.size(); ++i) {
            const std::string section = "episode" + std::to_string(i + 1);
            text += "\n[" + section + "]\ntitle=" + episodes[i].title + "\nstart=" + episodes[i].start + "\n";
            floors(episodes[i]);
            extra(section);
        }
    }
    for (const auto &[name, values] : unknown) {
        const bool written = name == "game" || (!plain && name.rfind("episode", 0) == 0 && name.size() == 8 &&
                                                size_t(name[7] - '1') < episodes.size());
        if (written)
            continue;
        text += "\n[" + name + "]\n";
        for (const auto &[key, value] : values)
            text += key + "=" + value + "\n";
    }
    if (!replaceSaveFile(dir / kProjectFile, std::span(reinterpret_cast<const uint8_t *>(text.data()), text.size())))
        return Error::fail(std::string(kProjectFile) + " can't be written");
    return Error::success();
}

namespace {

// The names of the map files in `folder`, sorted.
std::vector<std::string> mapNamesIn(const std::filesystem::path &folder) {
    std::vector<std::string> out;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(folder, ec)) {
        if (!entry.is_regular_file(ec) || fs::toLower(entry.path().extension().string()) != kMapExtension)
            continue;
        const std::string name = entry.path().stem().string();
        if (validMapName(name))
            out.push_back(name);
    }
    std::stable_sort(out.begin(), out.end());
    return out;
}

// A map file's name is matched in any case, as on Windows.
std::filesystem::path mapFileIn(const std::filesystem::path &folder, const std::string &name) {
    if (const auto found = fs::findFile(folder, name + kMapExtension))
        return *found;
    return folder / (name + kMapExtension);
}

} // namespace

std::vector<std::string> Project::maps() const {
    return mapNamesIn(dir / kMapsFolder);
}

std::filesystem::path Project::mapFile(const std::string &name) const {
    return mapFileIn(dir / kMapsFolder, name);
}

std::vector<std::string> Project::prefabs() const {
    return mapNamesIn(dir / kPrefabsFolder);
}

std::filesystem::path Project::prefabFile(const std::string &name) const {
    return mapFileIn(dir / kPrefabsFolder, name);
}

bool validMapName(const std::string &name) {
    if (name.empty() || name.size() > 32)
        return false;
    return std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

} // namespace reluva::strata
