// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/lithtech/formats/model.h"
#include "engines/lithtech/formats/world.h"
#include "graphics/gfx3d.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// What the data viewer draws of worlds and models, made from the files
// (docs/engines/lithtech/games/mgm2/formats/dat.md) without a renderer, so
// the tests can look at it. The game's z points the other way from the
// renderer's: every z here is the file's, negated.

namespace reluva::lithtech {

/** A texture's size in pixels, for a path in the archive; 0 by 0 if it has no such file. */
struct TextureSize {
    int w = 0;
    int h = 0;
};
using SizeOfTexture = std::function<TextureSize(const std::string &path)>;

/** The layers of a hole, in the order they're drawn. */
enum class HoleLayer : uint8_t {
    kSky,      // round the camera, behind everything
    kSkyClear, // see-through, over the rest of the sky
    kSolid,    // the world and what stands in it
    kClear,    // see-through, over the rest
    kUnseen,   // what the game never shows: places the ball is checked against, and invisible walls
};

/** Triangles of one texture. */
struct HoleBatch {
    HoleLayer layer = HoleLayer::kSolid;
    std::string texture;
    bool lit = false; // darkened by the lightmaps
    uint32_t firstIndex = 0;
    uint32_t indexCount = 0;
};

/** A model standing in the hole. */
struct HoleModel {
    std::string model; // paths in the archive
    std::string skin;
    gfx::Mat4 place = gfx::identity();
};

/** A hole made ready to draw. */
struct HoleScene {
    std::vector<gfx::Vertex> vertices; // uv2: the lightmaps'
    std::vector<uint32_t> indices;
    std::vector<HoleBatch> batches; // by layer
    image::Image lightmaps;         // every polygon's, in one picture
    std::vector<HoleModel> models;
    gfx::Vec3 skyEye{}; // where the sky is seen from
    // Behind the tee and above it, facing the cup: turned about y, and up.
    gfx::Vec3 start{};
    float startYaw = 0;
    float startPitch = 0;
};

/** Makes a world ready to draw. */
HoleScene makeHole(const World &world, const SizeOfTexture &sizeOf);

/** A posed model's triangles, three vertices each. */
std::vector<gfx::Vertex> modelVertices(const Model &model, const std::vector<PosedVertex> &posed);

/** A path as an archive has it: "textures\putt\flag.dtx" as "TEXTURES/PUTT/FLAG.DTX". */
std::string archivePath(const std::string &path);

} // namespace reluva::lithtech
