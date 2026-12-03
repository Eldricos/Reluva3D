// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_profile.h"

#include <optional>

namespace reluva {

/** Metadata for an installed copy validated by the caller's discovery adapter. */
struct PortableModCandidate {
    std::string localId;
    std::string packageId;
    std::string version;
    std::string name;
    std::string engine;
    std::string game;
};

/** A portable reference, with a display hint for manifestless mods. */
struct PortableModReference {
    std::string packageId;
    std::string version;
    std::string name;
    bool operator==(const PortableModReference &) const = default;
};

/** Ordered choices only: no local paths, permissions, saves or target IDs. */
struct PortableContentProfile {
    std::string engine;
    std::string game;
    std::string name;
    std::vector<PortableModReference> mods;
    std::vector<std::string> officialContent;
    std::optional<size_t> nativeIndex;
    // Inert portable metadata, scoped to the original section.
    std::map<std::string, std::map<std::string, std::string>> metadata;
    bool operator==(const PortableContentProfile &) const = default;
};

/** Export choices using a caller-validated installed-copy catalog. */
Error exportContentProfile(const StoredContentProfile &profile, std::string_view engine, std::string_view game,
                           const std::vector<PortableModCandidate> &catalog, PortableContentProfile &out);

/**
 * Return exact package/version matches in catalog order for one reference.
 * Manifestless references never match automatically. A missing version
 * is unconstrained. Invalid candidates are rejected.
 */
Error portableModCandidates(const PortableContentProfile &profile, size_t index,
                            const std::vector<PortableModCandidate> &catalog, std::vector<std::string> &out);

/**
 * Convert a portable profile to a new local profile. Every slot requires
 * an explicit local selection, including unique matches. Manifestless
 * slots may map to any compatible candidate after user confirmation.
 * No saving, activation or compatibility override is performed.
 */
Error importContentProfile(const PortableContentProfile &profile, std::string_view engine, std::string_view game,
                           std::string_view targetId, const std::vector<PortableModCandidate> &catalog,
                           const std::vector<std::string> &selected, StoredContentProfile &out);

/** Read a versioned portable INI. Failure leaves out unchanged. */
Error readPortableContentProfile(const std::filesystem::path &path, PortableContentProfile &out);

/** Create a portable INI in trusted management storage; never overwrite an existing file. */
Error writePortableContentProfile(const std::filesystem::path &path, const PortableContentProfile &profile);

} // namespace reluva
