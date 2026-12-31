// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/gfx3d.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::test {

/** A renderer that keeps what it's given: the vertices, viewports, draws and the overlay shown. */
class RecordingRenderer : public gfx::Renderer3D {
public:
    RecordingRenderer(int w, int h) : _w(w), _h(h) {}
    std::vector<gfx::Vertex> vertices;
    std::vector<std::array<int, 4>> viewports;
    std::vector<gfx::DrawCall> draws;
    Surface shown;
    float gamma = 0;
    int samples = 0;
    Error createTexture(int, int, const uint8_t *, const gfx::TextureParams &, gfx::TextureId &out) override {
        out = gfx::TextureId(++_next);
        return Error::success();
    }
    void destroyTexture(gfx::TextureId) override {}
    Error createMesh(const std::vector<gfx::Vertex> &v, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        vertices = v;
        out = gfx::MeshId(++_next);
        return Error::success();
    }
    Error createIndexedMesh(gfx::MeshId, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        out = gfx::MeshId(++_next);
        return Error::success();
    }
    Error setMeshIndices(gfx::MeshId, const std::vector<uint32_t> &) override { return Error::success(); }
    Error setMeshVertices(gfx::MeshId, const std::vector<gfx::Vertex> &v) override {
        vertices = v;
        return Error::success();
    }
    void destroyMesh(gfx::MeshId) override {}
    int width() const override { return _w; }
    int height() const override { return _h; }
    std::string deviceName() const override { return "recorder"; }
    void beginFrame(const gfx::Mat4 &m, const gfx::Vec3 &, Color) override { _view = m; }
    void draw(const gfx::DrawCall &call) override { draws.push_back(call); }
    void setView(const gfx::Mat4 &m, const gfx::Vec3 &) override { _view = m; }
    void setDynamicLights(const std::vector<gfx::DynamicLight> &) override {}
    void setViewport(int x, int y, int w, int h) override {
        viewports.push_back({x, y, w, h});
        _port = {x, y, w, h};
    }
    void setDepthRange(float) override {}
    void clearDepth() override {}
    bool hasStencil() const override { return false; }
    void setStencilMode(StencilMode) override {}
    void setMirrored(bool) override {}
    int setMultisampling(int n) override { return samples = n; }
    void setGamma(float g) override { gamma = g; }
    void endFrame(const Surface *overlay) override {
        if (overlay)
            shown = *overlay;
    }
    void captureNextFrame() override {}
    bool takeCapture(std::vector<uint8_t> &) override { return false; }
    /** Where a vertex lands in the frame, in pixels, through the view and viewport set last. */
    std::array<float, 2> place(const gfx::Vertex &v) const {
        const gfx::Mat4 &m = _view;
        const float x = m[0] * v.pos[0] + m[4] * v.pos[1] + m[8] * v.pos[2] + m[12];
        const float y = m[1] * v.pos[0] + m[5] * v.pos[1] + m[9] * v.pos[2] + m[13];
        const float w = m[3] * v.pos[0] + m[7] * v.pos[1] + m[11] * v.pos[2] + m[15];
        return {float(_port[0]) + (x / w + 1) / 2 * float(_port[2]),
                float(_port[1]) + (1 - y / w) / 2 * float(_port[3])};
    }

private:
    int _w;
    int _h;
    uint32_t _next = 0;
    gfx::Mat4 _view{};
    std::array<int, 4> _port{};
};

} // namespace reluva::test
