// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <vector>

namespace reluva::starfighter {

/** A file as a release has it. */
struct ReleaseFile {
    const char *name; ///< from the install's top, '/' between folders
    uint64_t size;
    const char *md5; ///< of the whole file
};

/** Every file of the English (US) 1.0 release the game itself has, but its speech. */
const std::vector<ReleaseFile> &releaseFiles();

/** How many speech files (Game/Streams/Dialog's .mp3) that release has. */
inline constexpr size_t kSpeechFiles = 3471;

} // namespace reluva::starfighter
