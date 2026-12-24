// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::stacademy {

/** How a picture is laid on a surface. */
struct ModelTexture {
    enum class Mapping { kPlanar, kCylindrical, kSpherical, kOther };
    Mapping mapping = Mapping::kPlanar;
    std::string picture;         ///< The file's name on the artist's disk, folders and all.
    uint16_t flags = 0;          ///< TFLG: 1, 2 or 4 for the axis X, Y or Z.
    std::array<float, 3> size{}; ///< What one copy of it covers.
    std::array<float, 3> centre{};
    int axis() const { return flags & 1 ? 0 : flags & 2 ? 1 : 2; }
};

/** What some of a model's polygons are made of. */
struct ModelSurface {
    std::string name;
    Color color;
    uint16_t flags = 0;      ///< FLAG: 4 for smooth, 0x100 for both sides.
    float diffuse = 1.0f;    ///< How much light it gives back, 0 to 1.
    float luminosity = 0.0f; ///< How much it gives of its own.
    float transparency = 0.0f;
    bool hasTexture = false;
    ModelTexture texture; ///< Its colour's.
};

/** A polygon: some of the model's corners, clockwise from its front. */
struct ModelPolygon {
    uint32_t first = 0; ///< In Model::corners.
    uint32_t count = 0;
    uint16_t surface = 0;
};

/** A LightWave model (`.LWO`, `.LWB`; docs/engines/stacademy/formats/lwo.md). X is right, Y up, Z away. */
struct Model {
    std::vector<std::array<float, 3>> points;
    std::vector<uint16_t> corners; ///< In points.
    std::vector<ModelPolygon> polygons;
    std::vector<ModelSurface> surfaces;
};

/** Reads a model. */
Error readModel(const uint8_t *data, size_t size, Model &out);

/** Where a texture's picture falls on a point: 0 to 1 across and down one copy of it. */
std::array<float, 2> textureCoordinates(const ModelTexture &texture, const std::array<float, 3> &point);

} // namespace reluva::stacademy
