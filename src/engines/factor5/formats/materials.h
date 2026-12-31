// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/factor5/formats/picture.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::factor5 {

/** A model's materials and textures, a `_HMT` file (docs/engines/factor5/games/rogue/formats/hmt.md). */
struct MaterialSet {
    /** A material: a face's number for it is its place in the list. */
    struct Material {
        std::string name;
        int texture = -1; // -1 for none
    };
    std::vector<Material> materials;
    std::vector<NamedPicture> textures;
};

/** Reads a `_HMT` file. */
Error parseMaterials(std::span<const uint8_t> data, MaterialSet &out);

/** A material's size, for the tests that build a file. */
constexpr size_t kMaterialSize = 36;

} // namespace reluva::factor5
