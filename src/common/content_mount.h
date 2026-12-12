// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_profile.h"

namespace reluva {

/**
 * Builds a stack for loose-file games. The caller supplies the base archive;
 * only selected layers are opened. A failed mount leaves out unchanged,
 * but consumes the caller's base archive. The caller must supply a base
 * archive for this plan's installation and release.
 * Engine-specific archive handling must use a separate adapter. Official
 * renames are refused: use mountContentSession for those.
 */
Error mountLooseContent(const ContentLaunchPlan &plan, std::unique_ptr<Archive> base, ContentStack &out);

/** Engine-supplied whole-file budget for official and mod loose readers.
 * Zero permits only empty files. The supplied base reader has its own policy.
 * The legacy overload retains the provisional 256 MiB limit.
 */
Error mountLooseContent(const ContentLaunchPlan &plan, std::unique_ptr<Archive> base, uint64_t maxResourceBytes,
                        ContentStack &out);

/** One adapter-supplied archive contribution to a logical container.
 * Origin uses base, official:<id> or mod:<id> from the resolved plan.
 */
struct ContainerContribution {
    std::string container;
    std::string origin;
    std::unique_ptr<Archive> archive;
    std::unordered_set<std::string> deletions;
};

/** Read-only container-scoped member namespaces. Container names are logical, not host paths. */
class ContentContainers {
public:
    /** Container identities in normalized order. */
    std::vector<std::string> list() const;
    /** Borrowed member view, valid until this collection is replaced. */
    const ContentStack *find(std::string_view container) const;

private:
    friend Error mountContentContainers(const ContentLaunchPlan &, std::vector<ContainerContribution>,
                                        ContentContainers &);
    std::map<std::string, ContentStack> _containers;
};

/** Publish independently addressed member stacks in resolved layer order.
 * The adapter supplies readers bound to the stated origin and logical container,
 * including any native ordering within a layer. Origin labels are not proof of
 * source identity. Reject contributions outside the mounted plan; failure leaves
 * out unchanged but consumes the supplied readers.
 */
Error mountContentContainers(const ContentLaunchPlan &plan, std::vector<ContainerContribution> contributions,
                             ContentContainers &out);

/**
 * Prepare a target's dedicated profile directory under an existing
 * management root, disjoint from every supplied protected source.
 * The caller must supply all protected roots and guard later writes.
 */
Error prepareProfileDirectory(const std::filesystem::path &root, std::string_view targetId,
                              const std::vector<std::filesystem::path> &protectedRoots, std::filesystem::path &out);

/** Separate writable locations, under a caller-owned application data root. */
struct ContentPaths {
    std::filesystem::path saves;
    std::filesystem::path settings;
    std::filesystem::path cache;
};

/**
 * Computes paths without creating directories. Target and profile IDs are
 * encoded as single path components; cacheKey identifies the resolved data.
 * The caller must verify the data root and enforce safe writes.
 */
Error contentPaths(const std::filesystem::path &dataRoot, std::string_view target, std::string_view profile,
                   std::string_view cacheKey, ContentPaths &out);

/**
 * Compute paths with an engine-defined save compatibility namespace.
 * Settings and cache retain their existing profile/configuration scope.
 * The namespace must be stable across compatible content changes.
 */
Error contentPathsForSave(const std::filesystem::path &dataRoot, std::string_view target, std::string_view profile,
                          std::string_view saveNamespace, std::string_view cacheKey, ContentPaths &out);

/**
 * Prepare namespaced paths with the same protected-root checks as the
 * legacy path helper. Existing saves are not automatically moved.
 */
Error prepareContentPathsForSave(const std::filesystem::path &dataRoot, std::string_view target,
                                 std::string_view profile, std::string_view saveNamespace, std::string_view cacheKey,
                                 const std::vector<std::filesystem::path> &protectedRoots, ContentPaths &out);

/**
 * Prepares profile directories beneath an existing, dedicated data root.
 * Refuses overlap with protected game/mod roots and existing symlink
 * components. Failure may leave empty directories, but out is unchanged.
 * Caller must include every protected root and guard writes
 * against concurrent filesystem mutation.
 */
Error prepareContentPaths(const std::filesystem::path &dataRoot, std::string_view target, std::string_view profile,
                          std::string_view cacheKey, const std::vector<std::filesystem::path> &protectedRoots,
                          ContentPaths &out);

/** Registry-aware preparation; all registered roots are included automatically. */
Error prepareRegisteredProfileDirectory(const std::filesystem::path &root, std::string_view targetId,
                                        const LocalModRegistry &registry,
                                        const std::vector<std::filesystem::path> &protectedRoots,
                                        std::filesystem::path &out);
Error prepareRegisteredContentPaths(const std::filesystem::path &dataRoot, std::string_view target,
                                    std::string_view profile, std::string_view saveNamespace, std::string_view cacheKey,
                                    const LocalModRegistry &registry,
                                    const std::vector<std::filesystem::path> &protectedRoots, ContentPaths &out);

} // namespace reluva
