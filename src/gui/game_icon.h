// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "image/image.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva {
/** Reads the icon in an .exe's resources, an .ico or a PNG; false when it holds none Reluva can use. */
bool decodeGameIcon(const std::filesystem::path &file, image::Image &out);
/** The first of `candidates` found in `folder` (any case) that has an icon, decoded. */
bool discoverGameIcon(const std::filesystem::path &folder, const std::vector<std::string> &candidates,
                      image::Image &out);
/** Writes `icon` as a PNG, whole or not at all; false when it couldn't. */
bool saveGameIcon(const std::filesystem::path &file, const image::Image &icon);
} // namespace reluva
