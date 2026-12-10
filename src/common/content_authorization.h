// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_profile.h"

namespace reluva {

/** Execution domains are not interchangeable, even for identical bytes. */
enum class ContentExecutableOperation { kGuestLoad, kGuestModify, kHostNative };

/** Trusted adapter classification of a visible loose mod resource. */
struct ContentExecutableRequest {
    ContentExecutableOperation operation = ContentExecutableOperation::kGuestLoad;
    std::string localId;
    std::string name;
    bool operator==(const ContentExecutableRequest &) const = default;
};

/** Review evidence only; cannot be constructed from manifest fields.
 * The adapter supplies the freshly resolved registered plan and its active
 * loose stack, serializes mutations and obtains explicit user consent.
 */
class ContentExecutableReview {
public:
    ContentExecutableReview() = default;
    ContentExecutableReview(const ContentExecutableReview &) = delete;
    ContentExecutableReview &operator=(const ContentExecutableReview &) = delete;
    ContentExecutableReview(ContentExecutableReview &&) = default;
    ContentExecutableReview &operator=(ContentExecutableReview &&) = default;
    /** Capture bounded executable evidence for presentation to the user.
     * Host-native execution is not supported by RMS.
     */
    static Error inspect(const ContentLaunchPlan &plan, const ContentStack &stack,
                         const ContentExecutableRequest &request, ContentReadBudget budget,
                         ContentExecutableReview &out);

    /** Normalized resource and operation covered by the review. */
    const ContentExecutableRequest &request() const { return _request; }
    /** Freshly observed installed version, not last-known registry metadata. */
    const std::string &version() const { return _version; }
    /** SHA-256 of the actual captured executable bytes. */
    const std::string &digest() const { return _digest; }
    /** The target, profile, revision and session reviewed by the adapter. */
    const ContentReviewScope &scope() const { return _group.effective.scope; }

    /** Only call after explicit consent to this review. Recheck the active
     * generation, exact installed evidence and bytes, then consume the review.
     * Failure preserves the review and output. The caller must use the returned
     * owned bytes, not reopen a path. No runtime execution is performed here.
     */
    Error confirm(const ContentLaunchPlan &plan, const ContentStack &stack, ContentExecutableOperation operation,
                  ContentReadBudget budget, std::vector<uint8_t> &out);

private:
    static Error capture(const ContentLaunchPlan &plan, const ContentStack &stack,
                         const ContentExecutableRequest &request, ContentReadBudget budget,
                         ContentExecutableReview &out, std::vector<uint8_t> &bytes);
    ContentExecutableRequest _request;
    RegisteredGroupReview _group;
    OfficialConfigurationProposal _official;
    std::string _native;
    std::string _version;
    std::string _digest;
    std::string _memberIdentity;
    std::weak_ptr<const int> _generation;
};

} // namespace reluva
