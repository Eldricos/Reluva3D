// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_copy.h"

#include "common/content_names.h"

namespace reluva {

namespace {

class OverlayReader : public ContentReader {
public:
    OverlayReader(std::unique_ptr<ContentReader> reader, std::weak_ptr<const int> stack,
                  std::weak_ptr<const int> view)
        : _reader(std::move(reader)), _stack(std::move(stack)), _view(std::move(view)) {}
    uint64_t size() const override { return authorized() ? _reader->size() : 0; }
    uint64_t position() const override { return authorized() ? _reader->position() : 0; }
    uint64_t remainingBudget() const override { return authorized() ? _reader->remainingBudget() : 0; }
    Error seek(uint64_t position) override {
        if (!authorized())
            return Error::fail("Writable overlay reader revoked");
        return _reader->seek(position);
    }
    Error read(uint64_t length, std::vector<uint8_t> &out) override {
        if (!authorized())
            return Error::fail("Writable overlay reader revoked");
        return _reader->read(length, out);
    }

private:
    bool authorized() const { return !_stack.expired() && !_view.expired(); }
    std::unique_ptr<ContentReader> _reader;
    std::weak_ptr<const int> _stack;
    std::weak_ptr<const int> _view;
};

} // namespace

void ContentCopyIndex::revoke() {
    _viewGeneration.reset();
    _generation.reset();
    _records.clear();
}

Error ContentCopyIndex::begin(const ContentStack &stack, const ContentCopyScope &scope) {
    if (!stack._readerGeneration || !validLocalContentId(scope.targetId) ||
        (!scope.profileId.empty() && !validLocalContentId(scope.profileId)) || !validLocalContentId(scope.sessionId))
        return Error::fail("Invalid writable copy scope or source view");
    auto view = std::make_shared<const int>(0);
    revoke();
    _viewGeneration = std::move(view);
    _scope = scope;
    _generation = stack._readerGeneration;
    _records.clear();
    return Error::success();
}

bool ContentCopyIndex::matches(const ContentStack &stack, const ContentCopyScope &scope) const {
    const auto generation = _generation.lock();
    return _viewGeneration && generation && generation == stack._readerGeneration && scope == _scope;
}

Error ContentCopyIndex::record(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                               std::string_view storageId, ContentCopyRecord &out) {
    if (!matches(stack, scope) || !validContentName(name) || isContentStageName(name) ||
        !validLocalContentId(storageId))
        return Error::fail("Invalid or stale writable copy provenance");
    const auto key = normalizeArchiveName(name);
    const auto origin = stack.source(key);
    if (origin.empty() || _records.count(key))
        return Error::fail("Missing or duplicate writable copy source");
    for (const auto &[existingName, existing] : _records)
        if (existing.storageId == storageId)
            return Error::fail("Duplicate writable copy storage identity");
    ContentCopyRecord next{key, origin, std::string(storageId), false, {}};
    _records.emplace(key, next);
    out = std::move(next);
    return Error::success();
}

ContentCopyResult ContentCopyIndex::copy(const ContentStack &stack, const ContentCopyScope &scope,
                                         std::string_view name, const ContentStorageRoots &roots,
                                         std::string_view compatibility, bool temporaryVanilla,
                                         const std::vector<ProtectedContentRoot> &sources, uint64_t limit,
                                         ContentCopyRecord &out) {
    const auto refuse = [](Error error) { return ContentCopyResult{ContentCopyState::kRefused, std::move(error), {}}; };
    if (!matches(stack, scope) || !validContentName(name) || isContentStageName(name) ||
        (temporaryVanilla && !scope.profileId.empty()))
        return refuse(Error::fail("Invalid writable copy request"));
    const auto key = normalizeArchiveName(name);
    const auto origin = stack.source(key);
    if (origin.empty() || _records.count(key))
        return refuse(Error::fail("Missing or duplicate writable copy source"));
    ContentWritablePaths paths;
    if (Error e = contentWritablePaths(roots, scope.targetId, scope.profileId, compatibility, scope.sessionId,
                                       temporaryVanilla, paths))
        return refuse(std::move(e));
    for (const auto &[existingName, existing] : _records)
        if (existing.published && existing.storageRoot != paths.redirected)
            return refuse(Error::fail("Writable copy storage root changed"));
    if (sources.empty())
        return refuse(Error::fail("Missing protected content inventory"));
    if (Error e = validateContentWritablePaths(paths, temporaryVanilla, sources))
        return refuse(std::move(e));
    std::unique_ptr<ContentReader> reader;
    if (Error e = stack.openReader(key, {limit, limit}, reader))
        return refuse(std::move(e));
    const auto size = reader->size();
    if (size > limit)
        return refuse(Error::fail("Writable copy source exceeds byte budget"));
    std::vector<uint8_t> bytes;
    if (Error e = reader->read(size, bytes))
        return refuse(std::move(e));
    if (bytes.size() != size || !matches(stack, scope) || stack.source(key) != origin)
        return refuse(Error::fail("Writable copy source changed"));
    std::string id;
    if (Error e = newContentIdentity(id))
        return refuse(std::move(e));
    for (const auto &[existingName, existing] : _records)
        if (existing.storageId == id)
            return refuse(Error::fail("Duplicate writable copy storage identity"));
    const auto storageName = "copy-" + id;
    const auto file = paths.redirected / storageName;
    const auto created = createContentFile(paths, temporaryVanilla, ContentStoragePurpose::kRedirected, storageName,
                                           sources, bytes, limit);
    if (created.state == ContentCreateState::kRefused)
        return refuse(created.error);
    const auto unpublished = [&file](Error error) {
        return ContentCopyResult{ContentCopyState::kUnpublished, std::move(error), file};
    };
    if (created.state != ContentCreateState::kCreated || created.error)
        return unpublished(created.error);
    std::vector<uint8_t> verified;
    if (Error e = readWritableContentFile(paths, temporaryVanilla, ContentStoragePurpose::kRedirected, storageName,
                                          sources, limit, verified))
        return unpublished(std::move(e));
    if (verified != bytes || !matches(stack, scope) || stack.source(key) != origin)
        return unpublished(Error::fail("Writable copy verification failed"));
    auto view = std::make_shared<const int>(0);
    ContentCopyRecord next{key, origin, id, true, paths.redirected};
    _records.emplace(key, next);
    _viewGeneration = std::move(view);
    out = std::move(next);
    return {ContentCopyState::kPublished, Error::success(), {}};
}

Error ContentCopyIndex::lookup(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                               ContentCopyRecord &out) const {
    if (!matches(stack, scope) || !validContentName(name) || isContentStageName(name))
        return Error::fail("Invalid or stale writable copy provenance");
    const auto key = normalizeArchiveName(name);
    const auto it = _records.find(key);
    if (it == _records.end() || stack.source(key) != it->second.origin)
        return Error::fail("Writable copy source is not authorized");
    out = it->second;
    return Error::success();
}

Error ContentCopyIndex::attributes(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                                   ContentOverlayEntry &out) const {
    if (!matches(stack, scope) || isContentStageName(name))
        return Error::fail("Invalid or stale writable overlay view");
    ContentOverlayEntry next;
    if (Error e = stack.attributes(name, next.entry))
        return e;
    const auto it = _records.find(next.entry.name);
    next.redirected =
        !next.entry.directory && it != _records.end() && it->second.published && it->second.origin == next.entry.source;
    out = std::move(next);
    return Error::success();
}

Error ContentCopyIndex::listDirectory(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                                      std::vector<ContentOverlayEntry> &out) const {
    if (!matches(stack, scope) || isContentStageName(name))
        return Error::fail("Invalid or stale writable overlay view");
    std::vector<ContentEntry> children;
    if (Error e = stack.listDirectory(name, children))
        return e;
    std::vector<ContentOverlayEntry> next;
    for (const auto &child : children) {
        if (isContentStageName(child.name))
            continue;
        ContentOverlayEntry entry;
        if (Error e = attributes(stack, scope, child.name, entry))
            return e;
        next.push_back(std::move(entry));
    }
    out = std::move(next);
    return Error::success();
}

Error ContentCopyIndex::read(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                             const ContentStorageRoots &roots, std::string_view compatibility, bool temporaryVanilla,
                             const std::vector<ProtectedContentRoot> &sources, uint64_t limit,
                             std::vector<uint8_t> &out) const {
    std::unique_ptr<ContentReader> reader;
    if (Error e = openReader(stack, scope, name, roots, compatibility, temporaryVanilla, sources,
                             {limit, limit}, reader))
        return e;
    const auto size = reader->size();
    if (size > limit)
        return Error::fail("Content exceeds overlay byte budget");
    std::vector<uint8_t> bytes;
    if (Error e = reader->read(size, bytes))
        return e;
    if (bytes.size() != size)
        return Error::fail("Incomplete overlay resource read");
    out = std::move(bytes);
    return Error::success();
}

Error ContentCopyIndex::openReader(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                                   const ContentStorageRoots &roots, std::string_view compatibility, bool temporaryVanilla,
                                   const std::vector<ProtectedContentRoot> &sources, ContentReadBudget budget,
                                   std::unique_ptr<ContentReader> &out) const {
    ContentOverlayEntry entry;
    if (Error e = attributes(stack, scope, name, entry))
        return e;
    if (entry.entry.directory || (temporaryVanilla && !scope.profileId.empty()))
        return Error::fail("Invalid writable overlay read");
    std::unique_ptr<ContentReader> reader;
    if (entry.redirected) {
        const auto &record = _records.at(entry.entry.name);
        ContentWritablePaths paths;
        if (Error e = contentWritablePaths(roots, scope.targetId, scope.profileId, compatibility, scope.sessionId,
                                           temporaryVanilla, paths))
            return e;
        if (sources.empty() || record.storageRoot != paths.redirected)
            return Error::fail("Writable overlay storage binding mismatch");
        if (Error e = openWritableContentReader(paths, temporaryVanilla, ContentStoragePurpose::kRedirected,
                                                "copy-" + record.storageId, sources, budget, reader))
            return e;
    } else if (Error e = stack.openReader(entry.entry.name, budget, reader)) {
        return e;
    }
    if (!reader || !matches(stack, scope))
        return Error::fail("Writable overlay view changed");
    out = std::make_unique<OverlayReader>(std::move(reader), _generation, _viewGeneration);
    return Error::success();
}

} // namespace reluva
