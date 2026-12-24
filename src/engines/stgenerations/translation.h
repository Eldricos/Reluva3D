// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>
#include <memory>
#include <vector>

#include "common/translation_files.h"

namespace reluva::stgenerations {

/**
 * Generations' text for a translation pack (docs/common/translation.md):
 * each subtitle by its file, the scans by section and key, the SetText
 * scans of the story by object, the ending texts by line and the credits
 * by record. Its files are named as ResourceManager::memberName names
 * them ("STELLAR.DAT/DESIGN/UNIVERSE.INI").
 */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The game's files as its release has them, the folders `over` laid over
 * them in order, each laid out as a mod's (an archive's members in a
 * folder of its name).
 */
Error releaseFiles(const std::filesystem::path &gameDir, const std::filesystem::path &cd1,
                   const std::filesystem::path &cd2, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out);

} // namespace reluva::stgenerations
