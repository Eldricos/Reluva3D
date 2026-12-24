// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/directx/directx.h"
#include "graphics/gfx3d.h"

#include <cstdint>
#include <map>
#include <memory>
#include <tuple>
#include <vector>

namespace reluva::x86 {

/**
 * Draws a program's Direct3D scenes with the GPU renderer: the triangles
 * its device was given (DirectX::Scene, kept with SceneCapture::kInstead),
 * already on the screen, depth tested as the device would, with the 2D the
 * program drew over them on top.
 */
class SceneGpu {
public:
    /**
     * The renderer to draw with; null when it's gone (its textures and
     * mesh with it).
     */
    void setRenderer(gfx::Renderer3D *renderer);
    /**
     * For a program that draws its text and gauges as triangles too: whole
     * numbers are the pixels' corners rather than, as Direct3D has them,
     * their centres. What's drawn to the pixel then keeps its edges on the
     * picture's pixels at any size, and with multisampling; the rest is
     * half a pixel of the program's up and to the left.
     */
    void useCorners() { _toPixels = 0; }
    /**
     * Draws `scene` (none: the overlay alone) and shows it, with `overlay`
     * (RGBA32, the game's picture's size) over it, blended by its alpha.
     * The game's picture fills the renderer's frame, whatever its size:
     * the 3D drawn at the renderer's, the overlay's pixels enlarged.
     */
    void draw(const DirectX::Scene *scene, const Surface &overlay);
    /** The next frame drawn, kept for capture() (RGBA, the renderer's size, without the overlay). */
    void captureNext() {
        if (_renderer)
            _renderer->captureNextFrame();
    }
    /** The frame captureNext() kept; false without a renderer, or if none was kept since the last call. */
    bool capture(std::vector<uint8_t> &rgba) { return _renderer && _renderer->takeCapture(rgba); }

private:
    // A texture as a draw samples it: keyed texels with alpha 0, the
    // texture's own alpha or none, wrapping or clamped, filtered or not.
    struct Variant {
        bool keyed;
        bool alpha;
        bool wrap;
        bool linear;
        bool operator<(const Variant &o) const {
            return std::tie(keyed, alpha, wrap, linear) < std::tie(o.keyed, o.alpha, o.wrap, o.linear);
        }
    };
    struct Made {
        std::weak_ptr<const DirectX::Scene::Texture> source; // gone: the id is stale
        gfx::TextureId id;
        uint64_t used; // the frame it was last drawn in
    };
    gfx::TextureId texture(const std::shared_ptr<const DirectX::Scene::Texture> &t, const Variant &v);
    bool upload(const DirectX::Scene &scene);

    gfx::Renderer3D *_renderer = nullptr;
    // From the program's pixels to the GPU's, whose centres are halfway
    // between whole numbers.
    float _toPixels = 0.5f;
    gfx::MeshId _mesh = 0;
    size_t _indexCapacity = 0; // indices 0, 1, 2... set this far
    std::vector<gfx::Vertex> _vertices;
    Surface _scaledOverlay; // the overlay at the renderer's size
    std::map<std::pair<const void *, Variant>, Made> _textures;
    uint64_t _frame = 0;
};

} // namespace reluva::x86
