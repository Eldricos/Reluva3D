// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_code.h"

#include "common/content_authorization.h"
#include "common/mod_directory_archive.h"
#include "common/sha256.h"

#include <algorithm>
#include <map>
#include <optional>

namespace reluva {

struct ContentCodeReview::Pending {
    // A mod's code is confirmed against its review; other code was read
    // once, and those bytes are what's approved.
    struct Entry {
        std::optional<ContentExecutableReview> review;
        std::shared_ptr<const std::vector<uint8_t>> bytes;
        // A patch, as read when reviewed; its confirmation checks the bytes are still those.
        std::optional<ContentCodePatch> patch = {};
    };
    std::vector<Entry> entries; // one per item
    ContentContainers containers;
    std::optional<ContentStack> stack; // the patches' (reviewContentPatches)
    // The scripts', one container a mod (reviewContentScripts).
    std::optional<ContentContainers> scripts;
};

namespace {

// Code needs to fit whole in memory to be confirmed and served from there.
constexpr ContentReadBudget kCodeBudget{64ull * 1024 * 1024, 64ull * 1024 * 1024};

class CodeGateArchive : public Archive {
public:
    CodeGateArchive(std::unique_ptr<Archive> inner, const ContentSession &session, const std::string &container,
                    std::function<bool(std::string_view)> isCode)
        : _inner(std::move(inner)), _isCode(std::move(isCode)) {
        // Taken now, so the archive needs nothing from the session later.
        for (const auto &name : _inner->list()) {
            const auto key = normalizeArchiveName(name);
            if (!_isCode(key))
                continue;
            if (auto bytes = session.approvedCode(container, key))
                _approved.emplace(key, std::move(bytes));
        }
    }

    std::vector<std::string> list() const override {
        std::vector<std::string> names;
        for (auto &name : _inner->list())
            if (visible(normalizeArchiveName(name)))
                names.push_back(std::move(name));
        return names;
    }
    bool has(std::string_view name) const override {
        const auto key = normalizeArchiveName(name);
        return _isCode(key) ? _approved.count(key) > 0 : _inner->has(name);
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto key = normalizeArchiveName(name);
        if (!_isCode(key))
            return _inner->read(name, out);
        const auto it = _approved.find(key);
        if (it == _approved.end())
            return Error::fail("Not found: " + std::string(name));
        out = *it->second;
        return Error::success();
    }
    Error readRange(std::string_view name, uint64_t offset, uint64_t length, uint64_t limit,
                    std::vector<uint8_t> &out) const override {
        const auto key = normalizeArchiveName(name);
        if (!_isCode(key))
            return _inner->readRange(name, offset, length, limit, out);
        const auto it = _approved.find(key);
        if (it == _approved.end())
            return Error::fail("Not found: " + std::string(name));
        const auto &bytes = *it->second;
        if (length > limit || offset > bytes.size() || length > bytes.size() - offset)
            return Error::fail("Read outside " + std::string(name));
        out.assign(bytes.begin() + static_cast<std::ptrdiff_t>(offset),
                   bytes.begin() + static_cast<std::ptrdiff_t>(offset + length));
        return Error::success();
    }
    Error openReader(std::string_view name, ContentReadBudget budget,
                     std::unique_ptr<ContentReader> &out) const override {
        // Approved code is read whole, from what was confirmed.
        if (_isCode(normalizeArchiveName(name)))
            return Error::fail("Game code is read whole: " + std::string(name));
        return _inner->openReader(name, budget, out);
    }
    std::string describe() const override { return _inner->describe(); }
    const Archive &underlying() const override { return _inner->underlying(); }

private:
    bool visible(const std::string &key) const { return !_isCode(key) || _approved.count(key) > 0; }

