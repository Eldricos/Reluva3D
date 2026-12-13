// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_mount.h"
#include "common/content_profile.h"
#include "common/content_write.h"

namespace reluva {

/** Execution domains are not interchangeable, even for identical bytes. */
enum class ContentExecutableOperation {
    kGuestLoad,
    kGuestModify,
    kHostNative,
    kScript, ///< a mod's script, in Reluva's own sandbox (content_script.h)
};

/** Trusted adapter classification of a visible mod resource.
 * The engine adapter, not the mod's manifest, names the executable target.
 */
struct ContentExecutableRequest {
    ContentExecutableOperation operation = ContentExecutableOperation::kGuestLoad;
    std::string localId;
    /** The mod-supplied code or modification resource. */
    std::string name;
    /** Guest modification only: the visible executable the modification changes. */
    std::string target;
    /** Logical container holding both resources; empty for the loose stack. */
    std::string container;
    bool operator==(const ContentExecutableRequest &) const = default;
};

/** Owned inputs released by one confirmed guest modification.
 * Inputs and snapshots are in the same order: the target, then the modification.
 */
struct ContentExecutableModification {
    std::vector<ContentCacheInput> inputs;
    std::vector<ContentTransformInput> snapshots;
};

/** Review evidence only; cannot be constructed from manifest fields.
 * The adapter supplies the freshly resolved registered plan and its active
 * stack, serializes mutations and obtains explicit user consent. A review
 * ends when it is confirmed or revoked, when the stack it was captured
 * from is remounted, or when the plan's reviewed scope changes; the session
 * token in that scope is how an adapter revokes every review of a session.
 */
class ContentExecutableReview {
public:
    ContentExecutableReview() = default;
    ContentExecutableReview(const ContentExecutableReview &) = delete;
    ContentExecutableReview &operator=(const ContentExecutableReview &) = delete;
    ContentExecutableReview(ContentExecutableReview &&) = default;
    ContentExecutableReview &operator=(ContentExecutableReview &&) = default;
    /** Capture bounded executable evidence for presentation to the user.
     * The budget covers the code and, for a modification, its target together.
     * Host-native execution is not supported by RMS.
     */
    static Error inspect(const ContentLaunchPlan &plan, const ContentStack &stack,
                         const ContentExecutableRequest &request, ContentReadBudget budget,
                         ContentExecutableReview &out);
    /** Capture evidence from the logical container the request names. */
    static Error inspect(const ContentLaunchPlan &plan, const ContentContainers &containers,
                         const ContentExecutableRequest &request, ContentReadBudget budget,
                         ContentExecutableReview &out);

    /** Normalized resources and operation covered by the review. */
    const ContentExecutableRequest &request() const { return _request; }
    /** Freshly observed installed version, not last-known registry metadata. */
    const std::string &version() const { return _version; }
    /** SHA-256 of the actual captured executable bytes. */
    const std::string &digest() const { return _digest; }
    /** Layer that supplied the modification target; empty for a load. */
    const std::string &targetOrigin() const { return _targetOrigin; }
    /** SHA-256 of the captured target bytes; empty for a load. */
    const std::string &targetDigest() const { return _targetDigest; }
    /** The target, profile, revision and session reviewed by the adapter. */
    const ContentReviewScope &scope() const { return _group.effective.scope; }

    /** Only call after explicit consent to a guest load review. Recheck the
     * active generation, exact installed evidence and bytes, then consume the
     * review. Failure preserves the review and output. The caller must use the
     * returned owned bytes, not reopen a path. No runtime execution is performed.
     */
    Error confirm(const ContentLaunchPlan &plan, const ContentStack &stack, ContentExecutableOperation operation,
                  ContentReadBudget budget, std::vector<uint8_t> &out);
    Error confirm(const ContentLaunchPlan &plan, const ContentContainers &containers,
                  ContentExecutableOperation operation, ContentReadBudget budget, std::vector<uint8_t> &out);

    /** As confirm, for a guest modification review. Releases the target and
     * modification snapshots for executeContentModification only.
     */
    Error confirmModification(const ContentLaunchPlan &plan, const ContentStack &stack, ContentReadBudget budget,
                              ContentExecutableModification &out);

    /** End the review without using it. */
    void revoke() { _generation.reset(); }

private:
    struct Capture;
    static Error capture(const ContentLaunchPlan &plan, const ContentStack &stack,
                         const ContentExecutableRequest &request, ContentReadBudget budget,
                         ContentExecutableReview &out, Capture &bytes);
    Error recheck(const ContentLaunchPlan &plan, const ContentStack &stack, ContentExecutableOperation operation,
                  ContentReadBudget budget, Capture &out) const;
    ContentExecutableRequest _request;
    RegisteredGroupReview _group;
    OfficialConfigurationProposal _official;
    std::string _native;
    std::string _version;
    std::string _digest;
    std::string _memberIdentity;
    std::string _targetOrigin;
    std::string _targetDigest;
    std::string _targetIdentity;
    std::weak_ptr<const int> _generation;
};

/** Run a trusted in-process guest code modification on confirmed inputs only.
 * The request must declare exactly the modification's inputs and their
 * confirmed identities; executeContentTransform then rechecks them against
 * the current stack. The expected output size and digest come from trusted
 * evidence independent of the modification, so its output is authorized
 * separately from its inputs. Publication is to the derived cache only;
 * the target executable is never replaced. This is not a sandbox.
 */
ContentReplaceResult executeContentModification(const ContentStack &stack,
                                                const ContentExecutableModification &modification,
                                                const ContentTransformRequest &request,
                                                const ContentWritablePaths &paths, bool temporaryVanilla,
                                                const std::vector<ProtectedContentRoot> &sources,
                                                const ContentTransformAdapter &adapter, std::string &outKey);

} // namespace reluva
