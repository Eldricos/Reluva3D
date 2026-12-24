// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/starfighter/formats/geometry.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::starfighter {

/** A model's tree of parts (.mdl, text; docs/engines/starfighter/formats/mdl.md). */
struct Model {
    enum class Kind { kGroup, kMesh, kFile, kCamera, kLight };
    /** The mesh for a range of distances from the viewer. */
    struct Detail {
        std::string mesh; ///< a .msh's file name; empty where nothing's drawn
        float nearest = 0;
        float farthest = 0; ///< 0 for no end
    };
    struct Node {
        Kind kind = Kind::kGroup;
        std::string name;
        int parent = -1; ///< an index of `nodes`, before this one's own; -1 for the root
        Placement rest;
        std::vector<Detail> details;     ///< a mesh's
        std::string file;                ///< the .mdl a kFile stands for, in the same packfile
        std::vector<std::string> values; ///< what a camera's or light's line ends with
        /** The artist's notes: `name=value` settings for the object made from it. */
        std::vector<std::string> notes;
    };
    std::vector<Node> nodes; ///< each after its parent
};

/** Fails if a line isn't what should be there. A tree that ends early is taken as it is, as 24 of the game's do. */
Error readModel(std::string_view text, Model &out);

/** How a surface looks (.mtl, text; docs/engines/starfighter/formats/mtl.md). */
struct Material {
    /** A picture on it. */
    struct Layer {
        std::string picture;   ///< a .tga's file name; empty for none
        size_t textureSet = 0; ///< which of the mesh's texture coordinates
        bool clampU = false;   ///< its edge held, not repeated
        bool clampV = false;
        std::string blend;  ///< "fixedblend" but in one file
        float strength = 1; ///< of 1
    };
    uint8_t red = 255;
    uint8_t green = 255;
    uint8_t blue = 255;
    std::vector<Layer> layers; ///< the diffuse ones, in the order they're put on
    bool selfLit = false;
    bool additive = false;
    bool flatShaded = false;
    bool wireFrame = false;
    /** From its notes. */
    ///@{
    bool twoSided = false;
    float scrollU = 0; ///< pictures a second
    float scrollV = 0;
    int columns = 1; ///< of the frames its picture is cut into
    int rows = 1;
    float framesPerSecond = 0;
    ///@}
    std::vector<std::string> notes;
};
/** Fails if it isn't a MATERIAL 1.2 or 1.3 file. Lines it doesn't know are left out. */
Error readMaterial(std::string_view text, Material &out);

} // namespace reluva::starfighter
