// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_stack.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva {

/** Metadata for a discovered community mod, not an official release. */
struct ModInfo {
    std::string id;
    std::string name;
    std::filesystem::path folder;
    std::string version;
    std::string author;
    std::string description;
    ContentKind kind = ContentKind::kCommunityOverlay;
    std::string engine;
    std::string game;
    std::vector<std::string> required;
    std::vector<std::string> conflicts;
    std::vector<std::string> releases; // exact effective release IDs; empty means unrestricted
    bool operator==(const ModInfo &) const = default;
};

/** Discovers immediate folders; invalid folders fail the scan without replacing out. */
Error discoverMods(const std::filesystem::path &root, std::vector<ModInfo> &out);

/** Validates a low-to-high priority list of enabled community IDs for a game. */
Error validateMods(const std::vector<ModInfo> &catalog, const std::vector<std::string> &enabled,
                   std::string_view engine, std::string_view game);

} // namespace reluva
