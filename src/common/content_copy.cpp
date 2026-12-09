// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_copy.h"

#include "common/content_names.h"

#include <set>

namespace reluva {

namespace {

class EvidenceWriter {
public:
    EvidenceWriter(std::vector<uint8_t> &bytes, uint64_t limit) : _bytes(bytes), _limit(limit) {}
    bool field(std::span<const uint8_t> bytes) {
        if (_bytes.size() > _limit || _limit - _bytes.size() < 8 || bytes.size() > _limit - _bytes.size() - 8)
            return false;
        uint64_t length = bytes.size();
        for (unsigned i = 0; i < 8; ++i) {
            _bytes.push_back(static_cast<uint8_t>(length));
            length >>= 8;
        }
        _bytes.insert(_bytes.end(), bytes.begin(), bytes.end());
        return true;
    }
    bool text(std::string_view value) { return field({reinterpret_cast<const uint8_t *>(value.data()), value.size()}); }
    uint64_t remaining() const { return _limit - _bytes.size(); }

private:
    std::vector<uint8_t> &_bytes;
    uint64_t _limit;
};

class EvidenceReader {
public:
    explicit EvidenceReader(std::span<const uint8_t> bytes) : _bytes(bytes) {}
    bool field(std::span<const uint8_t> &out) {
        if (_bytes.size() < 8)
            return false;
        uint64_t length = 0;
        for (unsigned i = 0; i < 8; ++i)
            length |= static_cast<uint64_t>(_bytes[i]) << (8 * i);
        _bytes = _bytes.subspan(8);
        if (length > _bytes.size())
            return false;
        out = _bytes.first(static_cast<size_t>(length));
        _bytes = _bytes.subspan(static_cast<size_t>(length));
        return true;
    }
    bool text(std::string &out) {
        std::span<const uint8_t> bytes;
        if (!field(bytes))
            return false;
        out.assign(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        return true;
    }
    bool empty() const { return _bytes.empty(); }

private:
    std::span<const uint8_t> _bytes;
};

Error readEvidence(Archive &archive, std::string_view name, uint64_t limit, std::vector<uint8_t> &out) {
    std::unique_ptr<ContentReader> reader;
    if (Error e = archive.openReader(name, {limit, limit}, reader))
        return e;
    if (!reader || reader->size() > limit)
        return Error::fail("Source exceeds recovery evidence budget");
    const auto size = reader->size();
    if (Error e = reader->read(size, out))
        return e;
    if (out.size() != size)
        return Error::fail("Incomplete source recovery evidence");
    return Error::success();
}

class OverlayReader : public ContentReader {
public:
    OverlayReader(std::unique_ptr<ContentReader> reader, std::weak_ptr<const int> stack, std::weak_ptr<const int> view)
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
    _whiteouts.clear();
    _renameSources.clear();
    _originalBytes.clear();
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
    if (origin.empty() || _records.count(key) || hidden(key))
        return Error::fail("Missing or duplicate writable copy source");
    for (const auto &[existingName, existing] : _records)
        if (existing.storageId == storageId)
            return Error::fail("Duplicate writable copy storage identity");
    ContentCopyRecord next{key, origin, std::string(storageId), false, {}, key};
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
    if (origin.empty() || _records.count(key) || hidden(key))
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
    return publish(stack, scope, key, origin, paths, temporaryVanilla, sources, bytes, limit, out);
}

ContentCopyResult ContentCopyIndex::create(const ContentStack &stack, const ContentCopyScope &scope,
                                           std::string_view name, const ContentStorageRoots &roots,
                                           std::string_view compatibility, bool temporaryVanilla,
                                           const std::vector<ProtectedContentRoot> &sources,
                                           std::span<const uint8_t> bytes, uint64_t limit, ContentCopyRecord &out) {
    const auto refuse = [](Error error) { return ContentCopyResult{ContentCopyState::kRefused, std::move(error), {}}; };
    if (!matches(stack, scope) || !validContentName(name) || isContentStageName(name) ||
        isContentManifestName(normalizeArchiveName(name)) || (temporaryVanilla && !scope.profileId.empty()) ||
        bytes.size() > limit)
        return refuse(Error::fail("Invalid virtual create request"));
    const auto key = normalizeArchiveName(name);
    if (Error e = availableName(stack, key))
        return refuse(std::move(e));
    ContentWritablePaths paths;
    if (Error e = contentWritablePaths(roots, scope.targetId, scope.profileId, compatibility, scope.sessionId,
                                       temporaryVanilla, paths))
        return refuse(std::move(e));
    return publish(stack, scope, key, {}, paths, temporaryVanilla, sources, bytes, limit, out);
}

Error ContentCopyIndex::availableName(const ContentStack &stack, const std::string &key) const {
    const auto visible = visibleEntries(stack);
    if (hidden(key) || _records.count(key) || visible.count(key))
        return Error::fail("Virtual destination name already exists");
    const auto prefix = key + "/";
    const auto original = stack._visible.lower_bound(prefix);
    const auto retained = _records.lower_bound(prefix);
    if (stack._visible.count(key) || (original != stack._visible.end() && original->first.starts_with(prefix)) ||
        (retained != _records.end() && retained->first.starts_with(prefix)))
        return Error::fail("Virtual destination conflicts with retained namespace");
    const auto descendant = visible.lower_bound(prefix);
    if (descendant != visible.end() && descendant->first.starts_with(prefix))
        return Error::fail("Virtual destination would replace a directory");
    for (auto slash = key.find('/'); slash != std::string::npos; slash = key.find('/', slash + 1))
        if (visible.count(key.substr(0, slash)) || stack._visible.count(key.substr(0, slash)) ||
            _records.count(key.substr(0, slash)) || hidden(key.substr(0, slash)))
            return Error::fail("Virtual destination parent is a file");
    for (const auto &marker : _renameSources)
        if (marker.starts_with(prefix))
            return Error::fail("Virtual destination conflicts with a retired name");
    return Error::success();
}

ContentCopyResult ContentCopyIndex::rename(const ContentStack &stack, const ContentCopyScope &scope,
                                           std::string_view from, std::string_view to, const ContentStorageRoots &roots,
                                           std::string_view compatibility, bool temporaryVanilla,
                                           const std::vector<ProtectedContentRoot> &sources, uint64_t limit,
                                           ContentCopyRecord &out) {
    const auto refuse = [](Error error) { return ContentCopyResult{ContentCopyState::kRefused, std::move(error), {}}; };
    if (!matches(stack, scope) || !validContentName(from) || !validContentName(to) || isContentStageName(from) ||
        isContentStageName(to) || isContentManifestName(normalizeArchiveName(from)) ||
        isContentManifestName(normalizeArchiveName(to)) || (temporaryVanilla && !scope.profileId.empty()))
        return refuse(Error::fail("Invalid virtual rename request"));
    const auto oldKey = normalizeArchiveName(from);
    const auto newKey = normalizeArchiveName(to);
    ContentOverlayEntry entry;
    if (Error e = attributes(stack, scope, oldKey, entry))
        return refuse(std::move(e));
    if (entry.entry.directory)
        return refuse(Error::fail("Virtual rename requires a file"));
    if (Error e = availableName(stack, newKey))
        return refuse(std::move(e));
    ContentCopyRecord next;
    if (entry.redirected) {
        std::vector<uint8_t> bytes;
        if (Error e = read(stack, scope, oldKey, roots, compatibility, temporaryVanilla, sources, limit, bytes))
            return refuse(std::move(e));
        next = _records.at(oldKey);
    } else {
        const auto result = copy(stack, scope, oldKey, roots, compatibility, temporaryVanilla, sources, limit, next);
        if (result.state != ContentCopyState::kPublished || result.error)
            return result;
    }
    // Mutations are serialized by the caller. No fallible filesystem operation follows publication.
    auto record = _records.extract(oldKey);
    record.key() = newKey;
    record.mapped().name = newKey;
    next.name = newKey;
    _records.insert(std::move(record));
    auto original = _originalBytes.extract(oldKey);
    if (!original.empty()) {
        original.key() = newKey;
        _originalBytes.insert(std::move(original));
    }
    _whiteouts.insert(oldKey);
    _renameSources.insert(oldKey);
    _viewGeneration = std::make_shared<const int>(0);
    out = std::move(next);
    return {ContentCopyState::kPublished, Error::success(), {}};
}

ContentCopyResult ContentCopyIndex::publish(const ContentStack &stack, const ContentCopyScope &scope,
                                            const std::string &key, const std::string &origin,
                                            const ContentWritablePaths &paths, bool temporaryVanilla,
                                            const std::vector<ProtectedContentRoot> &sources,
                                            std::span<const uint8_t> bytes, uint64_t limit, ContentCopyRecord &out,
                                            const ContentCopyRecord *prior, const std::vector<uint8_t> *original) {
    const auto refuse = [](Error error) { return ContentCopyResult{ContentCopyState::kRefused, std::move(error), {}}; };
    for (const auto &[existingName, existing] : _records)
        if (existing.published && existing.storageRoot != paths.redirected)
            return refuse(Error::fail("Writable copy storage root changed"));
    if (sources.empty())
        return refuse(Error::fail("Missing protected content inventory"));
    if (Error e = validateContentWritablePaths(paths, temporaryVanilla, sources))
        return refuse(std::move(e));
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
    if (!std::equal(verified.begin(), verified.end(), bytes.begin(), bytes.end()) || !matches(stack, scope) ||
        stack.source(prior ? prior->originName : key) != origin)
        return unpublished(Error::fail("Writable copy verification failed"));
    auto view = std::make_shared<const int>(0);
    std::string originName = origin.empty() ? std::string{} : key;
    if (prior)
        originName = prior->originName;
    ContentCopyRecord next{key, origin, id, true, paths.redirected, std::move(originName)};
    _records.insert_or_assign(key, next);
    if (!origin.empty() && !prior)
        _originalBytes.emplace(key, original ? *original : std::vector<uint8_t>(bytes.begin(), bytes.end()));
    _viewGeneration = std::move(view);
    out = std::move(next);
    return {ContentCopyState::kPublished, Error::success(), {}};
}

bool ContentCopyIndex::hidden(std::string_view key) const {
    if (_whiteouts.count(std::string(key)) || _whiteouts.count(std::string(key) + "/"))
        return true;
    for (auto slash = key.find('/'); slash != std::string_view::npos; slash = key.find('/', slash + 1))
        if (_whiteouts.count(std::string(key.substr(0, slash + 1))))
            return true;
    return false;
}

Error ContentCopyIndex::remove(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                               bool directory) {
    if (!validContentName(name) || isContentStageName(name))
        return Error::fail("Invalid virtual deletion name");
    ContentOverlayEntry entry;
    if (Error e = attributes(stack, scope, name, entry))
        return e;
    if (entry.entry.directory != directory)
        return Error::fail("Virtual deletion kind mismatch");
    auto view = std::make_shared<const int>(0);
    _whiteouts.insert(entry.entry.name + (directory ? "/" : ""));
    _viewGeneration = std::move(view);
    return Error::success();
}

Error ContentCopyIndex::restore(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                                bool directory) {
    if (!matches(stack, scope) || !validContentName(name) || isContentStageName(name))
        return Error::fail("Invalid virtual restoration request");
    const auto marker = normalizeArchiveName(name) + (directory ? "/" : "");
    if (!_whiteouts.count(marker) || _renameSources.count(marker))
        return Error::fail("Virtual deletion not found");
    auto view = std::make_shared<const int>(0);
    _whiteouts.erase(marker);
    _viewGeneration = std::move(view);
    return Error::success();
}

Error ContentCopyIndex::lookup(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                               ContentCopyRecord &out) const {
    if (!matches(stack, scope) || !validContentName(name) || isContentStageName(name))
        return Error::fail("Invalid or stale writable copy provenance");
    const auto key = normalizeArchiveName(name);
    const auto it = _records.find(key);
    if (it == _records.end() || hidden(key) || stack.source(it->second.originName) != it->second.origin)
        return Error::fail("Writable copy source is not authorized");
    out = it->second;
    return Error::success();
}

std::map<std::string, ContentOverlayEntry> ContentCopyIndex::visibleEntries(const ContentStack &stack) const {
    std::map<std::string, ContentOverlayEntry> visible;
    for (const auto &[key, index] : stack._visible) {
        if (isContentStageName(key) || hidden(key))
            continue;
        const auto &origin = stack._layers[index].content.id;
        const auto it = _records.find(key);
        const bool redirected = it != _records.end() && it->second.published && it->second.origin == origin;
        visible.emplace(key, ContentOverlayEntry{{key, false, origin}, redirected});
    }
    for (const auto &[key, record] : _records)
        if (record.published && stack.source(record.originName) == record.origin && !hidden(key))
            visible.emplace(key, ContentOverlayEntry{{key, false, record.origin}, true});
    return visible;
}

Error ContentCopyIndex::attributes(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                                   ContentOverlayEntry &out) const {
    if (!matches(stack, scope) || (!name.empty() && !validContentName(name)) || isContentStageName(name))
        return Error::fail("Invalid or stale writable overlay view");
    const auto key = normalizeArchiveName(name);
    if (hidden(key))
        return Error::fail("Virtual overlay path hidden");
    const auto record = _records.find(key);
    if (record != _records.end() && record->second.published) {
        if (stack.source(record->second.originName) != record->second.origin)
            return Error::fail("Writable copy source is not authorized");
        out = {{key, false, record->second.origin}, true};
        return Error::success();
    }
    ContentEntry original;
    if (!stack.attributes(key, original) && !original.directory) {
        out = {original,
               record != _records.end() && record->second.published && record->second.origin == original.source};
        return Error::success();
    }
    const auto prefix = key.empty() ? key : key + "/";
    bool directory = key.empty();
    for (auto it = stack._visible.lower_bound(prefix);
         !directory && it != stack._visible.end() && it->first.starts_with(prefix); ++it)
        directory = !isContentStageName(it->first) && !hidden(it->first);
    for (auto it = _records.lower_bound(prefix); !directory && it != _records.end() && it->first.starts_with(prefix);
         ++it)
        directory =
            it->second.published && stack.source(it->second.originName) == it->second.origin && !hidden(it->first);
    if (directory) {
        out = {{key, true, {}}, false};
        return Error::success();
    }
    return Error::fail("Virtual overlay path not found");
}

Error ContentCopyIndex::listDirectory(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                                      std::vector<ContentOverlayEntry> &out) const {
    ContentOverlayEntry directory;
    if (Error e = attributes(stack, scope, name, directory))
        return e;
    if (!directory.entry.directory)
        return Error::fail("Virtual overlay path is not a directory");
    const auto prefix = directory.entry.name.empty() ? directory.entry.name : directory.entry.name + "/";
    const auto visible = visibleEntries(stack);
    std::map<std::string, ContentOverlayEntry> children;
    for (auto it = visible.lower_bound(prefix); it != visible.end() && it->first.starts_with(prefix); ++it) {
        const auto slash = it->first.find('/', prefix.size());
        if (slash == std::string::npos)
            children.emplace(it->first, it->second);
        else {
            const auto child = it->first.substr(0, slash);
            children.emplace(child, ContentOverlayEntry{{child, true, {}}, false});
        }
    }
    std::vector<ContentOverlayEntry> next;
    for (auto &[key, entry] : children)
        next.push_back(std::move(entry));
    out = std::move(next);
    return Error::success();
}

Error ContentCopyIndex::read(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                             const ContentStorageRoots &roots, std::string_view compatibility, bool temporaryVanilla,
                             const std::vector<ProtectedContentRoot> &sources, uint64_t limit,
                             std::vector<uint8_t> &out) const {
    std::unique_ptr<ContentReader> reader;
    if (Error e =
            openReader(stack, scope, name, roots, compatibility, temporaryVanilla, sources, {limit, limit}, reader))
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
                                   const ContentStorageRoots &roots, std::string_view compatibility,
                                   bool temporaryVanilla, const std::vector<ProtectedContentRoot> &sources,
                                   ContentReadBudget budget, std::unique_ptr<ContentReader> &out) const {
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

Error ContentCopyIndex::mapWrite(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                                 const ContentStorageRoots &roots, std::string_view compatibility,
                                 bool temporaryVanilla, const std::vector<ProtectedContentRoot> &sources,
                                 uint64_t limit, ContentWriteMapping &out) const {
    ContentOverlayEntry entry;
    if (Error e = attributes(stack, scope, name, entry))
        return e;
    if (entry.entry.directory || isContentManifestName(entry.entry.name) || sources.empty() ||
        (!entry.redirected && _records.count(entry.entry.name)))
        return Error::fail("Invalid writable mapping source");
    ContentWritablePaths paths;
    if (Error e = contentWritablePaths(roots, scope.targetId, scope.profileId, compatibility, scope.sessionId,
                                       temporaryVanilla, paths))
        return e;
    if (Error e = validateContentWritablePaths(paths, temporaryVanilla, sources))
        return e;
    for (const auto &[key, record] : _records)
        if (record.published && record.storageRoot != paths.redirected)
            return Error::fail("Writable mapping storage root changed");
    ContentWriteMapping next;
    if (Error e = read(stack, scope, name, roots, compatibility, temporaryVanilla, sources, limit, next._expected))
        return e;
    next._edited = next._expected;
    next._view = _viewGeneration;
    next._name = entry.entry.name;
    next._root = paths.redirected;
    next._limit = limit;
    out = std::move(next);
    return Error::success();
}

ContentCopyResult ContentCopyIndex::commitMapping(const ContentStack &stack, const ContentCopyScope &scope,
                                                  const ContentStorageRoots &roots, std::string_view compatibility,
                                                  bool temporaryVanilla,
                                                  const std::vector<ProtectedContentRoot> &sources,
                                                  const ContentWriteMapping &mapping, ContentCopyRecord &out) {
    const auto refuse = [](Error error) { return ContentCopyResult{ContentCopyState::kRefused, std::move(error), {}}; };
    if (!matches(stack, scope) || mapping._view.lock() != _viewGeneration || sources.empty())
        return refuse(Error::fail("Stale writable mapping"));
    ContentWritablePaths paths;
    if (Error e = contentWritablePaths(roots, scope.targetId, scope.profileId, compatibility, scope.sessionId,
                                       temporaryVanilla, paths))
        return refuse(std::move(e));
    if (paths.redirected != mapping._root)
        return refuse(Error::fail("Writable mapping storage binding changed"));
    ContentOverlayEntry entry;
    if (Error e = attributes(stack, scope, mapping._name, entry))
        return refuse(std::move(e));
    const auto it = _records.find(mapping._name);
    if (it != _records.end() && !it->second.published)
        return refuse(Error::fail("Writable mapping source is metadata only"));
    std::vector<uint8_t> current;
    if (Error e =
            read(stack, scope, mapping._name, roots, compatibility, temporaryVanilla, sources, mapping._limit, current))
        return refuse(std::move(e));
    if (current != mapping._expected)
        return refuse(Error::fail("Writable mapping source bytes changed"));
    // A fresh object avoids replacing a file still held open by a reader on Windows.
    return publish(stack, scope, mapping._name, entry.entry.source, paths, temporaryVanilla, sources, mapping._edited,
                   mapping._limit, out, it == _records.end() ? nullptr : &it->second, &mapping._expected);
}

Error ContentCopyIndex::recoveryEvidence(const ContentStack &stack, const ContentCopyScope &scope,
                                         std::string_view compatibility, uint64_t limit,
                                         std::vector<uint8_t> &out) const {
    std::vector<uint8_t> bytes;
    EvidenceWriter writer(bytes, limit);
    if (!writer.text("RMS-overlay-1") || !writer.text(scope.targetId) || !writer.text(scope.profileId) ||
        !writer.text(compatibility) || !writer.text(std::to_string(stack._layers.size())))
        return Error::fail("Overlay evidence exceeds budget");
    for (const auto &layer : stack._layers) {
        if (!writer.text(layer.content.id) || !writer.text(std::to_string(static_cast<int>(layer.content.kind))) ||
            !writer.text(std::to_string(layer.content.deletions.size())))
            return Error::fail("Overlay evidence exceeds budget");
        const std::set<std::string> deletions(layer.content.deletions.begin(), layer.content.deletions.end());
        for (const auto &name : deletions)
            if (!writer.text(name))
                return Error::fail("Overlay evidence exceeds budget");
        if (!writer.text(std::to_string(layer.names.size())))
            return Error::fail("Overlay evidence exceeds budget");
        for (const auto &[key, name] : layer.names) {
            std::vector<uint8_t> source;
            if (!writer.text(key))
                return Error::fail("Overlay evidence exceeds budget");
            if (Error e = readEvidence(*layer.content.archive, key, writer.remaining(), source))
                return e;
            if (!writer.field(source))
                return Error::fail("Overlay evidence exceeds budget");
        }
    }
    out = std::move(bytes);
    return Error::success();
}

ContentCreateResult ContentCopyIndex::checkpoint(const ContentStack &stack, const ContentCopyScope &scope,
                                                 const ContentStorageRoots &roots, std::string_view compatibility,
                                                 const std::vector<ProtectedContentRoot> &sources, uint64_t limit,
                                                 std::string &checkpointId) const {
    const auto refuse = [](Error e) { return ContentCreateResult{ContentCreateState::kRefused, std::move(e)}; };
    if (!matches(stack, scope) || scope.profileId.empty() || sources.empty())
        return refuse(Error::fail("Invalid persistent overlay scope"));
    ContentWritablePaths paths;
    if (Error e =
            contentWritablePaths(roots, scope.targetId, scope.profileId, compatibility, scope.sessionId, false, paths))
        return refuse(std::move(e));
    std::vector<uint8_t> evidence;
    if (Error e = recoveryEvidence(stack, scope, compatibility, limit, evidence))
        return refuse(std::move(e));
    std::string id;
    if (Error e = newContentIdentity(id))
        return refuse(std::move(e));
    std::vector<uint8_t> receipt;
    EvidenceWriter writer(receipt, limit);
    if (!writer.text(id) || !writer.field(evidence) || !writer.text("RMS-mutations-2"))
        return refuse(Error::fail("Overlay checkpoint exceeds budget"));
    for (const auto &[key, record] : _records) {
        if (!record.published)
            continue;
        if (record.storageRoot != paths.redirected)
            return refuse(Error::fail("Overlay checkpoint binding mismatch"));
        std::vector<uint8_t> source;
        if (!record.origin.empty()) {
            const auto *layer = stack.find(record.originName);
            const auto original = _originalBytes.find(key);
            if (!layer || layer->content.id != record.origin || original == _originalBytes.end())
                return refuse(Error::fail("Overlay checkpoint binding mismatch"));
            if (Error e = readEvidence(*layer->content.archive, record.originName, writer.remaining(), source))
                return refuse(std::move(e));
            if (source != original->second)
                return refuse(Error::fail("Original source changed since copy"));
        }
        if (!writer.text(key) || !writer.text(record.origin) || !writer.text(record.originName) ||
            !writer.text(record.storageId) || !writer.field(source))
            return refuse(Error::fail("Overlay checkpoint exceeds budget"));
        std::vector<uint8_t> redirected;
        if (Error e = readWritableContentFile(paths, false, ContentStoragePurpose::kRedirected,
                                              "copy-" + record.storageId, sources, writer.remaining(), redirected))
            return refuse(std::move(e));
        if (!writer.field(redirected))
            return refuse(Error::fail("Overlay checkpoint exceeds budget"));
    }
    if (!writer.text(""))
        return refuse(Error::fail("Overlay checkpoint exceeds budget"));
    const std::set<std::string> markers(_whiteouts.begin(), _whiteouts.end());
    for (const auto &marker : markers)
        if (!writer.text(marker) || !writer.text(_renameSources.count(marker) ? "rename" : "delete"))
            return refuse(Error::fail("Overlay checkpoint exceeds budget"));
    if (!writer.text(""))
        return refuse(Error::fail("Overlay checkpoint exceeds budget"));
    if (!matches(stack, scope))
        return refuse(Error::fail("Overlay checkpoint view changed"));
    const auto result = createContentFile(paths, false, ContentStoragePurpose::kRedirected, "checkpoint-" + id, sources,
                                          receipt, limit);
    if (result.state != ContentCreateState::kCreated || result.error)
        return result;
    std::vector<uint8_t> verified;
    if (Error e = readWritableContentFile(paths, false, ContentStoragePurpose::kRedirected, "checkpoint-" + id, sources,
                                          limit, verified))
        return {ContentCreateState::kIncomplete, std::move(e)};
    if (verified != receipt)
        return {ContentCreateState::kIncomplete, Error::fail("Overlay checkpoint verification failed")};
    checkpointId = id;
    return result;
}

Error ContentCopyIndex::recover(const ContentStack &stack, const ContentCopyScope &scope,
                                const ContentStorageRoots &roots, std::string_view compatibility,
                                const std::vector<ProtectedContentRoot> &sources, std::string_view checkpointId,
                                uint64_t limit) {
    if (!stack._readerGeneration || scope.profileId.empty() || sources.empty() || !validLocalContentId(checkpointId))
        return Error::fail("Invalid persistent overlay recovery");
    ContentWritablePaths paths;
    if (Error e =
            contentWritablePaths(roots, scope.targetId, scope.profileId, compatibility, scope.sessionId, false, paths))
        return e;
    std::vector<uint8_t> receipt;
    if (Error e = readWritableContentFile(paths, false, ContentStoragePurpose::kRedirected,
                                          "checkpoint-" + std::string(checkpointId), sources, limit, receipt))
        return e;
    EvidenceReader reader(receipt);
    std::span<const uint8_t> saved;
    std::vector<uint8_t> evidence;
    std::string savedId;
    if (!reader.text(savedId) || savedId != checkpointId || !reader.field(saved))
        return Error::fail("Invalid overlay checkpoint");
    if (Error e = recoveryEvidence(stack, scope, compatibility, limit, evidence))
        return e;
    if (!std::equal(saved.begin(), saved.end(), evidence.begin(), evidence.end()))
        return Error::fail("Overlay configuration or source evidence changed");
    std::string version;
    if (!reader.text(version) || version != "RMS-mutations-2")
        return Error::fail("Unsupported overlay mutation checkpoint version");
    std::map<std::string, ContentCopyRecord> records;
    std::map<std::string, std::vector<uint8_t>> originals;
    std::set<std::string> ids;
    while (true) {
        std::string key;
        std::string origin;
        std::string originName;
        std::string id;
        if (!reader.text(key))
            return Error::fail("Incomplete overlay checkpoint");
        if (key.empty())
            break;
        std::span<const uint8_t> original;
        std::span<const uint8_t> redirected;
        if (!reader.text(origin) || !reader.text(originName) || !reader.text(id) || !reader.field(original) ||
            !reader.field(redirected) || !validContentName(key) || normalizeArchiveName(key) != key ||
            isContentStageName(key) || !validLocalContentId(id) || !ids.insert(id).second || records.count(key))
            return Error::fail("Invalid overlay checkpoint record");
        std::vector<uint8_t> bytes;
        if (origin.empty()) {
            if (!originName.empty() || !original.empty())
                return Error::fail("Invalid generated overlay provenance");
        } else {
            const auto *layer = stack.find(originName);
            if (!validContentName(originName) || normalizeArchiveName(originName) != originName ||
                isContentStageName(originName) || !layer || layer->content.id != origin)
                return Error::fail("Overlay checkpoint origin changed");
            if (Error e = readEvidence(*layer->content.archive, originName, original.size(), bytes))
                return e;
            if (!std::equal(original.begin(), original.end(), bytes.begin(), bytes.end()))
                return Error::fail("Overlay original bytes changed");
        }
        if (Error e = readWritableContentFile(paths, false, ContentStoragePurpose::kRedirected, "copy-" + id, sources,
                                              redirected.size(), bytes))
            return e;
        if (!std::equal(redirected.begin(), redirected.end(), bytes.begin(), bytes.end()))
            return Error::fail("Overlay redirected bytes changed");
        records.emplace(key, ContentCopyRecord{key, origin, id, true, paths.redirected, originName});
        if (!origin.empty())
            originals.emplace(key, std::vector<uint8_t>(original.begin(), original.end()));
    }
    std::unordered_set<std::string> whiteouts;
    std::unordered_set<std::string> retired;
    while (true) {
        std::string marker;
        std::string kind;
        if (!reader.text(marker))
            return Error::fail("Incomplete overlay whiteout evidence");
        if (marker.empty())
            break;
        if (!validContentDeletion(marker) || normalizeArchiveName(marker) != marker || isContentStageName(marker) ||
            !reader.text(kind) || (kind != "delete" && kind != "rename") || !whiteouts.insert(marker).second)
            return Error::fail("Invalid overlay whiteout evidence");
        if (kind == "rename") {
            if (marker.ends_with('/') || records.count(marker))
                return Error::fail("Invalid retired overlay name");
            retired.insert(marker);
        }
    }
    if (!reader.empty())
        return Error::fail("Unexpected trailing overlay evidence");
    std::set<std::string> names;
    for (const auto &[key, index] : stack._visible)
        names.insert(key);
    names.insert(retired.begin(), retired.end());
    std::set<std::string> origins;
    for (const auto &[key, record] : records) {
        if (record.originName != key) {
            if (names.count(key) || isContentManifestName(key) ||
                (!record.origin.empty() && !retired.count(record.originName)))
                return Error::fail("Invalid overlay destination");
        }
        if (!record.origin.empty() && !origins.insert(record.originName).second)
            return Error::fail("Duplicate overlay origin");
        names.insert(key);
    }
    for (const auto &name : retired)
        if (stack._visible.count(name) && !origins.count(name))
            return Error::fail("Retired immutable name has no redirected origin");
    for (const auto &name : names)
        for (auto slash = name.find('/'); slash != std::string::npos; slash = name.find('/', slash + 1))
            if (names.count(name.substr(0, slash)))
                return Error::fail("Overlay namespace collision");
    for (const auto &marker : whiteouts) {
        if (marker.ends_with('/')) {
            const auto it = names.lower_bound(marker);
            if (it == names.end() || !it->starts_with(marker))
                return Error::fail("Unknown overlay directory whiteout");
        } else if (!names.count(marker)) {
            return Error::fail("Unknown overlay file whiteout");
        }
    }
    if (Error e = begin(stack, scope))
        return e;
    _records = std::move(records);
    _whiteouts = std::move(whiteouts);
    _renameSources = std::move(retired);
    _originalBytes = std::move(originals);
    return Error::success();
}

} // namespace reluva
