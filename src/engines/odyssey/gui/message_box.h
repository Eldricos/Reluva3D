// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The message box, the `confirm` layout fitted to its message
// (docs/engines/odyssey/games/kotor/systems/tutorials.md).

#include "common/types.h"
#include "engines/odyssey/formats/gui.h"

#include <functional>

namespace reluva::odyssey {

/** Where a message box and its controls go. */
struct MessageBoxPlaces {
    GUIExtent panel;   ///< In the layout's 640 x 480
    GUIExtent message; ///< LB_MESSAGE's, from the panel's top left, as are the rest
    GUIExtent ok;
    GUIExtent cancel;  ///< 0 wide with one button
    GUIExtent icon;    ///< 0 wide with no icon
    int textWidth = 0; ///< The message's lines' width, within LB_MESSAGE
};

/**
 * Fits `confirm` to a message, as the program does (0x61d960): a line
 * taller at a time while the panel is 160 high or less, then 40 wider
 * at a time up to 440, then taller up to 280, until it all fits.
 *
 * @param lines how many lines of `lineHeight` the message takes at a
 *        width, in pixels
 */
Error placeMessageBox(const GUILayout &confirm, bool twoButtons, bool icon, int lineHeight,
                      const std::function<int(int width)> &lines, MessageBoxPlaces &out);

} // namespace reluva::odyssey
