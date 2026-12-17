// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::ttf {

/**
 * Where a font that Windows has, and a game names without shipping it, may
 * be on this computer, to try in order: Windows' own file, the same file
 * on macOS or from Linux's core fonts packages, then Liberation's, made to
 * the same measurements, so text sets and wraps the same. For Arial, Times
 * New Roman and Courier New (any letter case); none for another face.
 */
std::vector<std::filesystem::path> systemFontFiles(const std::string &face, bool bold);

} // namespace reluva::ttf
