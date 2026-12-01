// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/config.h"

#include <filesystem>
#include <string>

namespace reluva::maintenance {

/** A target name safe to use as one directory component. */
bool safeTarget(const std::string &name);
/** Compare paths, resolving existing symlinks and redundant components. */
bool sameFolder(const std::filesystem::path &a, const std::filesystem::path &b);
/** Open a directory in the platform's file manager. */
Error openFolder(const std::filesystem::path &path);
/** Export settings and engine-managed saves into a new backup directory. */
Error backupGame(const Config &config, const std::string &target, const std::filesystem::path &saveRoot,
                 const std::filesystem::path &destination);
/** Restore a matching backup, retaining the old save directory and install identity. */
Error restoreGame(Config &config, const std::string &target, const std::filesystem::path &saveRoot,
                  const std::filesystem::path &source);
/** Export the library configuration, without original files or save data. */
Error exportLibrary(const Config &config, const std::filesystem::path &destination);
/** Merge new library entries without overwriting existing targets. */
Error importLibrary(Config &config, const std::filesystem::path &source, size_t &added, size_t &skipped);

} // namespace reluva::maintenance
