// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hosted games' Direct3D scenes as drawn on the GPU
// (emulation/x86/directx/scene_gpu.h).
//
//   reluva-tests common.unit.scene_gpu

#include "emulation/x86/directx/scene_gpu.h"

#include "tests/support/recording_renderer.h"
#include "tests/support/test.h"

#include <array>
#include <cmath>
#include <cstring>
#include <vector>

using namespace reluva;
using reluva::test::RecordingRenderer;
using namespace reluva::x86;

namespace {

// A scene of the game's 640x480, drawn on a renderer twice the size: its
// viewport and pixels where they'd be at the larger size (Direct3D's pixel
// centres, on whole numbers, at the middle of the GPU's 2x2), depths
// turned round for its greater test, and the 2D enlarged.
void testSceneScaled() {
    using Scene = DirectX::Scene;
    Scene scene;
    scene.width = 640;
    scene.height = 480;
    // x, y, z, 1/w, diffuse, specular, u, v
    // with a specular colour, its alpha the fog's factor
    scene.vertices = {{10, 20, 0.25f, 0.5f, 0xffffffffu, 0x40800000u, 0, 0},
                      {100, 20, 0.25f, 0.5f, 0xffffffffu, 0x40800000u, 1, 0},
                      {10, 60, 0.75f, 0.5f, 0xffffffffu, 0x40800000u, 0, 1}};
    // The display's gamma ramp: each colour's square root (a gamma of 2).
    for (int c = 0; c < 3; ++c)
        for (int i = 0; i < 256; ++i)
            scene.gamma.push_back(uint16_t(std::lround(std::sqrt(i / 255.0) * 65535)));
    Scene::Step depth;
    depth.clearDepth = true;
    depth.viewport[2] = 640, depth.viewport[3] = 480;
    Scene::Step step;
    step.count = 3;
    step.viewport[0] = 8, step.viewport[1] = 4, step.viewport[2] = 600, step.viewport[3] = 400;
    step.zTest = true, step.zWrite = true, step.zFunc = 5;           // greater
    step.alphaTest = true, step.alphaFunc = 7, step.alphaRef = 0.5f; // greater or equal
    step.specular = true;
    step.fog = true, step.fogColor = 0xff0000ffu; // blue, vertex fog
    scene.steps = {depth, step};
    Surface overlay;
    overlay.create(640, 480, PixelFormat::kRGBA32);
    std::memset(overlay.row(0), 0, size_t(overlay.pitch) * 480);
    overlay.row(1)[4 * 1 + 0] = 200; // pixel (1, 1): red, opaque
    overlay.row(1)[4 * 1 + 3] = 255;

    RecordingRenderer r(1280, 960);
    SceneGpu gpu;
    gpu.setRenderer(&r);
    gpu.draw(&scene, overlay);
    CHECK(r.viewports.size() == 2);
    if (r.viewports.size() == 2)
        CHECK((r.viewports[1] == std::array<int, 4>{16, 8, 1200, 800}));
    CHECK(r.draws.size() == 1 && r.vertices.size() >= 3);
    if (r.draws.size() == 1 && r.vertices.size() >= 3) {
        const gfx::DrawCall &d = r.draws[0];
        CHECK(d.screenDepth && d.state.depthTest && d.state.depthLess && !d.state.depthEqual);
        const auto a = r.place(r.vertices[0]);
        const auto b = r.place(r.vertices[1]);
        CHECK(std::abs(a[0] - 21) < 1e-3f && std::abs(a[1] - 41) < 1e-3f);
        CHECK(std::abs(b[0] - 201) < 1e-3f && std::abs(b[1] - 41) < 1e-3f);
        CHECK(r.vertices[0].uv2[1] == 0.75f && r.vertices[2].uv2[1] == 0.25f); // nearer is less
        // Direct3D's alpha test, specular colour and vertex fog as given.
        CHECK(d.state.alphaTest == gfx::AlphaTest::kCompare && d.alphaFunc == gfx::Compare::kGreaterEqual &&
              d.alphaRef == 0.5f);
        CHECK(d.specularFromNormal && std::abs(r.vertices[0].normal[0] - 128 / 255.0f) < 1e-6f &&
              r.vertices[0].normal[1] == 0 && r.vertices[0].normal[2] == 0);
        CHECK(d.vertexFog && d.tableFogColor[2] == 1 && d.tableFogColor[0] == 0 &&
              std::abs(r.vertices[1].uv2[0] - 64 / 255.0f) < 1e-6f);
    }
    CHECK(std::abs(r.gamma - 2) < 0.01f); // the ramp as the nearest power
    CHECK(r.shown.w == 1280 && r.shown.h == 960);
    if (r.shown.w == 1280) {
        CHECK(r.shown.row(2)[4 * 2] == 200 && r.shown.row(3)[4 * 3 + 3] == 255); // (1, 1) is (2, 2) to (3, 3)
        CHECK(r.shown.row(4)[4 * 4 + 3] == 0 && r.shown.row(1)[4 * 1 + 3] == 0);
    }
    gpu.setRenderer(nullptr);
}

// A 640x480 scene in the middle of a wider picture: moved in by the
// margin, and still filling what it fills of its own.
void testSceneBoxed() {
    DirectX::Scene scene;
    scene.width = 640;
    scene.height = 480;
    scene.vertices = {{0, 0, 0.5f, 1, 0xffffffffu, 0, 0, 0},
                      {639, 0, 0.5f, 1, 0xffffffffu, 0, 0, 0},
                      {0, 479, 0.5f, 1, 0xffffffffu, 0, 0, 0}};
    DirectX::Scene::Step step;
    step.count = 3;
    step.viewport[2] = 640, step.viewport[3] = 480;
    scene.steps = {step};
    Surface overlay;
    overlay.create(854, 480, PixelFormat::kRGBA32);
    std::memset(overlay.row(0), 0, size_t(overlay.pitch) * 480);

    RecordingRenderer r(1708, 960);
    SceneGpu gpu;
    gpu.setRenderer(&r);
    gpu.draw(&scene, overlay, 107);
    CHECK(r.viewports.size() == 1 && r.vertices.size() >= 3);
    if (r.viewports.size() == 1 && r.vertices.size() >= 3) {
        CHECK((r.viewports[0] == std::array<int, 4>{214, 0, 1280, 960}));
        CHECK(std::abs(r.place(r.vertices[0])[0] - 215) < 1e-3f);
        CHECK(std::abs(r.place(r.vertices[1])[0] - 1493) < 1e-3f);
    }
    gpu.setRenderer(nullptr);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.scene_gpu",
                                        {
                                            {"scaled", [](const std::filesystem::path &) { testSceneScaled(); }},
                                            {"boxed", [](const std::filesystem::path &) { testSceneBoxed(); }},
                                        });
