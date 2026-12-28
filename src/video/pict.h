// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <vector>

namespace reluva::pict {

/** Whether the file is a Macintosh picture, version 2: 512 bytes for its program, then the picture. */
bool isPict(const std::vector<uint8_t> &data);

/**
 * What to do with a fourth part to a bitmap's pixels: QuickDraw ignores it,
 * and many programs left nothing of use there, but some use it as alpha.
 */
enum class Alpha { kIgnore, kKeep };

/**
 * Decodes a Macintosh picture's bitmaps (docs/common/video/pict.md):
 * QuickDraw's own, 8, 16 or 32 bits a pixel, and those of QuickTime's
 * codecs. What it draws with lines or text isn't read: the first such
 * order ends the picture, as it fails one with no bitmap before it.
 */
Error decode(const std::vector<uint8_t> &data, image::Image &out, Alpha alpha = Alpha::kIgnore);

} // namespace reluva::pict