    std::unique_ptr<Archive> _inner;
    std::function<bool(std::string_view)> _isCode;
    std::map<std::string, std::shared_ptr<const std::vector<uint8_t>>> _approved;
};

} // namespace

void ContentCodeReview::add(ContentCodeItem item) {
    _allowed.push_back(item.wants);
    _items.push_back(std::move(item));
}

void ContentCodeReview::allow(size_t item, ContentScriptLevel level) {
    if (item < _items.size())
        _allowed[item] = std::min(level, _items[item].wants);
}

std::string contentCodeContainer(const ContentSearchLayer &layer, int rank) {
    return (layer.mod ? layer.mod->id : layer.id) + "/" + std::to_string(rank);
}

Error reviewContentCode(const ContentSession &session, const ContentLayerOpener &open,
                        const std::function<bool(std::string_view)> &isCode, ContentCodeReview &out) {
    struct Found {
        const ContentSearchLayer *layer;
        std::string container;
        std::string name;
    };
    const auto layers = contentSearchLayers(session);
    std::vector<ContainerContribution> contributions;
    std::vector<Found> found;
    for (const auto &layer : layers) {
        if (!layer.mod)
            continue;
        std::vector<ContentLayerArchive> archives;
        if (Error e = open(layer, archives))
            return Error::fail(layer.id + ": " + e.message);
        for (auto &entry : archives) {
            const auto container = contentCodeContainer(layer, entry.rank);
            for (const auto &name : entry.archive->list())
                if (isCode(normalizeArchiveName(name)))
                    found.push_back({&layer, container, normalizeArchiveName(name)});
            contributions.push_back({container, layer.id, std::move(entry.archive), {}});
        }
    }
    ContentCodeReview next;
    if (found.empty()) {
        out = std::move(next);
        return Error::success();
    }
    next._pending = std::make_shared<ContentCodeReview::Pending>();
    if (Error e = mountContentContainers(session.plan(), std::move(contributions), next._pending->containers))
        return e;
    for (const auto &item : found) {
        const auto &mod = *item.layer->mod;
        const std::string title = mod.name.empty() ? mod.id : mod.name;
        ContentExecutableRequest request{ContentExecutableOperation::kGuestLoad, mod.id, item.name, {}, item.container};
        ContentExecutableReview review;
        if (Error e = ContentExecutableReview::inspect(session.plan(), next._pending->containers, request, kCodeBudget,
                                                       review)) {
            next._refused.push_back(title + ", " + item.name + ": " + e.message);
            continue;
        }
        std::vector<uint8_t> bytes;
        const auto *stack = next._pending->containers.find(item.container);
        uint64_t size = 0;
        if (stack && !stack->read(item.name, bytes))
            size = bytes.size();
        next.add({mod.id, title, review.version(), item.name, item.container, review.digest(), size});
        next._pending->entries.push_back({std::move(review), nullptr});
    }
    out = std::move(next);
    return Error::success();
}

void reviewLocalCode(const Archive &archive, const std::string &container, const std::string &origin,
                     const std::function<bool(std::string_view)> &isCode, ContentCodeReview &review) {
    for (const auto &listed : archive.list()) {
        const std::string name = normalizeArchiveName(listed);
        if (!isCode(name))
            continue;
        std::vector<uint8_t> bytes;
        if (Error e = archive.read(name, bytes)) {
            review._refused.push_back(origin + ", " + name + ": " + e.message);
            continue;
        }
        if (bytes.empty() || bytes.size() > kCodeBudget.total) {
            review._refused.push_back(origin + ", " + name + ": empty or too large to review");
            continue;
        }
        Sha256 hash;
        hash.update(bytes.data(), bytes.size());
        if (!review._pending)
            review._pending = std::make_shared<ContentCodeReview::Pending>();
        review.add({{}, origin, {}, name, container, hash.hexDigest(), bytes.size()});
        review._pending->entries.push_back(
            {std::nullopt, std::make_shared<const std::vector<uint8_t>>(std::move(bytes))});
    }
}

Error reviewContentPatches(const ContentSession &session, ContentStack stack,
                           const std::function<bool(std::string_view)> &isProgram, ContentCodeReview &review) {
    if (review._pending && review._pending->stack)
        return Error::fail("The patches were reviewed already");
    const auto &plan = session.plan();
    const auto &mods = plan.mountedMods();
    std::vector<ContentCodeItem> items;
    std::vector<ContentCodeReview::Pending::Entry> entries;
    for (const auto &name : stack.list()) {
        const std::string program = contentPatchTarget(name);
        const std::string origin = stack.source(name);
        if (!isProgram(program) || !origin.starts_with("mod:"))
            continue;
        const std::string localId = origin.substr(4);
        const auto mod = std::find_if(mods.begin(), mods.end(), [&](const ModInfo &m) { return m.id == localId; });
        const std::string title = mod == mods.end() || mod->name.empty() ? localId : mod->name;
        const auto refuse = [&](const std::string &why) {
            review._refused.push_back(title + ", " + name + ": " + why);
        };
        ContentExecutableRequest request{ContentExecutableOperation::kGuestModify, localId, name, program, {}};
        ContentExecutableReview checked;
        if (Error e = ContentExecutableReview::inspect(plan, stack, request, kCodeBudget, checked)) {
            refuse(e.message);
            continue;
        }
        std::vector<uint8_t> bytes;
        ContentCodePatch patch;
        if (Error e = stack.read(name, bytes); e || (e = parseContentCodePatch(bytes, patch))) {
            refuse(e.message);
            continue;
        }
        if (patch.program != checked.targetDigest()) {
            refuse("made for another version of " + program);
            continue;
        }
        items.push_back({localId,
                         title,
                         checked.version(),
                         checked.request().name,
                         {},
                         checked.digest(),
                         bytes.size(),
                         program,
                         checked.targetDigest()});
        entries.push_back({std::move(checked), nullptr, std::move(patch)});
    }
    if (!review._pending)
        review._pending = std::make_shared<ContentCodeReview::Pending>();
    review._pending->stack.emplace(std::move(stack));
    for (size_t i = 0; i < items.size(); ++i) {
        review.add(std::move(items[i]));
        review._pending->entries.push_back(std::move(entries[i]));
    }
    return Error::success();
}

namespace {

// A mod's folder as only its script: a mod's container holds nothing else.
class ScriptOnly : public Archive {
public:
    explicit ScriptOnly(std::unique_ptr<Archive> inner) : _inner(std::move(inner)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (std::string &name : _inner->list())
            if (normalizeArchiveName(name) == kContentScriptName)
                out.push_back(std::move(name));
        return out;
    }
    bool has(std::string_view name) const override {
        return normalizeArchiveName(name) == kContentScriptName && _inner->has(name);
    }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        if (!has(name))
            return Error::fail("Not found: " + std::string(name));
        return _inner->read(name, out);
    }
    Error openReader(std::string_view name, ContentReadBudget budget,
                     std::unique_ptr<ContentReader> &out) const override {
        if (!has(name))
            return Error::fail("Not found: " + std::string(name));
        return _inner->openReader(name, budget, out);
    }
    std::string describe() const override { return _inner->describe(); }

private:
    std::unique_ptr<Archive> _inner;
};

} // namespace

