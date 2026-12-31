// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech's unit tests: its data viewer: a hole made ready to draw, and
// every page gone through, in 3D and without it.
//
//   reluva-tests lithtech.unit.viewer

#include "common/headless_system.h"
#include "engines/lithtech/pages/hole_scene.h"
#include "engines/viewer_registry.h"

#include "tests/engines/lithtech/made_up_formats.h"
#include "tests/engines/lithtech/made_up_game.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <set>

using namespace reluva;
using namespace reluva::lithtech;

namespace {

bool near(float a, float b) {
    return std::abs(a - b) < 0.001f;
}

void testScene(const std::filesystem::path &) {
    World world;
    CHECK(!readWorld(test::makeWorld(), world));
    std::vector<std::string> asked;
    const HoleScene scene = makeHole(world, [&](const std::string &path) {
        asked.push_back(path);
        return path == "GROUND.DTX" ? TextureSize{40, 10} : TextureSize{};
    });
    CHECK(asked == std::vector<std::string>({"GROUND.DTX", "NONE.DTX"}));
    // In the order drawn: the sky, the ground, and the cup's part, never shown.
    CHECK(scene.batches.size() == 3 && scene.indices.size() == 18);
    if (scene.batches.size() != 3)
        return;
    CHECK(scene.batches[0].layer == HoleLayer::kSky && !scene.batches[0].lit);
    CHECK(scene.batches[1].layer == HoleLayer::kSolid && scene.batches[1].lit);
    CHECK(scene.batches[2].layer == HoleLayer::kUnseen);
    // The ground's far corner (20, 0, 20): z turned over, the texture once
    // round for its size, and the last pixel of the lightmap.
    const gfx::Vertex &corner = scene.vertices[2];
    CHECK(corner.pos[0] == 20 && corner.pos[2] == -20 && near(corner.uv[0], 0.5f) && near(corner.uv[1], 2));
    const image::Image &light = scene.lightmaps;
    const uint8_t *pixel = light.pixel(int(corner.uv2[0] * float(light.w)), int(corner.uv2[1] * float(light.h)));
    CHECK(pixel[0] == 255 && pixel[1] == 255 && pixel[2] == 255);
    const gfx::Vertex &first = scene.vertices[0];
    pixel = light.pixel(int(first.uv2[0] * float(light.w)), int(first.uv2[1] * float(light.h)));
    CHECK(pixel[0] == 255 && pixel[1] == 0 && pixel[2] == 0);
    // Its triangles face up, counter-clockwise from above.
    const uint32_t *t = &scene.indices[scene.batches[1].firstIndex];
    const float *a = scene.vertices[t[0]].pos;
    const float *b = scene.vertices[t[1]].pos;
    const float *c = scene.vertices[t[2]].pos;
    CHECK((b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]) > 0);
    // From behind the marked tee, towards the cup along z.
    CHECK(near(scene.start[0], 0) && scene.start[1] > 0 && scene.start[2] > 0 && near(scene.startYaw, 0));
    CHECK(scene.skyEye == gfx::Vec3({1, 2, -3}));
    // The model twice its size, its x a quarter turned to the hole's -z.
    CHECK(scene.models.size() == 1 && scene.models[0].model == "TREE.ABC" && scene.models[0].skin == "GROUND.DTX");
    const gfx::Vec3 along = gfx::transformPoint(scene.models[0].place, {1, 0, 0});
    CHECK(near(along[0], 5) && near(along[1], 0) && near(along[2], -5 + 2));
}

// Counts what's made, to see it's all freed, and what's drawn.
class CountingRenderer : public gfx::Renderer3D {
public:
    std::set<uint32_t> textures;
    std::set<uint32_t> meshes;
    int frames = 0;
    int draws = 0;

    Error createTexture(int, int, const uint8_t *, const gfx::TextureParams &, gfx::TextureId &out) override {
        textures.insert(out = ++_last);
        return Error::success();
    }
    void destroyTexture(gfx::TextureId id) override { CHECK(textures.erase(id) == 1); }
    Error createMesh(const std::vector<gfx::Vertex> &, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        meshes.insert(out = ++_last);
        return Error::success();
    }
    Error createIndexedMesh(gfx::MeshId, const std::vector<uint32_t> &, gfx::MeshId &) override {
        return Error::fail("not used");
    }
    Error setMeshIndices(gfx::MeshId, const std::vector<uint32_t> &) override { return Error::fail("not used"); }
    Error setMeshVertices(gfx::MeshId id, const std::vector<gfx::Vertex> &) override {
        CHECK(meshes.count(id) == 1);
        return Error::success();
    }
    void destroyMesh(gfx::MeshId id) override { CHECK(meshes.erase(id) == 1); }
    int width() const override { return 800; }
    int height() const override { return 600; }
    std::string deviceName() const override { return "counting"; }
    void beginFrame(const gfx::Mat4 &, const gfx::Vec3 &, Color) override {}
    void draw(const gfx::DrawCall &call) override {
        CHECK(meshes.count(call.mesh) == 1 && (call.texture == 0 || textures.count(call.texture) == 1));
        ++draws;
    }
    void setView(const gfx::Mat4 &, const gfx::Vec3 &) override {}
    void setDynamicLights(const std::vector<gfx::DynamicLight> &) override {}
    void setViewport(int, int, int, int) override {}
    void setDepthRange(float) override {}
    void clearDepth() override {}
    bool hasStencil() const override { return false; }
    void setStencilMode(StencilMode) override {}
    void setMirrored(bool) override {}
    void setGamma(float) override {}
    void endFrame(const Surface *) override { ++frames; }
    void captureNextFrame() override {}
    bool takeCapture(std::vector<uint8_t> &) override { return false; }

private:
    uint32_t _last = 0;
};

