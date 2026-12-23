// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

namespace reluva::ttf {

class Font;

/** The typefaces of Windows that Reluva has a stand-in for, letters as wide as the original's. */
enum class StandardFont {
    kArial,        ///< Also what Windows gives for Helvetica.
    kArialBold,    ///< Also what Windows gives for Helvetica, bold.
    kTimesNewRoman ///< Regular.
};

/** Loads the stand-in: Liberation Sans or Serif, built in (third_party/liberation). */
Error loadStandardFont(StandardFont which, Font &out);

} // namespace reluva::ttf
