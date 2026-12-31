// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>

namespace reluva::ttf {

class Font;

/** The typefaces of Windows that Reluva has a stand-in for, letters as wide as the original's. */
enum class StandardFont {
    kArial,         ///< Also what Windows gives for Helvetica.
    kArialBold,     ///< Also what Windows gives for Helvetica, bold.
    kTimesNewRoman, ///< Regular.
    /**
     * Regular: half-width letters half an em wide, the rest a whole one, and
     * every character of code page 932.
     */
    kMsGothic
};

/** The stand-in's TrueType file, built in: there as long as the program runs. */
std::span<const uint8_t> standardFontFile(StandardFont which);
/** Loads the stand-in, built in: Liberation Sans or Serif, or BIZ UDGothic (third_party/). */
Error loadStandardFont(StandardFont which, Font &out);

} // namespace reluva::ttf
