// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/render/assets.h"
#include "graphics/gfx3d.h"

#include <array>
#include <vector>

namespace reluva::zero {

/** How a sprite's picture goes over what's behind it. */
enum class SpriteBlend : uint8_t { kNormal, kAdditive };

/** A flat piece with a picture, with no light of its own scene's on it. */
struct Sprite {
    gfx::TextureId texture = 0; ///< 0: white.
    SpriteBlend blend = SpriteBlend::kNormal;
    /** Two at one end, then two at the other. */
    std::array<gfx::Vec3, 4> corners{};
    std::array<std::array<float, 2>, 4> uv{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};
    std::array<std::array<float, 4>, 2> colors{{{1, 1, 1, 1}, {1, 1, 1, 1}}}; ///< RGBA, at each end.

    /** One colour all over. */
    void setColor(const std::array<float, 4> &color) { colors = {color, color}; }
    /** Makes it a square, or with `along` another oblong, with these half sides about its middle. */
    void setCorners(const gfx::Vec3 &middle, const gfx::Vec3 &across, const gfx::Vec3 &along);
    /** Makes it a line that faces the eye. */
    void setLine(const gfx::Vec3 &from, const gfx::Vec3 &to, float width, const gfx::Vec3 &eye);
    /** One of its four, to draw. */
    gfx::Vertex corner(size_t i) const;
};

/** Sprites gathered for a view, then drawn: the furthest first, and those that only add light last. */
class SpriteBatch {
public:
    /** The renderer must outlive it. */
    explicit SpriteBatch(gfx::Renderer3D &renderer) : _renderer(renderer) {}
    ~SpriteBatch();
    SpriteBatch(const SpriteBatch &) = delete;
    SpriteBatch &operator=(const SpriteBatch &) = delete;

    void add(const Sprite &sprite) { _sprites.push_back(sprite); }
    /** Draws them in the frame begun, with the fog and distances of `light`, and forgets them. */
    Error draw(const gfx::Vec3 &eye, const Light &light);

private:
    Error meshAt(size_t index, gfx::MeshId &out);

    gfx::Renderer3D &_renderer;
    std::vector<Sprite> _sprites;
    std::vector<gfx::MeshId> _meshes; // each for so many sprites a frame
};

} // namespace reluva::zero
