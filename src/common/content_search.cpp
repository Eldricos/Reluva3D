// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_search.h"

#include "common/content_names.h"
#include "common/fs.h"
#include "common/mod_directory_archive.h"

#include <algorithm>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <unordered_map>

namespace reluva {

namespace {

class HiddenNamesArchive : public Archive {
public:
    HiddenNamesArchive(std::unique_ptr<Archive> inner, std::function<bool(std::string_view)> hidden)
        : _inner(std::move(inner)), _hidden(std::move(hidden)) {}

    std::vector<std::string> list() const override {
        std::vector<std::string> names;
        for (auto &name : _inner->list())
            if (!hides(name))
                names.push_back(std::move(name));
        return names;
    }
    bool has(std::string_view name) const override { return !hides(name) && _inner->has(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        if (hides(name))
            return Error::fail("Not found: " + std::string(name));
        return _inner->read(name, out);
    }
    Error readRange(std::string_view name, uint64_t offset, uint64_t length, uint64_t limit,
                    std::vector<uint8_t> &out) const override {
        if (hides(name))
            return Error::fail("Not found: " + std::string(name));
        return _inner->readRange(name, offset, length, limit, out);
    }
    Error openReader(std::string_view name, ContentReadBudget budget,
                     std::unique_ptr<ContentReader> &out) const override {
        if (hides(name))
            return Error::fail("Not found: " + std::string(name));
        return _inner->openReader(name, budget, out);
    }
    std::string describe() const override { return _inner->describe(); }
    const Archive &underlying() const override { return _inner->underlying(); }

private:
    bool hides(std::string_view name) const { return _hidden(normalizeArchiveName(name)); }

    std::unique_ptr<Archive> _inner;
    std::function<bool(std::string_view)> _hidden;
};

// What one official layer leaves of an archive below it: deleted names
// gone, and each rename's file shown under its new name only.
class OfficialChangesArchive : public Archive {
public:
    struct Changes {
        std::set<std::string> deletions;                      // normalized; '/' ends a folder
        std::map<std::string, std::string> sources;           // normalized from -> to as spelled
        std::unordered_map<std::string, std::string> targets; // normalized to -> normalized from
    };

    OfficialChangesArchive(std::unique_ptr<Archive> inner, std::shared_ptr<const Changes> changes)
        : _inner(std::move(inner)), _changes(std::move(changes)) {}

    std::vector<std::string> list() const override {
        std::vector<std::string> names;
        for (auto &name : _inner->list()) {
            const auto key = normalizeArchiveName(name);
            if (deleted(key))
                continue;
            if (const auto it = _changes->sources.find(key); it != _changes->sources.end())
                names.push_back(it->second);
            else if (!_changes->targets.count(key))
                names.push_back(std::move(name));
        }
        return names;
    }
    bool has(std::string_view name) const override {
        const auto inner = shown(name);
        return inner && _inner->has(*inner);
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto inner = shown(name);
        if (!inner)
            return Error::fail("Not found: " + std::string(name));
        return _inner->read(*inner, out);
    }
    Error readRange(std::string_view name, uint64_t offset, uint64_t length, uint64_t limit,
                    std::vector<uint8_t> &out) const override {
        const auto inner = shown(name);
        if (!inner)
            return Error::fail("Not found: " + std::string(name));
        return _inner->readRange(*inner, offset, length, limit, out);
    }
    Error openReader(std::string_view name, ContentReadBudget budget,
                     std::unique_ptr<ContentReader> &out) const override {
        const auto inner = shown(name);
        if (!inner)
            return Error::fail("Not found: " + std::string(name));
        return _inner->openReader(*inner, budget, out);
    }
    std::string describe() const override { return _inner->describe(); }
    const Archive &underlying() const override { return _inner->underlying(); }

private:
    bool deleted(const std::string &key) const { return contentDeletionHides(_changes->deletions, key); }
    // The inner name `name` reads, if the layer leaves it one.
    std::optional<std::string> shown(std::string_view name) const {
        auto key = normalizeArchiveName(name);
        if (deleted(key))
            return std::nullopt;
        if (const auto it = _changes->targets.find(key); it != _changes->targets.end())
            return it->second;
        if (_changes->sources.count(key))
            return std::nullopt;
        return key;
    }

