// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_copy.h"

#include "common/content_names.h"

namespace reluva {

Error ContentCopyIndex::begin(const ContentStack &stack, const ContentCopyScope &scope) {
    if (!stack._readerGeneration || !validLocalContentId(scope.targetId) ||
        (!scope.profileId.empty() && !validLocalContentId(scope.profileId)) || !validLocalContentId(scope.sessionId))
        return Error::fail("Invalid writable copy scope or source view");
    _scope = scope;
    _generation = stack._readerGeneration;
    _records.clear();
    return Error::success();
}

bool ContentCopyIndex::matches(const ContentStack &stack, const ContentCopyScope &scope) const {
    const auto generation = _generation.lock();
    return generation && generation == stack._readerGeneration && scope == _scope;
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
    ContentCopyRecord next{key, origin, std::string(storageId)};
    _records.emplace(key, next);
    out = std::move(next);
    return Error::success();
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

} // namespace reluva
