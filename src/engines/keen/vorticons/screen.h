// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 1 to 3's pictures that fill the screen (FINALE, PREVIEW2,
// PREVIEW3). See docs/engines/keen/formats/vorticons-pictures.md.

#include "common/types.h"
#include "engines/keen/picture.h"

#include <cstdint>
#include <span>

namespace reluva::keen::vorticons {

/** Reads one, 320x200, and checks that its file has no more in it. */
Error readScreen(std::span<const uint8_t> file, Picture &out);

} // namespace reluva::keen::vorticons