    std::unique_ptr<Archive> _inner;
    std::shared_ptr<const Changes> _changes;
};

SearchSet::View officialChangesView(const OfficialContent &item) {
    auto changes = std::make_shared<OfficialChangesArchive::Changes>();
    for (const auto &name : item.deletions)
        changes->deletions.insert(normalizeArchiveName(name));
    for (const auto &[from, to] : item.renames) {
        changes->sources.emplace(normalizeArchiveName(from), to);
        changes->targets.emplace(normalizeArchiveName(to), normalizeArchiveName(from));
    }
    return [changes = std::shared_ptr<const OfficialChangesArchive::Changes>(std::move(changes))](
               std::unique_ptr<Archive> inner) -> std::unique_ptr<Archive> {
        return std::make_unique<OfficialChangesArchive>(std::move(inner), changes);
    };
}

} // namespace

std::unique_ptr<Archive> hideContentNames(std::unique_ptr<Archive> archive,
                                          std::function<bool(std::string_view name)> hidden) {
    return std::make_unique<HiddenNamesArchive>(std::move(archive), std::move(hidden));
}

std::vector<ContentSearchLayer> officialSearchLayers(const std::vector<OfficialContent> &official) {
    std::vector<ContentSearchLayer> layers;
    for (const auto &item : official)
        layers.push_back({"official:" + item.id, item.kind, item.folder, nullptr, {}});
    return layers;
}

std::vector<ContentSearchLayer> contentSearchLayers(const ContentSession &session) {
    auto layers = officialSearchLayers(session.plan().officialContent());
    // The folder observed when the session started, not the one in the
    // mod's metadata.
    for (const auto &mod : session.plan().mountedMods())
        layers.push_back({"mod:" + mod.id, mod.kind, session.folder(mod.id), &mod, {}});
    return layers;
}

Error openLooseContentLayer(const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
    if (layer.kind == ContentKind::kNativeMod || layer.kind == ContentKind::kEnhancement)
        return Error::fail("This engine can't open " + layer.id + " as loose files");
    auto archive = std::make_unique<ModDirectoryArchive>();
    if (Error e = archive->open(layer.folder))
        return e;
    out.push_back({std::move(archive), 0});
    return Error::success();
}

std::vector<std::string> applyResourceChoices(const ContentSession &session, std::vector<ContentSearchLayer> &layers,
                                              const ContentLayerSupplies &supplies) {
    std::vector<std::string> unmet;
    // Official layers come first; the release is them and the install.
    const auto firstMod = static_cast<size_t>(
        std::find_if(layers.begin(), layers.end(), [](const ContentSearchLayer &layer) { return layer.mod; }) -
        layers.begin());
    for (const auto &[name, id] : session.plan().resourceChoices()) {
        const ContentSearchLayer *chosen = nullptr;
        size_t above = firstMod;
        if (!id.empty()) {
            const auto it = std::find_if(layers.begin(), layers.end(), [&id](const ContentSearchLayer &layer) {
                return layer.mod && layer.mod->id == id;
            });
            if (it == layers.end())
                continue;
            chosen = &*it;
            above = static_cast<size_t>(it - layers.begin()) + 1;
        }
        if (!supplies(chosen, name)) {
            const std::string who = !chosen                     ? "the game's own release"
                                    : chosen->mod->name.empty() ? chosen->id
                                                                : chosen->mod->name;
            unmet.push_back(name + ": " + who + " hasn't got it, so the mods' order decides it");
            continue;
        }
        for (size_t i = above; i < layers.size(); ++i)
            layers[i].hidden.insert(name);
    }
    return unmet;
}

namespace {

// `layers` in order, the first official.size() of them `official`'s; with
// `session`, its per-resource choices applied.
Error mountLayers(std::vector<ContentSearchLayer> layers, const std::vector<OfficialContent> &official, SearchSet &set,
                  int firstPriority, int layerSpan, const ContentLayerOpener &open, const ContentSession *session,
                  std::vector<std::string> *unmet) {
    if (layerSpan < 1)
        return Error::fail("Invalid content layer span");
    const auto top = static_cast<int64_t>(firstPriority) + static_cast<int64_t>(layers.size()) * layerSpan;
    if (top > std::numeric_limits<int>::max())
        return Error::fail("Content layers don't fit above priority " + std::to_string(firstPriority));
    if (const auto view = set.topView(); view && *view > firstPriority)
        return Error::fail("Content layers can't go below a view already in the search set");
    std::vector<std::vector<ContentLayerArchive>> staged(layers.size());
    for (size_t i = 0; i < layers.size(); ++i) {
        if (Error e = open(layers[i], staged[i]))
            return Error::fail(layers[i].id + ": " + e.message);
        for (const auto &entry : staged[i])
            if (!entry.archive || entry.rank < 0 || entry.rank >= layerSpan)
                return Error::fail(layers[i].id + ": archive rank outside its layer");
    }
    // Official layers come first, so each one's changes reach the install
    // and the official layers before it, and no mod.
    for (size_t i = 0; i < layers.size(); ++i) {
        const int priority = firstPriority + static_cast<int>(i) * layerSpan;
        if (i < official.size() && (!official[i].deletions.empty() || !official[i].renames.empty()))
            if (Error e = set.addView(priority, officialChangesView(official[i])))
                return e;
        // The release is all in place once the last official layer is.
        if (session && i == official.size()) {
            auto notes =
                applyResourceChoices(*session, layers, [&](const ContentSearchLayer *layer, std::string_view name) {
                    if (!layer)
                        return set.has(name);
                    const auto &archives = staged[static_cast<size_t>(layer - layers.data())];
                    return std::any_of(archives.begin(), archives.end(),
                                       [name](const ContentLayerArchive &entry) { return entry.archive->has(name); });
                });
            if (unmet)
                unmet->insert(unmet->end(), notes.begin(), notes.end());
        }
        for (auto &entry : staged[i]) {
            auto archive = std::move(entry.archive);
            if (!layers[i].hidden.empty())
                archive = hideContentNames(std::move(archive), [hidden = layers[i].hidden](std::string_view name) {
                    return hidden.count(std::string(name)) > 0;
                });
            set.add(std::move(archive), priority + entry.rank);
        }
    }
    return Error::success();
}

} // namespace

Error mountContentSession(const ContentSession &session, SearchSet &set, int firstPriority, int layerSpan,
                          const ContentLayerOpener &open, std::vector<std::string> *unmet) {
    if (!session.plan().valid())
        return Error::fail("Content plan has not been resolved");
    return mountLayers(contentSearchLayers(session), session.plan().officialContent(), set, firstPriority, layerSpan,
                       open, &session, unmet);
}

Error mountOfficialContent(const std::vector<OfficialContent> &official, SearchSet &set, int firstPriority,
                           int layerSpan, const ContentLayerOpener &open) {
    return mountLayers(officialSearchLayers(official), official, set, firstPriority, layerSpan, open, nullptr, nullptr);
}

Error contentExecutable(const ContentSession &session, std::string_view role, ContentExecutable &out) {
    return contentExecutable(session.plan().officialContent(), role, out);
}

Error contentExecutable(const std::vector<OfficialContent> &layers, std::string_view role, ContentExecutable &out) {
    const std::string key(role);
    size_t top = layers.size();
    while (top > 0 && !layers[top - 1].executables.count(key))
        --top;
    if (top == 0) {
        out = {};
        return Error::success();
    }
    std::string name = layers[top - 1].executables.at(key);
    for (size_t i = top; i-- > 0;) {
        const auto &layer = layers[i];
        // Its own files sit over what it changes below it.
        if (auto path = fs::findFile(layer.folder, name)) {
            out = {"official:" + layer.id, name, std::move(*path)};
            return Error::success();
        }
        std::set<std::string> deletions;
        for (const auto &deleted : layer.deletions)
            deletions.insert(normalizeArchiveName(deleted));
        const auto normalized = normalizeArchiveName(name);
        if (contentDeletionHides(deletions, normalized))
            return Error::fail("official:" + layer.id + " deletes " + name + ", which " + key + " runs");
        bool renamed = false;
        for (const auto &[from, to] : layer.renames) {
            if (normalizeArchiveName(to) == normalized) {
                name = from;
                renamed = true;
                break;
            }
        }
        if (!renamed)
            for (const auto &[from, to] : layer.renames)
                if (normalizeArchiveName(from) == normalized)
                    return Error::fail("official:" + layer.id + " renames " + name + ", which " + key + " runs");
    }
    out = {"", name, {}};
    return Error::success();
}

} // namespace reluva
