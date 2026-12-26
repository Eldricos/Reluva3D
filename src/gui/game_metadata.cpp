// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#include "gui/game_metadata.h"
#include <sstream>

namespace reluva::metadata {
namespace {
const Record &records() {
    static const Record kData = {
#include "game_metadata.inc"
    };
    return kData;
}
} // namespace

Record parse(const std::string &text) {
    Record result;
    std::istringstream input(text);
    std::string line;
    bool section = false;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        for (unsigned char c : line)
            if ((c < 32 && c != '\t') || c == 127)
                return {};
        const auto first = line.find_first_not_of(" \t");
        if (first == std::string::npos || line[first] == '#' || line[first] == ';')
            continue;
        if (line[first] == '[') {
            if (section || line.substr(first) != "[game]")
                return {};
            section = true;
            continue;
        }
        const auto eq = line.find('=', first);
        if (!section || eq == std::string::npos || eq == first)
            return {};
        const auto key = line.substr(first, eq - first);
        if (key.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789") != std::string::npos ||
            !result.emplace(key, line.substr(eq + 1)).second)
            return {};
    }
    return result;
}
bool valid(const Record &record) {
    for (const auto *key : {"title", "description", "genre", "compatibility", "compatibility_notes"}) {
        const auto it = record.find(key);
        if (it == record.end() || it->second.find_first_not_of(" \t") == std::string::npos)
            return false;
    }
    const auto &status = record.at("compatibility");
    if (status != "complete" && status != "playable" && status != "partial" && status != "experimental" &&
        status != "detection_only" && status != "diagnostic" && status != "viewer_only")
        return false;
    const auto players = record.find("max_players");
    if (players != record.end() && !players->second.empty() &&
        (players->second.size() > 4 || players->second.front() == '0' ||
         players->second.find_first_not_of("0123456789") != std::string::npos))
        return false;
    // A page of the project's docs, opened on its site: no folders above
    // docs/, nothing a URL would need escaping for.
    const auto issues = record.find("known_issues");
    if (issues != record.end() && !issues->second.empty()) {
        const auto &page = issues->second;
        if (page.rfind("docs/", 0) != 0 || page.size() < 9 || page.compare(page.size() - 3, 3, ".md") != 0 ||
            page.find("..") != std::string::npos ||
            page.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./") !=
                std::string::npos)
            return false;
    }
    const auto year = record.find("release_year");
    if (year != record.end() && !year->second.empty() &&
        (year->second.size() != 4 || year->second.find_first_not_of("0123456789") != std::string::npos))
        return false;
    return true;
}
Record lookup(const std::string &engine, const std::string &id) {
    // Parsed once: the launcher asks for every game's as it draws a frame.
    static const std::map<std::string, Record> kParsed = [] {
        std::map<std::string, Record> all;
        for (const auto &[key, text] : records())
            if (Record record = parse(text); valid(record))
                all.emplace(key, std::move(record));
        return all;
    }();
    const bool uk = engine == "clue" && id == "clue-uk";
    const auto it = kParsed.find(engine + "/" + (uk ? "clue" : engine == "testbed" && id.empty() ? "testbed" : id));
    if (it == kParsed.end())
        return {};
    auto result = it->second;
    if (uk) {
        result["title"] = "Cluedo";
        result["alternative_title"] = "Clue";
    }
    return result;
}
std::vector<std::pair<std::string, std::string>> games() {
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto &[key, value] : records())
        out.emplace_back(key.substr(0, key.find('/')), key.substr(key.find('/') + 1));
    return out;
}
std::string invalidRecords() {
    std::string result;
    for (const auto &[key, value] : records())
        if (!valid(parse(value))) {
            if (!result.empty())
                result += ", ";
            result += key;
        }
    return result;
}
} // namespace reluva::metadata
