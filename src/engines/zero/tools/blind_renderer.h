// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/swbf/shell.h"
#include "graphics/gfx3d.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::zero {

/** Gives out ids and draws nothing, for running the game without a window. */
class BlindRenderer : public gfx::Renderer3D {
public:
    Error createTexture(int, int, const uint8_t *, const gfx::TextureParams &, gfx::TextureId &out) override {
        out = gfx::TextureId(++_last);
        return Error::success();
    }
    Error updateTextures(const std::vector<gfx::TextureRegion> &) override { return Error::success(); }
    void destroyTexture(gfx::TextureId) override {}
    Error createMesh(const std::vector<gfx::Vertex> &, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        out = gfx::MeshId(++_last);
        return Error::success();
    }
    Error createIndexedMesh(gfx::MeshId, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        out = gfx::MeshId(++_last);
        return Error::success();
    }
    Error setMeshVertices(gfx::MeshId, const std::vector<gfx::Vertex> &) override { return Error::success(); }
    Error setMeshIndices(gfx::MeshId, const std::vector<uint32_t> &) override { return Error::success(); }
    void destroyMesh(gfx::MeshId) override {}
    int width() const override { return swbf::kShellWidth; }
    int height() const override { return swbf::kShellHeight; }
    std::string deviceName() const override { return "none"; }
    void beginFrame(const gfx::Mat4 &, const gfx::Vec3 &, Color) override {}
    void draw(const gfx::DrawCall &) override {}
    void setView(const gfx::Mat4 &, const gfx::Vec3 &) override {}
    void setDynamicLights(const std::vector<gfx::DynamicLight> &) override {}
    void setViewport(int, int, int, int) override {}
    void setDepthRange(float) override {}
    void clearDepth() override {}
    bool hasStencil() const override { return false; }
    void setStencilMode(StencilMode) override {}
    void setMirrored(bool) override {}
    void setGamma(float) override {}
    void endFrame(const Surface *) override {}
    void captureNextFrame() override {}
    bool takeCapture(std::vector<uint8_t> &) override { return false; }

private:
    uint32_t _last = 0;
};

} // namespace reluva::zero
