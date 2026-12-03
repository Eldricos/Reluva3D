// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_profile.h"

namespace reluva {

/**
 * Builds a stack for loose-file games. The caller supplies the base archive;
 * only selected layers are opened. A failed mount leaves out unchanged.
 * Engine-specific archive handling must use a separate adapter.
 */
Error mountLooseContent(const ContentLaunchPlan &plan, std::unique_ptr<Archive> base, ContentStack &out);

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
Error contentPaths(const std::filesystem::path &dataRoot, std::string_view target,
                   std::string_view profile, std::string_view cacheKey, ContentPaths &out);

} // namespace reluva
