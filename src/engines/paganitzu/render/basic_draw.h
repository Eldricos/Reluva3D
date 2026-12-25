// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/formats/pictures.h"
#include "graphics/draw.h"

#include <string_view>

namespace reluva::paganitzu {

/**
 * Draws what a string tells BASIC's DRAW to, from a point on: moves of so
 * many pixels each way (U D L R, and E F G H between them) or to a place
 * (M), B to move without drawing, N to come back, and C for the colour.
 * What else DRAW knows, the game doesn't use so. The games have each drawing
 * a second time for CGA; this takes EGA's, and draws the same.
 */
void basicDraw(Surface &screen, std::string_view commands, Point at, Display display);

} // namespace reluva::paganitzu
