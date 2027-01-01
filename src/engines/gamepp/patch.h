// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/ms_cabinet.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::gamepp {

/**
 * The files of LucasArts' update to 1.1 (FocomUpdate1_1.exe), by where they
 * go in the game's folder
 * (docs/engines/gamepp/formats/update.md).
 * @param language "en", "de", "es", "fr" or "it", for the texts; English for any other.
 * @return An error if `file` isn't the update, or is damaged.
 */
Error readUpdate(const std::filesystem::path &file, const std::string &language, std::vector<CabinetFile> &out);

} // namespace reluva::gamepp
