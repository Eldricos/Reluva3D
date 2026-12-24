// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::image {

/** Whether `data` starts as a PCX picture of a kind decodePcx() reads. */
bool isPcx(const uint8_t *data, size_t size);

/**
 * Decodes a PC Paintbrush picture (docs/common/graphics/pcx.md) of 256
 * colours, or of 24 bits in three planes.
 * @param indices If given, each pixel's palette index for a picture of 256
 *     colours, for a game that treats one as clear; else emptied.
 */
Error decodePcx(const uint8_t *data, size_t size, Image &out, std::vector<uint8_t> *indices = nullptr);

} // namespace reluva::image
