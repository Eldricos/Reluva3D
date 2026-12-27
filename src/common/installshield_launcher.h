// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The files an InstallShield 11 launcher (setup.exe) carries after its
// program, as a patch's one-file download is made. See
// docs/common/installshield-launcher.md.

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** One file the launcher carries. */
struct InstallShieldLauncherFile {
    /** As stored: a bare file name ("Setup.ini"). */
    std::string name;
    /** As stored; 6 in every file seen, which is the one kind read. */
    uint32_t flags = 0;
    /** Where its bytes are in the launcher. */
    uint64_t offset = 0;
    uint32_t size = 0;
};

/** A launcher's files, in the order it lists them. */
struct InstallShieldLauncher {
    std::filesystem::path path;
    std::vector<InstallShieldLauncherFile> files;

    /** The first file named `name`, in any case; -1 if none. */
    long find(std::string_view name) const;
};

/**
 * Reads the list of files after the launcher's program: where its PE
 * sections end, an "InstallShield" header and each file's entry, its
 * bytes after it. Fails on a file that isn't such a launcher, or whose
 * list runs past its end.
 */
Error readInstallShieldLauncher(const std::filesystem::path &exe, InstallShieldLauncher &out);

/** One file's bytes, its obscuring undone; fails on a kind of entry not read, or one cut short. */
Error extractInstallShieldLauncherFile(const InstallShieldLauncher &launcher, size_t index, std::vector<uint8_t> &out);

} // namespace reluva
