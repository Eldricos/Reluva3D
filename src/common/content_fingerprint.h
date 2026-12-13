// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_profile.h"
#include "common/content_session.h"
#include "common/content_stack.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** One thing a fingerprint covers, for telling the player what it is. */
struct ContentFingerprintPart {
    std::string role;   ///< "official", "mod", "choices" or "code"
    std::string label;  ///< the layer's or mod's name, for messages only
    std::string digest; ///< SHA-256 of what it is, lowercase hex
    bool operator==(const ContentFingerprintPart &) const = default;
};

/**
 * What a game plays, as one digest two machines can compare before a
 * network game: the same digest means the same official layers, mods in
 * the same order, the same per-resource choices and the same approved
 * code. Nothing local goes in: no paths, local mod IDs or profile names.
 * The game's own install counts only through the engine and game; its
 * release is the engine's to check (a pure server's checksums).
 */
struct ContentFingerprint {
    std::string digest; ///< over every part, in order; lowercase hex
    std::vector<ContentFingerprintPart> parts;
    bool operator==(const ContentFingerprint &) const = default;
};

/** A folder of a mod played without a profile: a native mod the game picked itself. */
struct ContentFingerprintFolder {
    std::string label;
    ContentKind kind = ContentKind::kNativeMod;
    std::filesystem::path folder;
};

/**
 * How much reading a fingerprint may do: each file read in pieces of
 * perRead bytes, and every mod's files together at most total.
 */
inline constexpr ContentReadBudget kContentFingerprintBudget{1024 * 1024, 16ull * 1024 * 1024 * 1024};

/**
 * The fingerprint of what `session` plays: its official layers (by their
 * stored manifest, which seals every file's digest), its mounted mods in
 * order (every file's bytes, without the Reluva manifest), its
 * per-resource choices and its approved code. Out is unchanged on failure.
 */
Error fingerprintContentSession(const ContentSession &session, ContentFingerprint &out,
                                ContentReadBudget budget = kContentFingerprintBudget);

/**
 * The same for a game played without a profile: `official` as
 * ContentManager::vanillaLaunch gives them and the `mods` the game
 * mounted itself, lowest first. A profile enabling the same mods and
 * layers gets the same fingerprint.
 */
Error fingerprintGameContent(std::string_view engine, std::string_view game,
                             const std::vector<OfficialContent> &official,
                             const std::vector<ContentFingerprintFolder> &mods, ContentFingerprint &out,
                             ContentReadBudget budget = kContentFingerprintBudget);

} // namespace reluva
