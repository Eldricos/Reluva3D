// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/dos/files.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::dos {

/**
 * A machine's drives on the host's folders (docs/common/dos/machine.md):
 * DOS's names matched without case, and what the program writes kept
 * apart when `writes` is given.
 */
struct Drives {
    /** Each drive's folder, by its letter in capitals. */
    std::map<char, std::filesystem::path> folders;
    /** Where what the program writes goes; empty, to the drives' own folders. */
    std::filesystem::path writes;

    /** The host's file for a whole DOS path, copied to `writes` first when it's for writing; none off the drives. */
    std::optional<std::filesystem::path> map(const std::string &path, bool forWriting) const;
    /** The folders a DOS folder's listing joins: the drive's, and the one in `writes`. */
    std::vector<std::filesystem::path> listed(const std::string &path) const;
    /** Gives `files` both, for as long as this lives. */
    void serve(Files &files) const;
};

} // namespace reluva::dos
