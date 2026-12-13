// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_storage.h"
#include "common/types.h"

#include <optional>
#include <string>
#include <string_view>

namespace reluva {

/**
 * What the last start of a game with a mod profile left behind (P6.2):
 * kept from the moment the game starts until it ends well, so a start
 * that crashed, hung or ended in an error can be followed by safe mode.
 * It only advises: nothing in it grants or refuses a start.
 */
struct ContentLaunchRecord {
    std::string profileId;
    /** The game returned an error; false when it never returned at all. */
    bool ended = false;
    /** The error it returned, on one line. */
    std::string error;
    bool operator==(const ContentLaunchRecord &) const = default;
};

/** Note that `targetId`'s game is starting with `profileId`, replacing any record. */
Error beginContentLaunch(const ContentStorageRoots &roots, std::string_view targetId, std::string_view profileId);
/**
 * The game started by beginContentLaunch has ended: well (`result` is
 * success), which forgets the start, or with `result`'s error, which is
 * kept. Nothing to do if no start is recorded.
 */
Error endContentLaunch(const ContentStorageRoots &roots, std::string_view targetId, const Error &result);
/** The record for `targetId`, or none; fails on a damaged one (forget it with clearContentLaunch). */
Error readContentLaunch(const ContentStorageRoots &roots, std::string_view targetId,
                        std::optional<ContentLaunchRecord> &out);
/** Forget `targetId`'s record, if there is one. */
Error clearContentLaunch(const ContentStorageRoots &roots, std::string_view targetId);

} // namespace reluva
