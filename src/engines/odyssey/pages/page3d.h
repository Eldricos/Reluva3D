// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the data viewer's 3D pages share: the renderer, a box of text over
// the picture, and a camera that turns about a point or flies.

#include "engines/odyssey/render/scene.h"
#include "engines/odyssey/pages/viewers.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::odyssey {

/** A page drawn in 3D, with lines of text over it. */
class Page3D : public Page {
public:
    explicit Page3D(ViewerContext &ctx) : Page(ctx) {}
    /** Sets up the renderer, or says on the 2D screen why it can't. */
    void activate() override;
    void deactivate() override;

protected:
    /** Called once the renderer is set up, and each time the page is shown. */
    virtual void shown() = 0;
    /** Lines of text in a box at the top left; an error's in red. */
    void overlay(const std::vector<std::string> &lines, const std::string &error);
    /** Whether 3D rendering is set up. */
    bool ready() const { return _renderer != nullptr; }

    /** The picture's size, in pixels. */
    ///@{
    static constexpr int kFrameW = 960;
    static constexpr int kFrameH = 600;
    ///@}

    gfx::Renderer3D *_renderer = nullptr;
    std::unique_ptr<TextureCache> _textures;
    Surface _overlay;
};

/**
 * A camera turning about a centre: dragged to turn, the wheel or +/- to
 * come nearer or go further.
 */
struct Orbit {
    gfx::Vec3 centre{};
    float yaw = 0.8f;
    float pitch = 0.4f;
    float distance = 1;
    bool dragging = false;
    int lastX = 0;
    int lastY = 0;

    /** Frames a box: looks at its middle from far enough to see it whole. */
    void frame(const std::array<gfx::Vec3, 2> &box);
    /** Takes the mouse's and the zoom keys' events; whether it took this one. */
    bool handle(const Event &ev);
    /** Where it is, and the view and projection from there. */
    gfx::Mat4 viewProj(gfx::Vec3 &eye, float aspect) const;
};

} // namespace reluva::odyssey
