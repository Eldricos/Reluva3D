// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::newworlds {

// A .geo model (chunk tag 0x17). See docs/engines/newworlds/formats/geo.md; parts of
// the format are still unknown and are skipped.
struct GeoModel {
    struct Vec3 {
        float x;
        float y;
        float z;
    };
    struct Corner {
        uint32_t vertex; // index into the face's part's vertices
        // texture coordinates, 0..1
        float u;
        float v;
        uint32_t extra[5]; // extra[0]: the corner's normal, in the part's second
                           // normal list; in parts above 0, extra[4] is the part
                           // number except in a face's last corner
    };
    struct Face {
        // header values: the previous face's part, and unknown
        uint32_t groupA = 0;
        uint32_t groupB = 0;
        uint32_t part = 0; // which part the face belongs to
        std::vector<Corner> corners;
    };
    struct Edge {
        // the part's vertices
        uint32_t v0;
        uint32_t v1;
        // the faces on either side (0-based, model-wide)
        uint32_t faceA;
        uint32_t faceB;
    };
    // A separately numbered piece of the model (most models have one).
    struct Part {
        uint32_t node = 0; // which of the .mdl's nodes (parts list) it is: 0-12 in crewman
        std::vector<Vec3> vertices;
        std::vector<std::vector<Vec3>> normalLists;
        std::vector<Edge> edges;
    };

    // A named point (a turret's axis, a gun's muzzle, a docking point); the
    // .mdl names them in order (see docs/engines/newworlds/formats/mdl.md).
    struct Attachment {
        float frame[10]; // its orientation (9 floats, row by row) and a scale (1), as in .arf frames
        Vec3 position;
    };

    // The bounds block: the model's lowest and highest z and its radius (its
    // furthest vertex from the origin).
    float zMin = 0;
    float zMax = 0;
    float radius = 0;
    uint32_t nodeCount = 0;  // the .mdl's part names (first value of the attachment block)
    uint32_t placeCount = 0; // the .mdl's named places (muzzle flashes, bays)
    std::vector<Attachment> attachments;
    std::vector<Face> faces;
    std::vector<Part> parts;
    // A building's deconstructed model's (<stem>_d.geo) construction
    // sections: four lists of face indices, each in the order the
    // construction bee sets those faces in place (docs/engines/newworlds/systems/construction.md#construction).
    // Empty for other models.
    std::vector<std::vector<uint32_t>> sections;
};

Error parseGeo(const std::vector<uint8_t> &data, GeoModel &out);

// A ground tile model's heights along its four sides (0 east, 1 north,
// 2 west, 3 south, after turning it rotation quarter turns anticlockwise),
// at 5 even points from the side's low-coordinate end, interpolated from
// the vertices on the side; a side with no vertices isn't present. Used to
// see where neighbouring tiles meet.
struct TileSides {
    bool present[4] = {};
    float z[4][5] = {};
};
constexpr float kGroundTileSize = 8192; // ground models span -4096..4096 in x and y
TileSides tileSides(const GeoModel &geo, int rotation);

// A deconstructed model's construction cycles per section, as STNW.exe's
// construction bee works them (docs/engines/newworlds/systems/construction.md#construction): each face is
// carried a grid cell at a time, the cells 800 by 1200 in its own plane
// (0x504d90; across along normal x down, then up it), each face costing
// one more besides (recordings of the game: a face takes about as long as
// a cell; where in the exe isn't pinned down, likely the bee's per-tile
// task 0x6036e0), and a section adds two cycles more (the bee's first
// task, and an empty last). 0s for a model without sections.
std::array<int, 4> constructionCycles(const GeoModel &geo);
// Its sections' faces in build order, each with its cycles (its cells, at
// least one, and one more for the face): what constructionCycles sums.
std::array<std::vector<std::pair<uint32_t, int>>, 4> constructionFaces(const GeoModel &geo);
// A face's construction grid: its plane's axes (across, up: a model
// point's place in the plane is its dot product with each) and its
// non-empty cells there, in build order (rows up, each across), as x0, x1,
// y0, y1. No cells for a degenerate face.
struct FaceGrid {
    std::array<double, 3> across{};
    std::array<double, 3> up{};
    std::vector<std::array<double, 4>> cells;
};
FaceGrid faceGrid(const GeoModel &geo, uint32_t face);
// A site face's cell (faceGrid's order): the middle of the face clipped to
// it, in the model's space, and the face's normal; false if the cell
// misses the face.
bool siteCell(const GeoModel &g, uint32_t fi, size_t cell, std::array<float, 3> &at, std::array<float, 3> &normal);
// A site face's normal turned outward: up over a floor or roof, away from
// the model's middle (its vertices' average) against a wall.
std::array<float, 3> siteOutward(const GeoModel &site, const std::array<float, 3> &at, std::array<float, 3> n);
// Where a construction bee ends a section (0-3): its last face's last
// cell, and the outward normal there; false without one.
bool sectionEndCell(const GeoModel &site, size_t section, std::array<float, 3> &at, std::array<float, 3> &normal);

} // namespace reluva::newworlds
