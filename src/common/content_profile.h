// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/mod_catalog.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva {

class Config;

/** A target's saved content choices, independent of the catalog on disk. */
struct ContentProfile {
    std::vector<std::string> enabledMods; // lowest priority first
    std::vector<std::string> officialContent; // dependency order
    std::string nativeMod; // empty for the base game
};

/** Reads only the target's own profile keys, never inherited settings. */
Error loadContentProfile(const Config &config, const std::string &target, const std::string &profileId,
                         ContentProfile &out);

/** Updates a target's profile keys in memory; the caller saves Config. */
Error storeContentProfile(Config &config, const std::string &target, const std::string &profileId,
                          const ContentProfile &profile);

/** A recognized official layer supplied by an engine's trusted catalog. */
struct OfficialContent {
    std::string id;
    ContentKind kind = ContentKind::kOfficialPatch;
    std::filesystem::path folder;
    std::string sourceRelease;
    std::string resultRelease;
    std::vector<std::string> required;
    std::vector<std::string> conflicts;
    std::unordered_set<std::string> deletions;
};

/** A resolved snapshot; no game files are opened or changed by resolution. */
struct ContentLaunchPlan {
    std::string effectiveRelease;
    std::vector<OfficialContent> officialContent;
    std::vector<ModInfo> availableNativeMods;
    std::vector<ModInfo> mountedMods; // native selection and overlays in profile order
    std::string nativeMod;
};

/**
 * Resolves official layers first, then community choices. The official
 * catalog must contain only layers verified by the engine/importer.
 * On failure, out is unchanged.
 */
Error resolveContent(const ContentProfile &profile, const std::vector<OfficialContent> &officialCatalog,
                     const std::vector<ModInfo> &modCatalog, std::string_view baseRelease,
                     std::string_view engine, std::string_view game, ContentLaunchPlan &out);

} // namespace reluva
