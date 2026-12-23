// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/**
 * `text` in lines at most `width` wide in the built-in font at scale 1,
 * broken between words and at its own line breaks. A word too wide for a
 * line has one to itself, and is wider than it.
 */
std::vector<std::string> wrapMessage(std::string_view text, int width);

/**
 * A message in a box, RGBA32, to be shown at its own size over a picture
 * that takes `pictureW` x `pictureH` of the window's pixels: its text is
 * sized to the picture, and it is never wider than the picture.
 */
Surface drawMessageBox(std::string_view title, std::string_view text, int pictureW, int pictureH);

} // namespace reluva
