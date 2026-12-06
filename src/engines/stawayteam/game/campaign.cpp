// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stawayteam/game/campaign.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <sstream>

namespace reluva::stawayteam {

namespace {

// The first line of a save, to know one: its format may change.
const char *const kMagic = "Reluva Star Trek: Away Team save 1";

} // namespace

int missionScore(const MissionObjectives &mission, const std::vector<Objective> &objectives) {
    int score = mission.baseScore;
    for (const Objective &o : objectives)
        if (!o.required && o.status == ObjectiveStatus::kComplete)
            score += o.points;
    return score;
}

std::vector<std::string> foundByScore(const std::map<std::string, ItemDefinition> &items, const Campaign &campaign) {
    std::vector<std::string> found;
    for (const auto &[name, item] : items) {
        // -1: found otherwise (0x5b90c0).
        if (item.startsDiscovered || item.pointsToDiscover < 0 || campaign.score < item.pointsToDiscover)
            continue;
        const auto known = [&](const std::vector<std::string> &list) {
            return std::find(list.begin(), list.end(), name) != list.end();
        };
        if (!known(campaign.discovered) && !known(campaign.toDescribe))
            found.push_back(name);
    }
    return found;
}

std::filesystem::path freeSavePath(const std::filesystem::path &folder) {
    std::filesystem::path path;
    std::error_code ec;
    for (int n = 1; path.empty() || std::filesystem::exists(path, ec); ++n) {
        char file[32];
        std::snprintf(file, sizeof file, "save%03d.sav", n);
        path = folder / file;
    }
    return path;
}

Error writeStartSave(const std::filesystem::path &folder, int mission, const std::string &missionName,
                     const Campaign &campaign) {
    // Its description as the program builds it: "Start -- Mission 01:
    // Klingon Base on Rigel 4" (0x649ba0, 0x5c300b); one save each
    // mission, the last start's (0x5c27b0).
    char name[200];
    std::snprintf(name, sizeof name, "Start -- Mission %02d: %s", mission, missionName.c_str());
    SaveGame save;
    save.name = name;
    save.missionName = missionName;
    save.campaign = campaign;
    save.savedAt = int64_t(std::time(nullptr));
    std::filesystem::path path;
    for (const auto &[file, saved] : listSaveGames(folder))
        if (saved.name == save.name)
            path = file;
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    return writeSaveGame(path.empty() ? freeSavePath(folder) : path, save);
}

Error writeSaveGame(const std::filesystem::path &path, const SaveGame &save) {
    // A line a value, "key=value"; a list's values a line each.
    std::ostringstream out;
    out << kMagic << "\n";
    out << "name=" << save.name << "\n";
    out << "saved=" << save.savedAt << "\n";
    out << "mission name=" << save.missionName << "\n";
    out << "mission=" << save.campaign.mission << "\n";
    out << "score=" << save.campaign.score << "\n";
    out << "time=" << save.campaign.time << "\n";
    out << "mission time=" << save.missionTime << "\n";
    out << "difficulty=" << save.campaign.difficulty << "\n";
    for (const std::string &item : save.campaign.discovered)
        out << "discovered=" << item << "\n";
    for (const std::string &item : save.campaign.toDescribe)
        out << "to describe=" << item << "\n";
    for (const std::string &id : save.campaign.team)
        out << "team=" << id << "\n";
    for (const int banter : save.campaign.banterUsed)
        out << "banter used=" << banter << "\n";
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream file(path, std::ios::binary);
    if (!file)
        return Error::fail("can't write " + path.string());
    file << out.str();
    if (!file)
        return Error::fail("can't write " + path.string());
    // What's beside it: none left of a save written over.
    const auto beside = [&](const char *extension, const std::vector<uint8_t> &bytes) {
        std::filesystem::path to = path;
        to.replace_extension(extension);
        if (bytes.empty()) {
            std::filesystem::remove(to, ec);
            return true;
        }
        std::ofstream f(to, std::ios::binary);
        f.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        return bool(f);
    };
    if (!beside(".state", save.state) ||
        !beside(".png", save.picture.w > 0 ? image::encodePng(save.picture) : std::vector<uint8_t>{}))
        return Error::fail("can't write beside " + path.string());
    return Error::success();
}

void removeSaveGame(const std::filesystem::path &path) {
    std::error_code ec;
    std::filesystem::remove(path, ec);
    for (const char *extension : {".state", ".png"}) {
        std::filesystem::path beside = path;
        beside.replace_extension(extension);
        std::filesystem::remove(beside, ec);
    }
}

Error readSaveGame(const std::filesystem::path &path, SaveGame &out, bool withState) {
    std::ifstream file(path, std::ios::binary);
    std::string line;
    if (!file || !std::getline(file, line) || line != kMagic)
        return Error::fail(path.string() + " isn't a save");
    out = SaveGame{};
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        if (key == "name")
            out.name = value;
        else if (key == "saved")
            out.savedAt = std::strtoll(value.c_str(), nullptr, 10);
        else if (key == "mission name")
            out.missionName = value;
        else if (key == "mission")
            out.campaign.mission = std::atoi(value.c_str());
        else if (key == "score")
            out.campaign.score = std::atoi(value.c_str());
        else if (key == "time")
            out.campaign.time = float(std::atof(value.c_str()));
        else if (key == "mission time")
            out.missionTime = float(std::atof(value.c_str()));
        else if (key == "difficulty")
            out.campaign.difficulty = std::atoi(value.c_str());
        else if (key == "discovered")
            out.campaign.discovered.push_back(value);
        else if (key == "to describe")
            out.campaign.toDescribe.push_back(value);
        else if (key == "team")
            out.campaign.team.push_back(value);
        else if (key == "banter used")
            out.campaign.banterUsed.push_back(std::atoi(value.c_str()));
    }
    if (out.campaign.mission < 1)
        return Error::fail(path.string() + " has no mission");
    const auto beside = [&](const char *extension, std::vector<uint8_t> &bytes) {
        std::filesystem::path from = path;
        from.replace_extension(extension);
        std::ifstream f(from, std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    };
    std::vector<uint8_t> png;
    beside(".png", png);
    if (!png.empty())
        (void)image::decode(png, out.picture);
    if (withState)
        beside(".state", out.state);
    return Error::success();
}

std::vector<std::pair<std::filesystem::path, SaveGame>> listSaveGames(const std::filesystem::path &folder) {
    std::vector<std::pair<std::filesystem::path, SaveGame>> saves;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(folder, ec)) {
        if (entry.path().extension() != ".sav")
            continue;
        SaveGame save;
        if (!readSaveGame(entry.path(), save))
            saves.emplace_back(entry.path(), std::move(save));
    }
    std::stable_sort(saves.begin(), saves.end(),
                     [](const auto &a, const auto &b) { return a.second.savedAt > b.second.savedAt; });
    return saves;
}

} // namespace reluva::stawayteam
