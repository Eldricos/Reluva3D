// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace reluva::factor5 {

/** A front end's `.BM` picture: a font's letters, or the pointer (docs/engines/factor5/games/rogue/formats/bm.md). */
Error parseBitmap(std::span<const uint8_t> data, image::Image &out);

/** Where a `.BM` file's fields are, for the tests that build one. */
///@{
constexpr size_t kBitmapDepth = 36;
constexpr size_t kBitmapWidth = 128;
constexpr size_t kBitmapPixels = 140;
constexpr size_t kBitmapPalette = 1024;
///@}

} // namespace reluva::factor5
