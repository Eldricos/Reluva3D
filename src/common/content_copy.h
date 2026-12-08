// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_stack.h"

namespace reluva {

/** Local session binding; empty profile denotes vanilla. */
struct ContentCopyScope {
    std::string targetId;
    std::string profileId;
    std::string sessionId;
    bool operator==(const ContentCopyScope &) const = default;
};

/** Provenance of one prospective redirected copy.
 * Storage identity is not a resource name or a host path.
 */
struct ContentCopyRecord {
    std::string name;
    std::string origin;
    std::string storageId;
    bool operator==(const ContentCopyRecord &) const = default;
};

/** In-memory provenance index for one exact authorized resource view.
 * Records alone do not authorize disk reads or prove copied bytes.
 * Any successful stack change invalidates the complete index, including
 * base-derived records. Cross-session persistence requires stronger evidence.
 */
class ContentCopyIndex {
public:
    /** Start a new empty index, bound to a nonempty resolved stack. */
    Error begin(const ContentStack &stack, const ContentCopyScope &scope);
    /** Capture the current winner, without reading or copying resource bytes.
     * Refuses duplicate logical names or storage identities.
     */
    Error record(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                 std::string_view storageId, ContentCopyRecord &out);
    /** Query a record only within its original authorized view and scope. */
    Error lookup(const ContentStack &stack, const ContentCopyScope &scope, std::string_view name,
                 ContentCopyRecord &out) const;

private:
    bool matches(const ContentStack &stack, const ContentCopyScope &scope) const;
    ContentCopyScope _scope;
    std::weak_ptr<const int> _generation;
    std::map<std::string, ContentCopyRecord> _records;
};

} // namespace reluva
