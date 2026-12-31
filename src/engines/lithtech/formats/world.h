// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/lithtech/formats/reader.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::lithtech {

/** What a surface's flags say (docs/engines/lithtech/games/mgm2/formats/dat.md); the others aren't known. */
///@{
constexpr uint32_t kSurfaceSolid = 0x1;
constexpr uint32_t kSurfaceUnseen = 0x4;
constexpr uint32_t kSurfaceClear = 0x8; // drawn see-through
constexpr uint32_t kSurfaceSky = 0x10;  // the sky is seen through it
constexpr uint32_t kSurfaceBright = 0x20;
constexpr uint32_t kSurfaceLightmap = 0x80;
///@}

/** What an object is told: a value with its name. */
struct WorldProperty {
    /** The kinds of value there are, as the file numbers them. */
    enum class Type : uint8_t {
        kText = 0,
        kVector = 1,
        kColour = 2,
        kFloat = 3,
        kYesNo = 5,
        kFlags = 6,
        kRotation = 7
    };
    std::string name;
    Type type = Type::kText;
    std::string text;               // kText's
    std::array<float, 4> numbers{}; // the others': 3 for a vector or colour, 4 for a rotation, else 1
};

/** An object in a world: a light, a model, the cup... */
struct WorldObject {
    std::string type;
    std::vector<WorldProperty> properties;

    /** The property of that name; nullptr if it hasn't got it. */
    const WorldProperty *find(std::string_view name) const;
    /** A text or a vector it's told; empty, or zeros, if it hasn't got it. */
    ///@{
    std::string text(std::string_view name) const;
    Vec3 vector(std::string_view name) const;
    ///@}
    /** A number it's told, or yes (1) or no (0); `missing` if it hasn't got it. */
    float number(std::string_view name, float missing = 0) const;
};

/** How a texture and light are laid over a plane; many polygons can share one. */
struct WorldSurface {
    Vec3 origin{};
    std::array<Vec3, 2> axes{};      // a pixel across the texture, and down it, for each unit along these
    std::array<Vec3, 2> lightAxes{}; // the same for the lightmap, 20 units a pixel
    uint16_t texture = 0;            // in the part's list
    uint32_t plane = 0;
    uint32_t flags = 0;
    std::string effect; // "pan", moving the texture, or empty
    std::string effectValue;
};

/** A flat piece of a part. */
struct WorldPolygon {
    /** A corner, and the light that falls on it. */
    struct Corner {
        uint16_t point = 0;
        Color light;
    };
    uint32_t surface = 0;
    std::vector<Corner> corners;
    /**
     * The same outline with a corner wherever a neighbour has one along its
     * edges, so no cracks show between them.
     */
    std::vector<Corner> joined;
    Vec3 lightOrigin{}; // where its lightmap's first pixel is
    uint8_t lightWidth = 0;
    uint8_t lightHeight = 0;
    std::vector<uint16_t> light; // the lightmap: red in the top 5 bits, green 6, blue 5
};

/** A plane: its normal, and how far along it from the origin. */
struct WorldPlane {
    Vec3 normal{};
    float distance = 0;
};

/** The world itself, or a piece of it that an object of the same name is. */
struct WorldPart {
    std::string name; // empty for the world itself
    uint32_t flags = 0;
    Vec3 low{};
    Vec3 high{};
    std::vector<std::string> textures; // paths in the archive
    std::vector<WorldPlane> planes;
    std::vector<WorldSurface> surfaces;
    std::vector<WorldPolygon> polygons;
    std::vector<Vec3> points;
    size_t nodes = 0; // of the tree that cuts it up
    size_t leaves = 0;
};

/** A hole (.DAT, docs/engines/lithtech/games/mgm2/formats/dat.md). */
struct World {
    std::string info; // the editor's note: the ambient light
    std::vector<WorldObject> objects;
    std::vector<WorldPart> parts; // the world itself first
    Vec3 low{};
    Vec3 high{};
};

/** Reads a world; fails if anything is left over, or points outside its part. */
Error readWorld(const std::vector<uint8_t> &data, World &out);

/** A lightmap's pixel as a colour. */
Color lightColour(uint16_t pixel);

} // namespace reluva::lithtech
