// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_stack.h"

#include "common/content_names.h"
#include "common/md5.h"
#include "common/sha256.h"

#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <new>
#include <stdexcept>
#include <set>

namespace reluva {

namespace {

class AuthorizedReader : public ContentReader {
public:
    AuthorizedReader(std::unique_ptr<ContentReader> reader, std::weak_ptr<const int> generation)
        : _reader(std::move(reader)), _generation(std::move(generation)) {}
    uint64_t size() const override { return _generation.expired() ? 0 : _reader->size(); }
    uint64_t position() const override { return _generation.expired() ? 0 : _reader->position(); }
    uint64_t remainingBudget() const override { return _generation.expired() ? 0 : _reader->remainingBudget(); }
    Error seek(uint64_t position) override {
        if (_generation.expired())
            return Error::fail("Content reader authorization expired");
        return _reader->seek(position);
    }
    Error read(uint64_t length, std::vector<uint8_t> &out) override {
        if (_generation.expired())
            return Error::fail("Content reader authorization expired");
        return _reader->read(length, out);
    }

private:
    std::unique_ptr<ContentReader> _reader;
    std::weak_ptr<const int> _generation;
};

template<typename Hash>
void hashSize(Hash &hash, uint64_t size) {
    std::array<uint8_t, 8> bytes{};
    for (auto &byte : bytes) {
        byte = static_cast<uint8_t>(size);
        size >>= 8;
    }
    hash.update(bytes.data(), bytes.size());
}

template<typename Hash>
void hashText(Hash &hash, std::string_view text) {
    hashSize(hash, text.size());
    if (!text.empty())
        hash.update(text.data(), text.size());
}

bool hides(const std::unordered_set<std::string> &deletions, std::string_view key) {
    if (deletions.empty())
        return false;
    if (deletions.count(std::string(key)))
        return true;
    for (auto slash = key.find('/'); slash != std::string_view::npos; slash = key.find('/', slash + 1))
        if (deletions.count(std::string(key.substr(0, slash + 1))))
            return true;
    return false;
}

Error hashMemberBytes(Sha256 &hash, const Archive &archive, std::string_view key, ContentReadBudget &budget,
                      std::vector<uint8_t> *snapshot = nullptr) {
    std::unique_ptr<ContentReader> reader;
    if (Error e = archive.openReader(key, budget, reader))
        return e;
    if (!reader || reader->position() != 0)
        return Error::fail("Invalid integrity reader");
    const uint64_t size = reader->size();
    if (size > budget.total || (size != 0 && budget.perRead == 0))
        return Error::fail("Content integrity byte budget exceeded");
    hashSize(hash, size);
    uint64_t remaining = size;
    while (remaining != 0) {
        const uint64_t count = std::min({remaining, budget.perRead, uint64_t{65536}});
        std::vector<uint8_t> bytes;
        if (Error e = reader->read(count, bytes))
            return e;
        if (bytes.size() != count || reader->position() != size - remaining + count)
            return Error::fail("Invalid integrity reader result");
        hash.update(bytes.data(), bytes.size());
        if (snapshot)
            snapshot->insert(snapshot->end(), bytes.begin(), bytes.end());
        remaining -= count;
        budget.total -= count;
    }
    return Error::success();
}

} // namespace

Error contentCacheKey(const ContentCacheDescriptor &descriptor, std::string &out) {
    if (descriptor.target.empty() || descriptor.release.empty() || descriptor.adapterVersion.empty() ||
        descriptor.transformation.empty() || descriptor.transformationVersion.empty() ||
        descriptor.outputRole.empty() || descriptor.dependencies.empty())
        return Error::fail("Incomplete content cache descriptor");
    Sha256 hash;
    hashText(hash, "reluva-derived-cache-1");
    hashText(hash, descriptor.target);
    hashText(hash, descriptor.release);
    hashText(hash, descriptor.adapterVersion);
    hashText(hash, descriptor.transformation);
    hashText(hash, descriptor.transformationVersion);
    hashText(hash, descriptor.outputRole);
    hashText(hash, descriptor.options);
    hashSize(hash, descriptor.dependencies.size());
    for (const auto &dependency : descriptor.dependencies) {
        if (dependency.role.empty() || dependency.identity.size() != 64 ||
            dependency.identity.find_first_not_of("0123456789abcdef") != std::string::npos)
            return Error::fail("Invalid content cache dependency");
        hashText(hash, dependency.role);
        hashText(hash, dependency.identity);
    }
    out = hash.hexDigest();
    return Error::success();
}

Error validateContentTransformRequest(const ContentTransformRequest &request) {
    std::string key;
    if (Error e = contentCacheKey(request.descriptor, key))
        return e;
    if (request.inputs.size() != request.descriptor.dependencies.size() || request.inputBudget.perRead == 0 ||
        request.expectedSize > request.outputLimit || request.outputLimit > UINT64_MAX / 8 ||
        request.expectedDigest.size() != 64 ||
        request.expectedDigest.find_first_not_of("0123456789abcdef") != std::string::npos)
        return Error::fail("Invalid transformation bounds or output evidence");
    for (size_t i = 0; i < request.inputs.size(); ++i) {
        const auto &input = request.inputs[i];
        if (input.role != request.descriptor.dependencies[i].role || input.origin.empty() ||
            !validContentName(input.name))
            return Error::fail("Invalid transformation input declaration");
    }
    return Error::success();
}

Error ContentTransformOutput::append(std::span<const uint8_t> bytes) {
    if (_failed)
        return Error::fail("Transformation output already refused");
    if (bytes.size() > _limit - _bytes.size() || bytes.size() > _bytes.max_size() - _bytes.size()) {
        _failed = true;
        return Error::fail("Transformation output exceeds byte limit");
    }
    if (bytes.empty())
        return Error::success();
    const std::less<const uint8_t *> before;
    if (!_bytes.empty() && before(bytes.data(), _bytes.data() + _bytes.size()) &&
        before(_bytes.data(), bytes.data() + bytes.size())) {
        _failed = true;
        return Error::fail("Transformation output cannot append its own view");
    }
    try {
        _bytes.insert(_bytes.end(), bytes.begin(), bytes.end());
    } catch (const std::bad_alloc &) {
        _failed = true;
        return Error::fail("Transformation output allocation failed");
    } catch (const std::length_error &) {
        _failed = true;
        return Error::fail("Transformation output allocation exceeds capacity");
    }
    return Error::success();
}

Error ContentTransformOutput::verify(const ContentTransformRequest &request) const {
    if (Error e = validateContentTransformRequest(request))
        return e;
    if (_failed || _limit != request.outputLimit || _bytes.size() != request.expectedSize)
        return Error::fail("Transformation output does not satisfy bounds");
    Sha256 hash;
    hash.update(_bytes.data(), _bytes.size());
    if (hash.hexDigest() != request.expectedDigest)
        return Error::fail("Transformation output digest mismatch");
    return Error::success();
}

Error ContentStack::add(ContentLayer layer) {
    if (layer.id.empty() || !layer.archive)
        return Error::fail("Content layer needs an ID and an archive");
    for (const auto &existing : _layers)
        if (existing.content.id == layer.id)
            return Error::fail("Duplicate content layer: " + layer.id);

    std::unordered_set<std::string> deletions;
    for (const auto &name : layer.deletions) {
        if (!validContentDeletion(name))
            return Error::fail("Invalid deletion name: " + name);
        const auto key = normalizeArchiveName(name);
        if (isContentManagementName(key))
            continue;
        if (!deletions.insert(key).second)
            return Error::fail("Duplicate normalized deletion: " + name);
    }

    std::map<std::string, std::string> names;
    for (const auto &name : layer.archive->list()) {
        if (!validContentName(name))
            return Error::fail("Invalid content name: " + name);
        const auto key = normalizeArchiveName(name);
        if (isContentManagementName(key))
            continue;
        if (!layer.archive->has(key))
            return Error::fail("Archive lists an inaccessible resource: " + name);
        if (!names.emplace(key, name).second || deletions.count(key))
            return Error::fail("Ambiguous content name: " + name);
    }
    // Explicit whiteouts permit replacement without ambiguous file/directory names.
    auto visible = _visible;
    for (auto it = visible.begin(); it != visible.end();) {
        if (hides(deletions, it->first))
            it = visible.erase(it);
        else
            ++it;
    }
    for (const auto &[key, name] : names)
        visible[key] = _layers.size();
    for (const auto &[name, index] : visible) {
        for (auto slash = name.find('/'); slash != std::string::npos; slash = name.find('/', slash + 1)) {
            const auto parent = name.substr(0, slash);
            if (visible.count(parent))
                return Error::fail("File/directory content collision: " + parent + " and " + name);
        }
    }
    auto generation = std::make_shared<const int>(0);
    layer.deletions = std::move(deletions);
    _layers.push_back({std::move(layer), std::move(names)});
    _visible = std::move(visible);
    _readerGeneration = std::move(generation);
    return Error::success();
}

const ContentStack::IndexedLayer *ContentStack::find(std::string_view name) const {
    if (!validContentName(name))
        return nullptr;
    const auto it = _visible.find(normalizeArchiveName(name));
    return it == _visible.end() ? nullptr : &_layers[it->second];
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

Error ContentStack::readRange(std::string_view name, uint64_t offset, uint64_t length, uint64_t limit,
                              std::vector<uint8_t> &out) const {
    if (length > limit || length > UINT64_MAX - offset)
        return Error::fail("Content range exceeds resource limit or offset range");
    if (const auto *layer = find(name)) {
        std::vector<uint8_t> bytes;
        if (Error e = layer->content.archive->readRange(normalizeArchiveName(name), offset, length, limit, bytes))
            return e;
        if (bytes.size() != length)
            return Error::fail("Incomplete content range");
        out = std::move(bytes);
        return Error::success();
    }
    return Error::fail(std::string(name) + " not found");
}

Error ContentStack::openReader(std::string_view name, ContentReadBudget budget,
                               std::unique_ptr<ContentReader> &out) const {
    if (const auto *layer = find(name)) {
        std::unique_ptr<ContentReader> reader;
        if (Error e = layer->content.archive->openReader(normalizeArchiveName(name), budget, reader))
            return e;
        if (!reader)
            return Error::fail("Archive returned no content reader");
        out = std::make_unique<AuthorizedReader>(std::move(reader), _readerGeneration);
        return Error::success();
    }
    return Error::fail(std::string(name) + " not found");
}

std::vector<std::string> ContentStack::list() const {
    std::vector<std::string> out;
    out.reserve(_visible.size());
    for (const auto &[key, index] : _visible)
        out.push_back(_layers[index].names.at(key));
    return out;
}

Error ContentStack::attributes(std::string_view name, ContentEntry &out) const {
    if (!name.empty() && !validContentName(name))
        return Error::fail("Invalid virtual path");
    const auto key = normalizeArchiveName(name);
    if (const auto it = _visible.find(key); it != _visible.end()) {
        out = {key, false, _layers[it->second].content.id};
        return Error::success();
    }
    const auto prefix = key.empty() ? key : key + "/";
    const auto it = _visible.lower_bound(prefix);
    if (key.empty() || (it != _visible.end() && it->first.starts_with(prefix))) {
        out = {key, true, {}};
        return Error::success();
    }
    return Error::fail("Virtual path not found");
}

Error ContentStack::listDirectory(std::string_view name, std::vector<ContentEntry> &out) const {
    ContentEntry directory;
    if (Error e = attributes(name, directory))
        return e;
    if (!directory.directory)
        return Error::fail("Virtual path is not a directory");
    const auto prefix = directory.name.empty() ? directory.name : directory.name + "/";
    std::map<std::string, ContentEntry> children;
    for (auto it = _visible.lower_bound(prefix); it != _visible.end() && it->first.starts_with(prefix); ++it) {
        const auto slash = it->first.find('/', prefix.size());
        const auto child = it->first.substr(0, slash);
        if (slash == std::string::npos)
            children.emplace(child, ContentEntry{child, false, _layers[it->second].content.id});
        else
            children.emplace(child, ContentEntry{child, true, {}});
    }
    std::vector<ContentEntry> next;
    next.reserve(children.size());
    for (auto &[key, entry] : children)
        next.push_back(std::move(entry));
    out = std::move(next);
    return Error::success();
}

std::vector<ContentConflict> ContentStack::conflicts() const {
    std::map<std::string, std::vector<ContentContribution>> entries;
    for (const auto &layer : _layers) {
        for (auto &[key, contributions] : entries)
            if (hides(layer.content.deletions, key))
                contributions.push_back({layer.content.id, true});
        for (const auto &name : layer.content.deletions)
            if (!name.ends_with('/') && !entries.count(name))
                entries[name].push_back({layer.content.id, true});
        for (const auto &[key, name] : layer.names)
            entries[key].push_back({layer.content.id, false});
    }
    std::vector<ContentConflict> out;
    for (auto &[name, layers] : entries)
        if (layers.size() > 1)
            out.push_back({name, std::move(layers)});
    return out;
}

Error ContentStack::history(std::string_view name, bool compareBytes, std::vector<ContentHistoryEntry> &out) const {
    if (!validContentName(name))
        return Error::fail("Invalid virtual resource name");
    const auto key = normalizeArchiveName(name);
    std::vector<ContentHistoryEntry> next;
    if (isContentManagementName(key)) {
        out = std::move(next);
        return Error::success();
    }
    const auto *winner = find(key);
    std::vector<uint8_t> previous;
    bool hadFile = false;
    bool previousReadable = false;
    for (const auto &layer : _layers) {
        if (hides(layer.content.deletions, key))
            next.push_back({layer.content.id, layer.content.kind, true, false, ContentComparison::kNotCompared, {}});
        if (!layer.names.count(key))
            continue;
        ContentHistoryEntry entry;
        entry.id = layer.content.id;
        entry.kind = layer.content.kind;
        entry.winning = &layer == winner;
        if (compareBytes) {
            std::vector<uint8_t> bytes;
            const Error error = layer.content.archive->read(key, bytes);
            if (error) {
                entry.comparison = ContentComparison::kUnavailable;
                entry.readError = error.message;
            } else if (!hadFile) {
                entry.comparison = ContentComparison::kFirst;
            } else if (!previousReadable) {
                entry.comparison = ContentComparison::kUnavailable;
            } else {
                entry.comparison = bytes == previous ? ContentComparison::kIdentical : ContentComparison::kDifferent;
            }
            previous = std::move(bytes);
            previousReadable = !error;
            hadFile = true;
        }
        next.push_back(std::move(entry));
    }
    out = std::move(next);
    return Error::success();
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

Error ContentStack::integrityFingerprint(std::string_view context, ContentReadBudget budget, std::string &out) const {
    Sha256 hash;
    hashText(hash, "reluva-content-integrity-1");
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
            if (Error e = hashMemberBytes(hash, *layer.content.archive, key, budget))
                return Error::fail(layer.content.id + ": " + e.message);
        }
    }
    out = hash.hexDigest();
    return Error::success();
}

Error ContentStack::memberIntegrity(std::string_view layerId, std::string_view name, std::string_view context,
                                    ContentReadBudget budget, std::string &out) const {
    return memberIntegrityBounded(layerId, name, context, budget, out);
}

Error ContentStack::memberIntegrityBounded(std::string_view layerId, std::string_view name, std::string_view context,
                                           ContentReadBudget &budget, std::string &out) const {
    if (!validContentName(name) || context.empty())
        return Error::fail("Invalid member integrity request");
    const auto key = normalizeArchiveName(name);
    const IndexedLayer *layer = nullptr;
    if (layerId.empty()) {
        layer = find(key);
    } else {
        for (const auto &candidate : _layers)
            if (candidate.content.id == layerId) {
                layer = &candidate;
                break;
            }
    }
    if (!layer || !layer->names.count(key))
        return Error::fail("Indexed content member not found");
    Sha256 hash;
    hashText(hash, "reluva-content-member-1");
    hashText(hash, context);
    hashText(hash, layer->content.id);
    hashSize(hash, static_cast<uint64_t>(layer->content.kind));
    hashText(hash, key);
    if (Error e = hashMemberBytes(hash, *layer->content.archive, key, budget))
        return e;
    out = hash.hexDigest();
    return Error::success();
}

Error ContentStack::resolveCacheDependencies(const std::vector<ContentCacheInput> &inputs, ContentReadBudget budget,
                                             std::vector<ContentCacheDependency> &out) const {
    if (inputs.empty())
        return Error::fail("No content cache inputs");
    std::vector<ContentCacheDependency> next;
    next.reserve(inputs.size());
    for (const auto &input : inputs) {
        if (input.role.empty() || input.origin.empty() || !validContentName(input.name) ||
            source(input.name) != input.origin)
            return Error::fail("Cache input has no authorized visible origin");
        ContentCacheDependency dependency{input.role, {}};
        if (Error e =
                memberIntegrityBounded(input.origin, input.name, "derived-cache-input-1", budget, dependency.identity))
            return e;
        next.push_back(std::move(dependency));
    }
    out = std::move(next);
    return Error::success();
}

Error ContentStack::snapshotTransformInputs(const std::vector<ContentCacheInput> &inputs, ContentReadBudget budget,
                                            std::vector<ContentTransformInput> &out) const {
    if (inputs.empty())
        return Error::fail("No transformation inputs");
    std::vector<ContentTransformInput> next;
    next.reserve(inputs.size());
    for (const auto &input : inputs) {
        if (input.role.empty() || input.origin.empty() || !validContentName(input.name))
            return Error::fail("Invalid transformation input");
        const auto key = normalizeArchiveName(input.name);
        const auto *layer = find(key);
        if (!layer || layer->content.id != input.origin)
            return Error::fail("Transformation input has no authorized visible origin");
        ContentTransformInput captured{{input.role, {}}, {}};
        Sha256 hash;
        hashText(hash, "reluva-content-member-1");
        hashText(hash, "derived-cache-input-1");
        hashText(hash, layer->content.id);
        hashSize(hash, static_cast<uint64_t>(layer->content.kind));
        hashText(hash, key);
        if (Error e = hashMemberBytes(hash, *layer->content.archive, key, budget, &captured.bytes))
            return e;
        captured.dependency.identity = hash.hexDigest();
        next.push_back(std::move(captured));
    }
    out = std::move(next);
    return Error::success();
}

} // namespace reluva
