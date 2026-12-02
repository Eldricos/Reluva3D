// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "image/image.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva {
// Ordered relative paths, specific to a detected game. No original assets are shipped.
std::vector<std::string> gameIconCandidates(const std::string &engine, const std::string &game);
bool decodeGameIcon(const std::filesystem::path &file, image::Image &out);
bool discoverGameIcon(const std::filesystem::path &folder, const std::vector<std::string> &candidates,
                      image::Image &out);
bool saveGameIcon(const std::filesystem::path &file, const image::Image &icon);
} // namespace reluva
