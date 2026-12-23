// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva {

/** A file out of a Setup Factory installer. */
struct SetupFactoryFile {
    std::string path; ///< Where it's installed, from the game's folder, '/' between folders.
    std::vector<uint8_t> data;
};

/**
 * Unpacks every file a Setup Factory 5 installer (docs/common/setup-factory.md)
 * holds for its application's folder, without running it.
 * @param program The installer, whole.
 * @return An error if it isn't one, or if a file doesn't match its CRC.
 */
Error unpackSetupFactory(const std::vector<uint8_t> &program, std::vector<SetupFactoryFile> &out);

} // namespace reluva
