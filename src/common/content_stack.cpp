// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_stack.h"

#include "common/content_names.h"
#include "common/md5.h"

#include <array>
#include <map>
#include <set>

namespace reluva {

namespace {

void hashSize(Md5 &hash, uint64_t size) {
    std::array<uint8_t, 8> bytes{};
    for (auto &byte : bytes) {
        byte = static_cast<uint8_t>(size);
        size >>= 8;
    }
    hash.update(bytes.data(), bytes.size());
}

void hashText(Md5 &hash, std::string_view text) {
    hashSize(hash, text.size());
    if (!text.empty())
        hash.update(text.data(), text.size());
}

} // namespace

Error ContentStack::add(ContentLayer layer) {
    if (layer.id.empty() || !layer.archive)
        return Error::fail("Content layer needs an ID and an archive");
    for (const auto &existing : _layers)
        if (existing.content.id == layer.id)
            return Error::fail("Duplicate content layer: " + layer.id);

    std::unordered_set<std::string> deletions;
    for (const auto &name : layer.deletions) {
        if (!validContentName(name))
            return Error::fail("Invalid deletion name: " + name);
        const auto key = normalizeArchiveName(name);
        if (isContentManifestName(key))
            continue;
        if (!deletions.insert(key).second)
            return Error::fail("Duplicate normalized deletion: " + name);
    }

    std::map<std::string, std::string> names;
    for (const auto &name : layer.archive->list()) {
        if (!validContentName(name))
            return Error::fail("Invalid content name: " + name);
        const auto key = normalizeArchiveName(name);
        if (isContentManifestName(key))
            continue;
        if (!layer.archive->has(key))
            return Error::fail("Archive lists an inaccessible resource: " + name);
        if (!names.emplace(key, name).second || deletions.count(key))
            return Error::fail("Ambiguous content name: " + name);
    }
    // A visible file cannot also be an implicit directory. Exact whiteouts
    // may remove the conflicting file(s) before a replacement is mounted.
    std::set<std::string> visible;
    for (const auto &name : list())
        visible.insert(normalizeArchiveName(name));
    for (const auto &name : deletions)
        visible.erase(name);
    for (const auto &[key, name] : names)
        visible.insert(key);
    for (const auto &name : visible) {
        for (auto slash = name.find('/'); slash != std::string::npos; slash = name.find('/', slash + 1)) {
            const auto parent = name.substr(0, slash);
            if (visible.count(parent))
                return Error::fail("File/directory content collision: " + parent + " and " + name);
        }
    }
    layer.deletions = std::move(deletions);
    _layers.push_back({std::move(layer), std::move(names)});
    return Error::success();
}

const ContentStack::IndexedLayer *ContentStack::find(std::string_view name) const {
    if (!validContentName(name))
        return nullptr;
    const auto key = normalizeArchiveName(name);
    for (auto it = _layers.rbegin(); it != _layers.rend(); ++it) {
        if (it->content.deletions.count(key))
            return nullptr;
        if (it->names.count(key))
            return &*it;
    }
    return nullptr;
}

std::string ContentStack::source(std::string_view name) const {
    if (const auto *layer = find(name))
        return layer->content.id;
    return {};
}

Error ContentStack::read(std::string_view name, std::vector<uint8_t> &out) const {
    if (const auto *layer = find(name)) {
        std::vector<uint8_t> bytes;
        if (Error e = layer->content.archive->read(normalizeArchiveName(name), bytes))
            return e;
        out = std::move(bytes);
        return Error::success();
    }
    return Error::fail(std::string(name) + " not found");
}

std::vector<std::string> ContentStack::list() const {
    std::map<std::string, std::string> names;
    for (const auto &layer : _layers) {
        for (const auto &name : layer.content.deletions)
            names.erase(name);
        for (const auto &[key, name] : layer.names)
            names[key] = name;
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
        for (const auto &[key, name] : layer.names)
            entries[key].push_back({layer.content.id, false});
        for (const auto &name : layer.content.deletions)
            entries[name].push_back({layer.content.id, true});
    }
    std::vector<ContentConflict> out;
    for (auto &[name, layers] : entries)
        if (layers.size() > 1)
            out.push_back({name, std::move(layers)});
    return out;
}

Error ContentStack::fingerprint(std::string_view context, std::string &out) const {
    Md5 hash;
    hashText(hash, "reluva-content-cache-1");
    hashText(hash, context);
    hashSize(hash, _layers.size());
    for (const auto &layer : _layers) {
        hashText(hash, layer.content.id);
        hashSize(hash, static_cast<uint64_t>(layer.content.kind));
        const std::set<std::string> deletions(layer.content.deletions.begin(), layer.content.deletions.end());
        hashSize(hash, deletions.size());
        for (const auto &name : deletions)
            hashText(hash, name);
        hashSize(hash, layer.names.size());
        for (const auto &[key, name] : layer.names) {
            hashText(hash, key);
            hashText(hash, name);
            std::vector<uint8_t> bytes;
            if (Error e = layer.content.archive->read(key, bytes))
                return Error::fail(layer.content.id + ": " + e.message);
            hashSize(hash, bytes.size());
            if (!bytes.empty())
                hash.update(bytes.data(), bytes.size());
        }
    }
    out = hash.hexDigest();
    return Error::success();
}

} // namespace reluva
