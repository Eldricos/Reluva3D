// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "image/image.h"

#include <cstdint>
#include <vector>

namespace reluva::image {

/** Whether the file starts as a TIFF does. */
bool isTiff(const std::vector<uint8_t> &data);

/**
 * Decodes a TIFF's first picture (docs/common/video/tiff.md): 8-bit red,
 * green and blue, not compressed, in strips. image::decode gives it such files.
 */
Error decodeTiff(const std::vector<uint8_t> &data, Image &out);

} // namespace reluva::image
