// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "image/image.h"

#include <cstdint>
#include <vector>

namespace reluva::image {

/** Whether a file starts as a PCX picture of a kind decodePcx() reads. */
bool isPcx(const std::vector<uint8_t> &data);

/**
 * A PCX picture (docs/common/video/pcx.md): run-length encoded, of 8-bit
 * palette indices with the 256 colours at the file's end, or of 24-bit
 * colour in three planes. Opaque.
 * @param indices Where the palette indices go, a byte a pixel; empty for a
 *        24-bit picture.
 */
Error decodePcx(const std::vector<uint8_t> &data, Image &out, std::vector<uint8_t> *indices = nullptr);

} // namespace reluva::image
