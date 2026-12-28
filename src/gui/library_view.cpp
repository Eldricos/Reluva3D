// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/library_view.h"
#include "common/fs.h"
#include "gui/game_metadata.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdlib>
#include <exception>

namespace reluva::library {

long long statValue(const Config &config, const std::string &name, const char *key) {
    try {
        return std::max(0LL, std::stoll(config.get(name, key, "0")));
    } catch (const std::exception &) {
        return 0;
    }
}

std::vector<std::string> decodeCollections(const std::string &value) {
    std::vector<std::string> result;
    size_t pos = 0;
    while (pos < value.size()) {
        const auto colon = value.find(':', pos);
        if (colon == std::string::npos || colon == pos || colon - pos > 6)
            break;
        size_t length = 0;
        bool valid = true;
        for (size_t i = pos; i < colon; ++i) {
            if (value[i] < '0' || value[i] > '9') {
                valid = false;
                break;
            }
            length = length * 10 + static_cast<size_t>(value[i] - '0');
        }
        pos = colon + 1;
        if (!valid || !length || length > value.size() - pos)
            break;
        result.push_back(value.substr(pos, length));
        pos += length;
    }
    return result;
}

std::string encodeCollections(const std::vector<std::string> &names) {
    std::string value;
    for (const auto &name : names)
        value += std::to_string(name.size()) + ":" + name;
    return value;
}

bool isFavourite(const Config &config, const std::string &target) {
    return config.get(target, "favourite") == "1";
}

std::string filterValue(const Config &config, const std::string &target, std::string_view key,
                        const std::map<std::string, std::string> &details, bool available) {
    std::string value;
    if (key == "engine")
        value = config.get(target, "engine");
    else if (key == "status")
        value = available ? "Available" : "Missing";
    else if (auto it = details.find(std::string(key)); it != details.end())
        value = it->second;
    return value.empty() ? "Unknown" : value;
}

bool matchesFilter(const Config &config, const std::string &target, const FilterState &filter, bool available) {
    if (!filter.search.empty() &&
        fs::toLower(config.get(target, "description", target)).find(fs::toLower(filter.search)) == std::string::npos)
        return false;
    if (filter.favouritesOnly && !isFavourite(config, target))
        return false;
    if (!filter.collection.empty()) {
        const auto memberships = decodeCollections(config.get(target, "collections"));
        if (std::find(memberships.begin(), memberships.end(), filter.collection) == memberships.end())
            return false;
    }
    if (std::all_of(filter.values.begin(), filter.values.end(), [](const auto &v) { return v.second.empty(); }))
        return true;
    const auto details = metadata::lookup(config.get(target, "engine"), config.get(target, "gameid"));
    for (const auto &[key, value] : filter.values) {
        if (value.empty())
            continue;
        if (filterValue(config, target, key, details, available) != value)
            return false;
    }
    return true;
}

void sortTargets(std::vector<std::string> &targets, const Config &config, const std::map<std::string, Cells> &cells,
                 const std::map<std::string, uint64_t> &installSizes, const SortOrder &order) {
    std::stable_sort(targets.begin(), targets.end(), [&](const std::string &a, const std::string &b) {
        if (order.favouritesFirst && isFavourite(config, a) != isFavourite(config, b))
            return isFavourite(config, a);
        const auto &av = cells.at(a)[order.column];
        const auto &bv = cells.at(b)[order.column];
        if (av.empty() != bv.empty())
            return !av.empty(); // unknown values stay last in either direction
        int cmp = 0;
        if (order.column == kLastPlayed || order.column == kPlayTime || order.column == kDateAdded) {
            const char *key = order.column == kLastPlayed ? "last_played"
                              : order.column == kPlayTime ? "play_seconds"
                                                          : "date_added";
            const auto x = statValue(config, a, key);
            const auto y = statValue(config, b, key);
            cmp = (x > y) - (x < y);
        } else if (order.column == kInstallSize && !av.empty()) {
            const auto x = installSizes.at(a);
            const auto y = installSizes.at(b);
            cmp = (x > y) - (x < y);
        } else if (order.column == kReleaseYear) {
            const auto x = std::strtol(av.c_str(), nullptr, 10);
            const auto y = std::strtol(bv.c_str(), nullptr, 10);
            cmp = (x > y) - (x < y);
        } else {
            cmp = SDL_strcasecmp(av.c_str(), bv.c_str());
        }
        if (!cmp)
            return a < b;
        return order.ascending ? cmp < 0 : cmp > 0;
    });
}

std::string collectionName(const std::string &typed, const std::vector<std::string> &collections,
                           const std::string &current) {
    std::string name = typed;
    const auto first = name.find_first_not_of(" \t");
    name = first == std::string::npos ? "" : name.substr(first, name.find_last_not_of(" \t") - first + 1);
    if (name.find_first_of("\r\n") != std::string::npos ||
        (name != current && std::find(collections.begin(), collections.end(), name) != collections.end()))
        name.clear();
    return name;
}

std::string toggledMembership(const Config &config, const std::string &target, const std::string &collection) {
    auto memberships = decodeCollections(config.get(target, "collections"));
    if (const auto it = std::find(memberships.begin(), memberships.end(), collection); it != memberships.end())
        memberships.erase(it);
    else
        memberships.push_back(collection);
    return encodeCollections(memberships);
}

void renameCollection(Config &config, std::vector<std::string> &collections, const std::string &from,
                      const std::string &to) {
    for (const auto &target : config.targets()) {
        auto memberships = decodeCollections(config.get(target, "collections"));
        std::replace(memberships.begin(), memberships.end(), from, to);
        config.set(target, "collections", encodeCollections(memberships));
    }
    std::replace(collections.begin(), collections.end(), from, to);
    config.set(Config::kGlobalSection, "library_collections", encodeCollections(collections));
}

void deleteCollection(Config &config, std::vector<std::string> &collections, const std::string &name) {
    for (const auto &target : config.targets()) {
        auto memberships = decodeCollections(config.get(target, "collections"));
        std::erase(memberships, name);
        config.set(target, "collections", encodeCollections(memberships));
    }
    std::erase(collections, name);
    config.set(Config::kGlobalSection, "library_collections", encodeCollections(collections));
}

} // namespace reluva::library
