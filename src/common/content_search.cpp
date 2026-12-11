// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_search.h"

#include "common/mod_directory_archive.h"

#include <limits>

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

} // namespace

std::unique_ptr<Archive> hideContentNames(std::unique_ptr<Archive> archive,
                                          std::function<bool(std::string_view name)> hidden) {
    return std::make_unique<HiddenNamesArchive>(std::move(archive), std::move(hidden));
}

std::vector<ContentSearchLayer> contentSearchLayers(const ContentSession &session) {
    std::vector<ContentSearchLayer> layers;
    for (const auto &item : session.plan().officialContent())
        layers.push_back({"official:" + item.id, item.kind, item.folder, nullptr});
    // The folder observed when the session started, not the one in the
    // mod's metadata.
    for (const auto &mod : session.plan().mountedMods())
        layers.push_back({"mod:" + mod.id, mod.kind, session.folder(mod.id), &mod});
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

Error mountContentSession(const ContentSession &session, SearchSet &set, int firstPriority, int layerSpan,
                          const ContentLayerOpener &open) {
    if (!session.plan().valid())
        return Error::fail("Content plan has not been resolved");
    if (layerSpan < 1)
        return Error::fail("Invalid content layer span");
    const auto layers = contentSearchLayers(session);
    const auto top = static_cast<int64_t>(firstPriority) + static_cast<int64_t>(layers.size()) * layerSpan;
    if (top > std::numeric_limits<int>::max())
        return Error::fail("Content layers don't fit above priority " + std::to_string(firstPriority));
    for (const auto &item : session.plan().officialContent())
        if (!item.deletions.empty())
            return Error::fail("official:" + item.id + " deletes files, which a search set can't hide");
    std::vector<std::pair<std::unique_ptr<Archive>, int>> staged;
    for (size_t i = 0; i < layers.size(); ++i) {
        std::vector<ContentLayerArchive> opened;
        if (Error e = open(layers[i], opened))
            return Error::fail(layers[i].id + ": " + e.message);
        for (auto &entry : opened) {
            if (!entry.archive || entry.rank < 0 || entry.rank >= layerSpan)
                return Error::fail(layers[i].id + ": archive rank outside its layer");
            staged.emplace_back(std::move(entry.archive), firstPriority + static_cast<int>(i) * layerSpan + entry.rank);
        }
    }
    for (auto &[archive, priority] : staged)
        set.add(std::move(archive), priority);
    return Error::success();
}

} // namespace reluva