// Presses the keys, one for each time it's asked, then Esc.
class KeysSystem : public HeadlessSystem {
public:
    KeysSystem(std::vector<uint32_t> keys, CountingRenderer *renderer) : _keys(std::move(keys)), _renderer(renderer) {}

    std::vector<std::string> titles; // each once, as it changes
    std::vector<Surface> screens;    // the last of each title

    Error init3D(int, int, gfx::Renderer3D *&out) override {
        out = _renderer;
        return _renderer ? Error::success() : Error::fail("no 3D here");
    }
    void setWindowTitle(const std::string &title) override {
        titles.push_back(title);
        screens.emplace_back();
    }
    void updateScreen(const Surface &screen) override {
        if (!screens.empty())
            screens.back() = screen;
    }
    bool pollEvent(Event &event) override {
        // Every other time nothing, for the page to draw.
        _asked = !_asked;
        if (_asked)
            return false;
        delayMillis(250);
        event = Event{};
        event.type = EventType::kKeyDown;
        event.key = _next < _keys.size() ? _keys[_next++] : key::kEscape;
        return true;
    }

private:
    std::vector<uint32_t> _keys;
    CountingRenderer *_renderer;
    size_t _next = 0;
    bool _asked = false;
};

void makeViewerGame(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir);
    test::writeFile(dir / "MINIGOLF.REZ", test::makeRezOf({{"HOLE", "DAT", test::makeWorld()},
                                                           {"TREE", "ABC", test::makeModel()},
                                                           {"GROUND", "DTX", test::makeTexture(true)},
                                                           {"LETTERS", "PCX", test::makePcx()},
                                                           {"BROKEN", "DTX", test::toBytes("nothing")},
                                                           {"WATER", "SPR", test::makeSprite()},
                                                           {"LETTERS", "PCF", test::makeFont()},
                                                           {"COURSE", "DEF", test::makeCourse()}}));
}

const std::vector<std::string> kTitles = {
    "Holes 1/1: HOLE.DAT",      "Models 1/1: TREE.ABC",     "Pictures 1/3: BROKEN.DTX",
    "Pictures 2/3: GROUND.DTX", "Pictures 2/3: GROUND.DTX", "Pictures 3/3: LETTERS.PCX",
    "Sprites 1/1: WATER.SPR",   "Fonts 1/1: LETTERS.PCF",   "Courses 1/1: COURSE.DEF"};

void testPages(const std::filesystem::path &tmp) {
    makeViewerGame(tmp);
    const MetaViewer *viewer = findViewer("lithtech");
    if (!viewer)
        return test::fail("lithtech has no viewer");
    GameTarget target;
    target.gameId = "mgm2";
    target.path = tmp;
    CountingRenderer renderer;
    KeysSystem in3D({'h', 'l', 't', 'w', 'r', key::kTab, ']', 'p', '-', 't', key::kTab, key::kRight, 's', key::kRight,
                     key::kTab, 'p', key::kTab, key::kTab},
                    &renderer);
    CHECK(!viewer->create(in3D, target)->run());
    CHECK(in3D.titles == kTitles);
    CHECK(renderer.frames > 10 && renderer.draws > renderer.frames);
    CHECK(renderer.textures.empty() && renderer.meshes.empty());
    // The font's page: its letters are there, A's first pixel (200, 0, 0).
    if (in3D.titles == kTitles) {
        const Surface &letters = in3D.screens[7];
        bool found = false;
        for (int x = 0; x < letters.w && !found; ++x)
            for (int y = 0; y < letters.h; ++y)
                found = found || (letters.row(y)[x * 4] == 200 && letters.row(y)[x * 4 + 1] == 0);
        CHECK(found);
    }
    // Without 3D those two pages say so, and the others are the same.
    KeysSystem flat({key::kTab, key::kTab, key::kRight, 's', key::kRight, key::kTab, key::kTab, key::kTab}, nullptr);
    CHECK(!viewer->create(flat, target)->run());
    CHECK(flat.titles == std::vector<std::string>(kTitles.begin() + 2, kTitles.end()));

    target.path = tmp / "nothing";
    CHECK(viewer->create(flat, target)->run());
}

} // namespace

static const reluva::test::Suite kSuite("lithtech.unit.viewer", {
                                                                    {"scene", testScene},
                                                                    {"pages", testPages},
                                                                });
