// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>

namespace reluva::director {

/** A palette's 256 colours: white is 0 and black 255, Windows' own order from the other end. */
using Palette = std::array<Color, 256>;

/**
 * One of the palettes Director has itself, by the number a bitmap gives
 * (docs/engines/director/formats/palettes.md): -101, "System - Win8 5.0",
 * and -100, "System - Win8 4.0". Null for the others, which no game read so
 * far uses.
 */
const Palette *builtInPalette(int number);

} // namespace reluva::director
