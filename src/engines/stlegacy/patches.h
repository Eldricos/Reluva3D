// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The official patches, 1.1 and 1.2: each an InstallShield launcher
// carrying a Windows Installer database, the files in a cabinet in it. See
// docs/engines/stlegacy/systems/game-files.md (Patches).

#include "common/types.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/** A patch's files, taken out of it. */
struct Patch {
    /** The release it makes: "1.1" or "1.2". */
    std::string version;
    struct File {
        /** Under the game's folder, '/' between its parts, as its setup spells it. */
        std::string path;
        std::shared_ptr<const std::vector<uint8_t>> contents;
        /** Its MD5, as the setup's MsiFileHash has it; none for a program or library, which has a version instead. */
        std::optional<std::array<uint8_t, 16>> md5;
    };
    /** As its setup installs them. */
    std::vector<File> files;
};

/**
 * Reads the patch `exe`: its launcher's database, which must be 1.1's or
 * 1.2's by its ProductCode, and every file it installs in the game's
 * folder, each checked against the size and MD5 the database gives.
 */
Error readPatch(const std::filesystem::path &exe, Patch &out);

} // namespace reluva::stlegacy
