// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_code.h"

#include "common/content_authorization.h"

#include <map>

namespace reluva {

struct ContentCodeReview::Pending {
    std::vector<ContentExecutableReview> reviews;
    ContentContainers containers;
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

private:
    bool visible(const std::string &key) const { return !_isCode(key) || _approved.count(key) > 0; }

    std::unique_ptr<Archive> _inner;
    std::function<bool(std::string_view)> _isCode;
    std::map<std::string, std::shared_ptr<const std::vector<uint8_t>>> _approved;
};

} // namespace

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
        next._items.push_back({mod.id, title, review.version(), item.name, item.container, review.digest(), size});
        next._pending->reviews.push_back(std::move(review));
    }
    out = std::move(next);
    return Error::success();
}

Error approveContentCode(ContentCodeReview &review, const ContentSession &session, ContentSession &out) {
    ContentSession next = session;
    for (size_t i = 0; i < review._items.size(); ++i) {
        std::vector<uint8_t> bytes;
        if (Error e = review._pending->reviews[i].confirm(session.plan(), review._pending->containers,
                                                          ContentExecutableOperation::kGuestLoad, kCodeBudget, bytes))
            return Error::fail(review._items[i].mod + ", " + review._items[i].name + ": " + e.message);
        const auto &item = review._items[i];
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