Error reviewContentScripts(const ContentSession &session, size_t limit, ContentCodeReview &review) {
    if (review._pending && review._pending->scripts)
        return Error::fail("The scripts were reviewed already");
    const auto &plan = session.plan();
    struct Found {
        const ModInfo *mod;
        std::string container;
    };
    std::vector<Found> found;
    std::vector<ContainerContribution> contributions;
    for (const auto &layer : contentSearchLayers(session)) {
        if (!layer.mod)
            continue;
        auto files = std::make_unique<ModDirectoryArchive>();
        if (Error e = files->open(layer.folder))
            return Error::fail(layer.id + ": " + e.message);
        auto script = std::make_unique<ScriptOnly>(std::move(files));
        if (script->list().empty())
            continue;
        found.push_back({layer.mod, layer.mod->id + "/script"});
        contributions.push_back({found.back().container, layer.id, std::move(script), {}});
    }
    ContentContainers containers;
    if (Error e = mountContentContainers(plan, std::move(contributions), containers))
        return e;
    const ContentReadBudget budget{limit, limit};
    std::vector<ContentCodeItem> items;
    std::vector<ContentCodeReview::Pending::Entry> entries;
    for (const auto &item : found) {
        const std::string title = item.mod->name.empty() ? item.mod->id : item.mod->name;
        const std::string name(kContentScriptName);
        const auto refuse = [&](const std::string &why) {
            review._refused.push_back(title + ", " + name + ": " + why);
        };
        ContentExecutableRequest request{ContentExecutableOperation::kScript, item.mod->id, name, {}, item.container};
        ContentExecutableReview checked;
        if (Error e = ContentExecutableReview::inspect(plan, containers, request, budget, checked)) {
            refuse(e.message);
            continue;
        }
        std::vector<uint8_t> bytes;
        ContentScriptLevel wants = ContentScriptLevel::kNone;
        if (Error e = containers.find(item.container)->read(name, bytes);
            e || (e = parseContentScriptHeader(bytes, wants))) {
            refuse(e.message);
            continue;
        }
        ContentCodeItem shown{item.mod->id,     title,       checked.version(), name, item.container,
                              checked.digest(), bytes.size()};
        shown.wants = wants;
        items.push_back(std::move(shown));
        entries.push_back({std::move(checked), nullptr});
    }
    if (!review._pending)
        review._pending = std::make_shared<ContentCodeReview::Pending>();
    review._pending->scripts.emplace(std::move(containers));
    for (size_t i = 0; i < items.size(); ++i) {
        review.add(std::move(items[i]));
        review._pending->entries.push_back(std::move(entries[i]));
    }
    return Error::success();
}

