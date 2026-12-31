// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/truetype.h"

#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

namespace reluva::ttf {

/**
 * Where one of the fonts Windows comes with may be on this computer, for a
 * game that takes it from Windows: Windows' own file, the same font on
 * macOS or from Linux's core fonts packages, then Liberation's, which is
 * made to the same measurements, so text sets and wraps the same.
 *
 * @param face Arial, Times New Roman or Courier New, in any case; for any
 *        other, none.
 * @return The files to try, in order. They may not exist.
 */
std::vector<std::filesystem::path> systemFontFiles(std::string_view face, bool bold);

/** The first of systemFontFiles(face, bold) that loads; null if none does. */
std::unique_ptr<Font> loadSystemFont(std::string_view face, bool bold);

} // namespace reluva::ttf
