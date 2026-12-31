// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/simfarm/formats/pictures.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::simfarm {

constexpr int kCropStages = 8;

/** A crop, a `.CRP` file (docs/engines/simfarm/formats/crp.md). */
struct Crop {
    std::string name;
    Picture stages;  // in the field as it grows, eight tiles side by side
    Picture closeUp; // 112x64
    Picture icon;    // 32x32
    Picture buttons; // its button's two pictures, side by side
    std::vector<std::string> advice;
    std::vector<std::string> needs; // its temperature, rain, resistances, storage and replanting
};

Error readCrop(std::span<const uint8_t> file, Crop &out);

} // namespace reluva::simfarm
