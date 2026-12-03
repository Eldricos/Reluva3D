// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_stack.h"

#include <map>

namespace reluva {

namespace {

bool validName(std::string_view name) {
    if (name.empty() || name.front() == '/' || name.front() == '\\' ||
        name.find(':') != std::string_view::npos || name.find('\0') != std::string_view::npos)
        return false;
    while (!name.empty()) {
        const size_t end = name.find_first_of("/\\");
        const auto part = name.substr(0, end);
        if (part.empty() || part == "." || part == "..")
            return false;
        if (end == std::string_view::npos)
            return true;
        name.remove_prefix(end + 1);
    }
    return false;
}

} // namespace

Error ContentStack::add(ContentLayer layer) {
    if (layer.id.empty() || !layer.archive)
        return Error::fail("Content layer needs an ID and an archive");
    for (const auto &existing : _layers)
        if (existing.id == layer.id)
            return Error::fail("Duplicate content layer: " + layer.id);

    std::unordered_set<std::string> deletions;
    for (const auto &name : layer.deletions) {
        if (!validName(name))
            return Error::fail("Invalid deletion name: " + name);
        deletions.insert(normalizeArchiveName(name));
    }

    std::unordered_set<std::string> names;
    for (const auto &name : layer.archive->list()) {
        if (!validName(name))
            return Error::fail("Invalid content name: " + name);
        const auto key = normalizeArchiveName(name);
        if (!names.insert(key).second || deletions.count(key))
            return Error::fail("Ambiguous content name: " + name);
    }
    layer.deletions = std::move(deletions);
    _layers.push_back(std::move(layer));
    return Error::success();
}

const ContentLayer *ContentStack::find(std::string_view name) const {
    if (!validName(name))
        return nullptr;
    const auto key = normalizeArchiveName(name);
    for (auto it = _layers.rbegin(); it != _layers.rend(); ++it) {
        if (it->deletions.count(key))
            return nullptr;
        if (it->archive->has(key))
            return &*it;
    }
    return nullptr;
}

std::string_view ContentStack::source(std::string_view name) const {
    if (const auto *layer = find(name))
        return layer->id;
    return {};
}

Error ContentStack::read(std::string_view name, std::vector<uint8_t> &out) const {
    if (const auto *layer = find(name))
        return layer->archive->read(normalizeArchiveName(name), out);
    return Error::fail(std::string(name) + " not found");
}

std::vector<std::string> ContentStack::list() const {
    std::map<std::string, std::string> names;
    for (const auto &layer : _layers) {
        for (const auto &name : layer.deletions)
            names.erase(name);
        for (auto &name : layer.archive->list())
            names[normalizeArchiveName(name)] = std::move(name);
    }
    std::vector<std::string> out;
    out.reserve(names.size());
    for (auto &[key, name] : names)
        out.push_back(std::move(name));
    return out;
}

std::vector<ContentConflict> ContentStack::conflicts() const {
    std::map<std::string, std::vector<ContentContribution>> entries;
    for (const auto &layer : _layers) {
        for (const auto &name : layer.archive->list())
            entries[normalizeArchiveName(name)].push_back({layer.id, false});
        for (const auto &name : layer.deletions)
            entries[name].push_back({layer.id, true});
    }
    std::vector<ContentConflict> out;
    for (auto &[name, layers] : entries)
        if (layers.size() > 1)
            out.push_back({name, std::move(layers)});
    return out;
}

} // namespace reluva