Error approveContentCode(ContentCodeReview &review, const ContentSession &session, ContentSession &out) {
    ContentSession next = session;
    for (size_t i = 0; i < review._items.size(); ++i) {
        auto &entry = review._pending->entries[i];
        const auto &item = review._items[i];
        if (entry.bytes) {
            next._code[{item.container, item.name}] = entry.bytes;
            continue;
        }
        if (entry.patch) {
            ContentExecutableModification modification;
            if (Error e = entry.review->confirmModification(session.plan(), *review._pending->stack, kCodeBudget,
                                                            modification))
                return Error::fail(item.mod + ", " + item.name + ": " + e.message);
            next._patches.push_back({item.mod, item.name, item.target, item.targetDigest, item.digest, *entry.patch});
            continue;
        }
        if (item.wants != ContentScriptLevel::kNone) {
            const ContentScriptLevel level = review._allowed[i];
            if (level == ContentScriptLevel::kNone)
                continue;
            std::vector<uint8_t> bytes;
            const ContentReadBudget budget{item.size, item.size};
            if (Error e = entry.review->confirm(session.plan(), *review._pending->scripts,
                                                ContentExecutableOperation::kScript, budget, bytes))
                return Error::fail(item.mod + ", " + item.name + ": " + e.message);
            next._scripts.push_back({item.localId, item.mod, item.digest, level,
                                     std::make_shared<const std::vector<uint8_t>>(std::move(bytes))});
            continue;
        }
        std::vector<uint8_t> bytes;
        if (Error e = entry.review->confirm(session.plan(), review._pending->containers,
                                            ContentExecutableOperation::kGuestLoad, kCodeBudget, bytes))
            return Error::fail(item.mod + ", " + item.name + ": " + e.message);
        next._code[{item.container, item.name}] = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
    }
    review = ContentCodeReview();
    out = std::move(next);
    return Error::success();
}

std::unique_ptr<Archive> gateContentCode(std::unique_ptr<Archive> archive, const ContentSession &session,
                                         const std::string &container, std::function<bool(std::string_view)> isCode) {
    return std::make_unique<CodeGateArchive>(std::move(archive), session, container, std::move(isCode));
}

} // namespace reluva
