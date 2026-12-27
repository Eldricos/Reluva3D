// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: its programs (render/programs.h), the
// bump program described, its draw calls and their fallback, then a mesh
// and textures made up here drawn through it by the SDL GPU backend, with
// SDL's offscreen video driver (no display), their pixels against the
// lighting worked out here. Without a GPU the drawing says so and passes.

#include "engines/stlegacy/render/programs.h"

#include "backends/platform/sdl3/sdl_system.h"
#include "graphics/gfx3d.h"

#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stlegacy;

namespace {

constexpr int kSize = 32;

void testDescription() {
    const gfx::ProgramDesc d = bumpProgram();
    const Error err = gfx::checkProgram(d);
    if (err)
        std::fprintf(stderr, "render: %s\n", err.message.c_str());
    CHECK(!err);
    CHECK(d.tangents && d.samplers.size() == 3);
}

// The call through the program, and its fallback's fields for a renderer
// without programs: the diffuse texture lit by the same lights.
void testCall() {
    BumpSurface s;
    s.diffuse = 3;
    s.normal = 4;
    s.specular = 5;
    s.lightDirection = {1, 0, 0};
    s.ambient = {0.25f, 0.25f, 0.25f};
    s.light = {0.5f, 0.5f, 0.5f};
    s.highlight = {1, 0, 0};
    s.power = 8;
    BumpVertexUniforms vu;
    BumpFragmentUniforms fu;
    gfx::DrawCall call;
    bumpCall(s, 9, vu, fu, call);
    CHECK(call.program == 9 && call.texture == 3 && call.stages[0].texture == 4 && call.stages[1].texture == 5);
    CHECK(call.stages[0].color == gfx::StageOp::kCurrent); // the built-in drawing combines neither
    CHECK(call.vertexUniforms.data() == reinterpret_cast<const uint8_t *>(&vu) && call.vertexUniforms.size() == 16);
    CHECK(call.fragmentUniforms.data() == reinterpret_cast<const uint8_t *>(&fu) && call.fragmentUniforms.size() == 48);
    CHECK(vu.lightDirection[0] == 1 && fu.ambient[0] == 0.25f && fu.diffuse[1] == 0.5f && fu.specular[0] == 1 &&
          fu.specular[1] == 0 && fu.specular[3] == 8);
    CHECK(call.rgbSource == gfx::ColorSource::kLighting && call.ambientLight == s.ambient &&
          call.directedLight == s.light && call.lightDirection == s.lightDirection);
}

// Pixels to clip space: x right, y down, z as given.
gfx::Mat4 pixels() {
    gfx::Mat4 m{};
    m[0] = 2.0f / kSize;
    m[5] = -2.0f / kSize;
    m[10] = 1;
    m[12] = -1;
    m[13] = 1;
    m[15] = 1;
    return m;
}

// A rectangle in pixels facing the camera (-Z), its u along +X (-X when
// `mirrored`) and v down, its tangents by gfx::computeTangents.
gfx::MeshId surface(gfx::Renderer3D &r, float x0, float x1, bool mirrored) {
    const float xs[4] = {x0, x1, x1, x0};
    const float ys[4] = {0, 0, float(kSize), float(kSize)};
    std::vector<gfx::Vertex> v(4);
    for (size_t i = 0; i < 4; ++i)
        v[i] = {{xs[i], ys[i], 0.5f},
                {(i == 1 || i == 2) != mirrored ? 1.0f : 0.0f, i >= 2 ? 1.0f : 0.0f},
                {0, 0},
                {0, 0, -1},
                {255, 255, 255, 255}};
    const std::vector<uint32_t> idx{0, 1, 2, 0, 2, 3};
    gfx::MeshId id = 0;
    CHECK(!r.createMesh(v, idx, gfx::computeTangents(v, idx), id));
    return id;
}

gfx::TextureId solid(gfx::Renderer3D &r, uint8_t red, uint8_t green, uint8_t blue) {
    const uint8_t px[4] = {red, green, blue, 255};
    gfx::TextureParams p;
    p.mipmaps = false;
    gfx::TextureId id = 0;
    CHECK(!r.createTexture(1, 1, px, p, id));
    return id;
}

bool pixel(const std::vector<uint8_t> &rgba, int x, int y, int r, int g, int b, const char *what) {
    const uint8_t *p = &rgba[(size_t(y) * kSize + size_t(x)) * 4];
    const int d = std::max({std::abs(p[0] - r), std::abs(p[1] - g), std::abs(p[2] - b)});
    if (d <= 3)
        return true;
    std::fprintf(stderr, "render: %s at (%d, %d): got %d %d %d, want %d %d %d\n", what, x, y, p[0], p[1], p[2], r, g,
                 b);
    return false;
}

// Four columns, each lit by its own surface: a normal map leaning along
// the tangent lit from +X, its u running along +X, then mirrored (the
// tangent turned round, so facing away); a flat normal map lit and seen
// straight on, its highlight's colour from the specular map; and the
// same through the fallback.
void testDraw() {
    if (!std::getenv("SDL_VIDEODRIVER"))
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    auto system = std::make_unique<SdlSystem>();
    gfx::Renderer3D *r = nullptr;
    if (Error err = system->init()) {
        std::printf("render: no GPU here (%s); skipped\n", err.message.c_str());
        return;
    }
    if (Error err = system->init3D(kSize, kSize, r)) {
        std::printf("render: no GPU here (%s); skipped\n", err.message.c_str());
        return;
    }
    CHECK(r->hasPrograms());
    gfx::ProgramId program = 0;
    CHECK(!r->createProgram(bumpProgram(), program));
    const gfx::TextureId grey = solid(*r, 200, 200, 200);
    const gfx::TextureId dark = solid(*r, 100, 100, 100);
    const gfx::TextureId leaning = solid(*r, 255, 128, 128); // along the tangent
    const gfx::TextureId flat = solid(*r, 128, 128, 255);
    const gfx::TextureId black = solid(*r, 0, 0, 0);
    const gfx::TextureId tinted = solid(*r, 64, 128, 255);
    const gfx::MeshId cols[4] = {surface(*r, 0, 8, false), surface(*r, 8, 16, true), surface(*r, 16, 24, false),
                                 surface(*r, 24, 32, false)};
    BumpSurface side;
    side.diffuse = grey;
    side.normal = leaning;
    side.specular = black;
    side.lightDirection = {1, 0, 0};
    side.ambient = {0.1f, 0.1f, 0.1f};
    BumpSurface front;
    front.diffuse = dark;
    front.normal = flat;
    front.specular = tinted;
    front.lightDirection = {0, 0, -1};
    front.light = {0.5f, 0.5f, 0.5f};
    BumpVertexUniforms vu[4];
    BumpFragmentUniforms fu[4];
    gfx::DrawCall calls[4];
    for (size_t i = 0; i < 4; ++i) {
        bumpCall(i < 2 ? side : front, i < 3 ? program : 0, vu[i], fu[i], calls[i]);
        calls[i].mesh = cols[i];
        calls[i].indexCount = 6;
        calls[i].state.cull = gfx::Cull::kNone;
    }
    r->captureNextFrame();
    r->beginFrame(pixels(), {0, 0, -1}, Color{16, 16, 16});
    for (size_t i = 0; i < 4; ++i) {
        // Each column seen from straight in front of it, far off.
        r->setView(pixels(), {float(i * 8 + 4), 16, -10000});
        r->draw(calls[i]);
    }
    r->endFrame(nullptr);
    std::vector<uint8_t> got;
    CHECK(r->takeCapture(got) && got.size() == size_t(kSize) * kSize * 4);
    if (got.size() == size_t(kSize) * kSize * 4) {
        // 200 x (0.1 + 1), and 200 x 0.1: the normal leaning along the
        // tangent n = (1, 1/255, 1/255) normalized.
        CHECK(pixel(got, 4, 16, 220, 220, 220, "a normal map lit along its tangent"));
        CHECK(pixel(got, 12, 16, 20, 20, 20, "the same mirrored, facing away"));
        // 100 x 0.5, plus the specular map whole.
        CHECK(pixel(got, 20, 16, 50 + 64, 50 + 128, 255, "a flat normal map's diffuse and highlight"));
        CHECK(pixel(got, 28, 16, 50, 50, 50, "the fallback: lit per vertex, no maps"));
    }
    for (gfx::MeshId m : cols)
        r->destroyMesh(m);
    for (gfx::TextureId t : {grey, dark, leaning, flat, black, tinted})
        r->destroyTexture(t);
    r->destroyProgram(program);
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.render",
                                        {
                                            {"the bump program", [](const auto &) { testDescription(); }},
                                            {"its draw calls", [](const auto &) { testCall(); }},
                                            {"drawn", [](const auto &) { testDraw(); }},
                                        });
