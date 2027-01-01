// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the scripts show: text, flat objects, stages, and their painting.
//
//   reluva-tests gamepp.unit.scene

#include "engines/gamepp/game_files.h"
#include "engines/gamepp/scene/draw.h"
#include "engines/gamepp/scene/paint.h"
#include "engines/gamepp/scene/scene.h"

#include "tests/engines/gamepp/install.h"
#include "tests/engines/gamepp/made_up_data.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::gamepp;

namespace {

// 32 high, "A" 6 wide at 0 and "B" 5 wide at 8, and a space of 4.
GameFont plainFont() {
    GameFont font;
    font.height = 32;
    for (GameFont::Character &c : font.characters)
        c = {-1, 4, 0, 0};
    font.characters['A' - GameFont::kFirst] = {0, 6, 0, 0};
    font.characters['B' - GameFont::kFirst] = {0, 5, 8, 0};
    return font;
}

void testText(const std::filesystem::path &) {
    const GameFont font = plainFont();
    const std::vector<TextQuad> line = layText(font, "A B\x7f", 10, 20, {});
    // The gap between characters is a share of the height; the ones without a picture take room.
    CHECK(line.size() == 2 && line[0].on == (std::array<float, 4>{10, 20, 16, 52}));
    CHECK(line[1].from == (std::array<float, 4>{8, 0, 13, 32}));
    const float gap = (line[1].on[0] - 10 - 6 - 4) / 2;
    CHECK(gap > 0 && gap < 4);
    CHECK(sizeOfText(font, "A B", 1, 1) == (std::array<int32_t, 2>{int32_t(15 + 2 * gap), 32}));
    CHECK(sizeOfText(font, "", 1, 1)[0] == 0);

    TextLayout wrapped;
    wrapped.wrapWidth = 30;
    const std::vector<TextQuad> lines = layText(font, "AAA BBB\nA", 0, 0, wrapped);
    CHECK(lines.size() == 7 && lines[2].on[1] == 0 && lines[3].on[0] == 0 && lines[3].on[1] == 34 &&
          lines[6].on[0] == 0 && lines[6].on[1] == 68);
    CHECK(heightOfText(font, "AAA BBB\nA", wrapped) == 3 * 34 && heightOfText(font, "AAA BBB\nA", {}) == 34);
    // A word too long by itself is broken, and loses a letter there.
    wrapped.wrapWidth = 17;
    CHECK(layText(font, "AAAAA", 0, 0, wrapped).size() == 4);

    TextLayout clipped;
    clipped.clip = TextRect{3, 8, 100, 100};
    const std::vector<TextQuad> cut = layText(font, "A", 0, 0, clipped);
    CHECK(cut.size() == 1 && cut[0].on == (std::array<float, 4>{3, 8, 6, 32}) && cut[0].from == cut[0].on);
    clipped.clip = TextRect{7, 8, 100, 100};
    CHECK(layText(font, "A", 0, 0, clipped).empty());
}

using Group = Scene::Group;

// A square about the middle, on a flat object of its own.
uint32_t addSquare(Scene &scene, int32_t stage, float depth, float half, const SceneColour &colour) {
    const uint32_t flat = scene.addFlat(depth);
    Group g;
    g.shown = true;
    g.colour = colour;
    g.corners = {{-half, -half}, {half, -half}, {-half, half}, {half, half}};
    scene.addGroup(flat, g);
    Scene::Instance i;
    i.shown = true;
    i.stage = stage;
    i.flat = flat;
    return scene.addInstance(i);
}

void testStages(const std::filesystem::path &) {
    const GameFiles files;
    Scene scene(files);
    for (const int32_t s : {3, 5}) {
        Scene::Stage &stage = scene.stage(s);
        stage.active = true;
        stage.flat = true;
        stage.width = 200;
        stage.order = -s;
    }
    const uint32_t near = addSquare(scene, 3, 10, 50, {1, 0, 0, 1});
    addSquare(scene, 3, 20, 25, {0, 0, 1, 1});
    const uint32_t other = addSquare(scene, 5, 10, 90, {0, 1, 0, 1});
    std::vector<SceneView> views = scene.views();
    // The lowest order first, and in a stage the furthest.
    CHECK(views.size() == 2 && views[0].batches.size() == 1 && views[1].batches.size() == 2);
    CHECK(views[0].batches[0].vertices[0].colour[1] == 1 && views[1].batches[0].vertices.size() == 6);

    Surface screen;
    screen.create(64, 48, PixelFormat::kRGBA32);
    TextureStore textures(files);
    paint(screen, views, textures);
    const auto at = [&](int x, int y) {
        const uint8_t *p = &screen.pixels[size_t(y * 64 + x) * 4];
        return p[0] / 255 * 100 + p[1] / 255 * 10 + p[2] / 255;
    };
    CHECK(at(20, 24) == 100 && at(5, 24) == 10 && at(0, 24) == 0);

    scene.instance(near)->shown = false;
    scene.keepOnly({.instances = {near, other}});
    views = scene.views();
    CHECK(views[0].batches.size() == 1 && views[1].batches.empty());
    CHECK(scene.instance(0) == nullptr && scene.group(99, 0) == nullptr && scene.group(1, -1) == nullptr);
    // One stage can have another's camera and lens.
    scene.stage(5).extends = 3;
    scene.stage(3).width = 77;
    CHECK(scene.views()[0].width == 77);
}

// A square of three dimensions, drawn by a script.
void testFar(const std::filesystem::path &) {
    const GameFiles files;
    Scene scene(files);
    Scene::Stage &stage = scene.stage(1);
    stage.active = true;
    stage.farZ = 10;
    stage.fog = 0.5f;
    stage.fogColour = {0, 0, 1};
    SceneBatch batch;
    for (const Model::Vec3 &place : {Model::Vec3{0, 0, 5}, {0, 4, 7.5f}, {0, 0, 15}})
        batch.vertices.push_back({.place = place, .uv = {place[2], 0}});
    stage.drawn = {batch};
    const std::vector<SceneView> views = scene.views();
    CHECK(views[0].fog[2] == 1 && views[0].batches.size() == 1);
    // The corner past the furthest depth is cut off, which leaves four.
    const std::vector<SceneVertex> &cut = views[0].batches[0].vertices;
    CHECK(cut.size() == 6 && cut[0].clear == 1);
    for (const SceneVertex &v : cut)
        CHECK(v.place[2] <= 10 && std::fabs(v.uv[0] - v.place[2]) < 1e-4f);
    // By how far it is, which is more than its depth, and then along the edge to the last, all fog.
    CHECK(std::fabs(cut[1].clear - 0.3f) < 1e-4f && std::fabs(cut[2].clear - 0.2f) < 1e-4f);
    CHECK(std::fabs(cut[5].clear - 0.5f) < 1e-4f);
    stage.farZ = 4;
    CHECK(scene.views()[0].batches.empty());
}

bool near(float a, float b) {
    return std::fabs(a - b) < 1e-4f;
}

void testSprites(const std::filesystem::path &) {
    // A camera at 10 along that looks back the other way.
    Placed camera;
    camera.rows = {{{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}}};
    camera.place = {0, 0, 10};
    const SceneVertex middle{.clear = 0.5f};
    std::vector<SceneVertex> of;
    addSprite(of, middle, camera, {.width = 2, .height = 1, .part = {0.25f, 0, 0.5f, 1}});
    CHECK(of.size() == 6);
    const SceneVertex &topLeft = of[0]; // as the camera sees it
    CHECK(near(topLeft.place[0], 1.8f) && near(topLeft.place[1], 0.9f) && near(topLeft.place[2], 1));
    CHECK(topLeft.uv[0] == 0.25f && topLeft.uv[1] == 0 && topLeft.clear == 0.5f);
    const SceneVertex &bottomRight = of[5];
    CHECK(near(bottomRight.place[0], -1.8f) && near(bottomRight.place[1], -0.9f) && near(bottomRight.place[2], 1));
    CHECK(bottomRight.uv[0] == 0.5f && bottomRight.uv[1] == 1);
}

void testShapes(const std::filesystem::path &) {
    const GameFiles files;
    Scene scene(files);
    scene.stage(1).active = true;
    Scene::Light all;
    all.stages = {1};
    all.colour = {0.5f, 0.5f, 0.5f, 1};
    scene.addLight(all);
    Scene::Material glass;
    glass.blended = glass.adds = glass.bothSides = true;
    glass.colour = {1, 0, 0, 0.5f};
    Scene::Object o;
    o.materials = {scene.addMaterial(glass)};
    o.parts = {{}};
    ShapeCorners corners;
    corners.places = {{0, 0, 5}, {1, 0, 5}, {1, 1, 5}};
    ShapeLines lines;
    // One that isn't there is passed over, with its triangle.
    lines.triangles = {0, 1, 2, 0, 1, 9};
    lines.sprites = {{.corner = 1, .width = 2, .height = 4}};
    o.corners = {corners};
    o.lines = {lines};
    Scene::Instance i;
    i.shown = true;
    i.stage = 1;
    i.object = scene.addObject(o);
    const uint32_t number = scene.addInstance(i);
    const std::vector<SceneView> views = scene.views();
    CHECK(views.size() == 1);
    size_t vertices = 0;
    float left = 9;
    float right = -9;
    for (const SceneBatch &b : views[0].batches) {
        CHECK(b.adds && b.blended);
        vertices += b.vertices.size();
        for (const SceneVertex &v : b.vertices) {
            left = std::min(left, v.place[0]);
            right = std::max(right, v.place[0]);
        }
    }
    // The sprite is nearer by a third of its width and height, and smaller to match.
    const float side = 2 * (1 - 2 / std::sqrt(26.0f));
    CHECK(vertices == 9 && std::fabs(left - (1 - side)) < 1e-4f && std::fabs(right - (1 + side)) < 1e-4f);
    // Without perspective, which way a triangle faces is the same behind the camera.
    scene.material(1)->bothSides = false;
    const auto facing = [&](float z, bool flat) {
        scene.stage(1).flat = flat;
        for (Model::Vec3 &p : scene.object(i.object)->corners[0].places)
            p[2] = z;
        size_t count = 0;
        const std::vector<SceneView> now = scene.views();
        for (const SceneBatch &b : now[0].batches)
            count += b.vertices.size();
        return count;
    };
    CHECK(facing(5, false) != facing(-5, false));
    CHECK(facing(5, true) == facing(5, false) && facing(-5, true) == facing(5, true));
    // What an instance shows stays while it does.
    scene.keepOnly({.instances = {number}});
    CHECK(!scene.object(i.object)->parts.empty());
    scene.keepOnly({});
    CHECK(scene.object(i.object)->parts.empty() && scene.views()[0].batches.empty());
}

void testLights(const std::filesystem::path &dir) {
    test::MadeUpModel how{2}; // whose parts are all drawn from near
    how.colours = {{{100, 100, 100, 255}, {0, 127, 0, 255}, {0, 0, 0, 255}, {0, 0, 63, 255}}};
    const test::Bytes made = test::makeModel(how);
    test::makeForceCommander(dir);
    const std::vector<uint8_t> main =
        test::makeRpk({{"One/body.3dm", std::string("\7\0\0\0", 4)},
                       {"Subsystems/RE3D/Models/7_body.rto", std::string(made.begin(), made.end())}});
    test::writeMadeUp(dir, {{gamepp::kMainArchive, std::string(main.begin(), main.end())}});
    GameFiles files;
    CHECK(!files.open(dir));
    Scene scene(files);
    scene.stage(1).active = true;
    Scene::Light all;
    all.stages = {1};
    all.colour = {0.5f, 0.5f, 0.5f, 1};
    scene.addLight(all);
    Scene::Light lamp;
    lamp.kind = Scene::LightKind::kOmni;
    lamp.stages = {1};
    lamp.colour = {1, 0, 0, 1};
    const uint32_t number = scene.addLight(lamp);
    Scene::Instance i;
    i.shown = true;
    i.stage = 1;
    i.model = scene.modelOf("One/body.rto");
    i.placed.place = {0, 0, 5};
    i.backwards = true; // the model faces away from the camera
    CHECK(i.model);
    scene.addInstance(i);
    // The corner at 0, 2, 5 faces the lamp straight.
    const auto from = [&](float away, float inner, float outer) {
        Scene::Light &l = *scene.light(number);
        l.place = {0, 2, 5 - away};
        l.inner = inner;
        l.outer = outer;
        SceneColour out{};
        const std::vector<SceneView> views = scene.views();
        for (const SceneBatch &b : views[0].batches)
            for (const SceneVertex &v : b.vertices)
                if (b.texture == "skin.bmp" && v.place == Model::Vec3{0, 2, 5})
                    out = v.colour;
        CHECK(std::fabs(out[1] - 0.5f) < 1e-4f && std::fabs(out[2] - 63 / 127.0f) < 1e-4f);
        return out[0] * 1.27f;
    };
    CHECK(std::fabs(from(500, 0, 1000) - 1 / 5.0f) < 1e-4f);
    // The front end's, by what the original gives Direct3D.
    CHECK(std::fabs(from(500, 5, 1000) - 1 / (1 + 1.5762e-5f * 250000)) < 1e-4f);
    CHECK(std::fabs(from(400, 500, 500) - 1) < 1e-4f && from(600, 500, 500) == 0);
}

// Of two at the same depth the later one is seen, as on a graphics card.
void testSameDepth(const std::filesystem::path &) {
    const GameFiles files;
    Scene scene(files);
    Scene::Stage &stage = scene.stage(1);
    stage.active = true;
    for (const size_t k : {size_t(0), size_t(1)}) {
        SceneBatch b;
        for (const Model::Vec3 &at : {Model::Vec3{-9, -9, 5}, Model::Vec3{0, 9, 5}, Model::Vec3{9, -9, 5}}) {
            SceneVertex v;
            v.place = at;
            v.colour = {0, 0, 0, 1};
            v.colour[k] = 1;
            b.vertices.push_back(v);
        }
        stage.drawn.push_back(b);
    }
    Surface screen;
    screen.create(64, 48, PixelFormat::kRGBA32);
    TextureStore textures(files);
    paint(screen, scene.views(), textures);
    const uint8_t *p = &screen.pixels[size_t(24 * 64 + 32) * 4];
    CHECK(p[0] == 0 && p[1] == 255);
}

// A line is as wide as a pixel of the original, whatever the lens.
void testLines(const std::filesystem::path &) {
    const GameFiles files;
    Scene scene(files);
    Scene::Stage &stage = scene.stage(1);
    stage.active = true;
    Scene::Object o;
    o.materials = {scene.addMaterial({})};
    o.parts = {{}};
    ShapeCorners corners;
    corners.places = {{0, 0, 4}, {0, 1, 4}};
    ShapeLines lines;
    lines.lines = {0, 1};
    o.corners = {corners};
    o.lines = {lines};
    Scene::Instance i;
    i.shown = true;
    i.stage = 1;
    i.object = scene.addObject(o);
    scene.addInstance(i);
    const auto across = [&] {
        const std::vector<SceneView> views = scene.views();
        float most = 0;
        for (const SceneBatch &b : views[0].batches)
            for (const SceneVertex &v : b.vertices)
                most = std::max(most, v.place[0]);
        return 2 * most;
    };
    stage.width = 2;
    CHECK(std::fabs(across() - 4 * 2 / 640.0f) < 1e-6f);
    stage.flat = true;
    CHECK(std::fabs(across() - 2 / 640.0f) < 1e-6f);
}

void testRibbons(const std::filesystem::path &) {
    const GameFiles files;
    Scene scene(files);
    scene.stage(1).active = true;
    Scene::Object o;
    o.materials = {scene.addMaterial({})};
    o.parts = {{}};
    ShapeCorners corners;
    corners.places = {{0, 0, 4}, {0, 3, 4}};
    corners.uvs = {{0, 0}, {1, 0}};
    ShapeLines lines;
    // The last has an end that isn't there.
    lines.ribbons = {
        {.corner = 0, .width = 1}, {.corner = 1, .width = 2, .across = 0.25f}, {.corner = 0}, {.corner = 9}};
    o.corners = {corners};
    o.lines = {lines};
    Scene::Instance i;
    i.shown = true;
    i.stage = 1;
    i.object = scene.addObject(o);
    scene.addInstance(i);
    std::vector<SceneVertex> drawn;
    const std::vector<SceneView> views = scene.views();
    for (const SceneBatch &b : views[0].batches)
        drawn.insert(drawn.end(), b.vertices.begin(), b.vertices.end());
    CHECK(drawn.size() == 6);
    // Each end is as far to a side as it says, less what it's brought nearer by.
    const float low = 1 - 0.66f / 4;
    const float high = 2 * (1 - 2 * 0.66f / 5);
    for (const SceneVertex &v : drawn) {
        const bool top = v.place[1] > 1;
        CHECK(std::fabs(std::fabs(v.place[0]) - (top ? high : low)) < 1e-4f);
        CHECK(std::fabs(v.place[2] - (top ? 4 - 2 * 0.66f : 4 - 0.66f)) < 1e-4f);
        CHECK(std::fabs(v.uv[1]) == (top ? 0.25f : 0.5f) && v.uv[0] == (top ? 1 : 0));
    }
    // What its picture is called can have it added to what's behind.
    CHECK(!views[0].batches[0].adds);
    scene.material(1)->texture = "AD_glow.bmp";
    const std::vector<SceneView> glowing = scene.views();
    CHECK(glowing[0].batches.size() == 1 && glowing[0].batches[0].adds && glowing[0].batches[0].blended);
}

void testBacks(const std::filesystem::path &) {
    const GameFiles files;
    Scene scene(files);
    scene.stage(1).active = true;
    Scene::Material water;
    water.slide = {0.25f, -0.5f};
    Scene::Object o;
    o.materials = {scene.addMaterial(water)};
    o.parts = {{}};
    ShapeCorners corners;
    corners.places = {{0, 0, 4}, {1, 1, 4}, {1, 0, 4}};
    corners.uvs = {{0, 0}, {1, 1}, {1, 0}};
    ShapeLines lines;
    lines.triangles = {0, 1, 2};
    o.corners = {corners};
    o.lines = {lines};
    Scene::Instance i;
    i.shown = true;
    i.stage = 1;
    i.object = scene.addObject(o);
    const uint32_t number = scene.addInstance(i);
    const auto shown = [&] {
        const std::vector<SceneView> views = scene.views();
        return views.empty() || views[0].batches.empty() ? std::vector<SceneVertex>() : views[0].batches[0].vertices;
    };
    const size_t before = shown().size();
    scene.instance(number)->backwards = true;
    CHECK(before + shown().size() == 3);
    scene.instance(number)->backwards = before == 0;
    // Six frames on, its picture has slid one and a half times across.
    scene.setTextureFrame(6);
    CHECK(shown().size() == 3 && shown()[0].uv[0] == 0.5f && shown()[0].uv[1] == 0);
}

void testBounds(const std::filesystem::path &) {
    const GameFiles files;
    Scene scene(files);
    scene.stage(1).active = true;
    // What's on the screen is asked for in a flat stage's units.
    Scene::Stage &flat = scene.stage(2);
    flat.flat = true;
    flat.width = 640;
    Scene::Material paper;
    paper.bothSides = true;
    Scene::Object o;
    o.materials = {scene.addMaterial(paper)};
    o.parts = {{}};
    ShapeCorners corners;
    corners.places = {{0, 0, 4}, {1, 0, 4}, {1, 1, 4}};
    ShapeLines lines;
    lines.triangles = {0, 1, 2};
    o.corners = {corners};
    o.lines = {lines};
    Scene::Instance i;
    i.shown = true;
    i.stage = 1;
    i.object = scene.addObject(o);
    const auto at = [&](const std::array<float, 4> &want) {
        const auto got = scene.boundsOf(i, 2);
        if (!got)
            return false;
        for (size_t k = 0; k < 4; ++k)
            if (std::fabs((*got)[k] - want[k]) > 0.01f)
                return false;
        return true;
    };
    CHECK(at({0, 160, 160, 0}));
    // Only what the screen shows of it: no further than its side, nor what's behind the camera.
    std::vector<Model::Vec3> &places = scene.object(i.object)->corners[0].places;
    places = {{0, 0, 4}, {40, 0, 4}, {40, 1, 4}};
    CHECK(at({0, 8, 320, 0}));
    places = {{0, 0, -4}, {1, 0, -4}, {1, 1, -4}};
    CHECK(!scene.boundsOf(i, 2));
    places = {{0, 0, 4}, {1, 0, 4}, {1, 1, 4}};
    CHECK(!scene.boundsOf(i, 9));
    i.shown = false;
    CHECK(!scene.boundsOf(i, 2));
}

// A renderer that keeps the textures, the vertices and the draws it's given.
class Recorder : public gfx::Renderer3D {
public:
    std::vector<std::vector<uint8_t>> textures;
    std::vector<gfx::Vertex> vertices;
    std::vector<gfx::DrawCall> draws;
    int meshes = 0;
    int cleared = 0;

    Error createTexture(int w, int h, const uint8_t *rgba, const gfx::TextureParams &, gfx::TextureId &out) override {
        textures.emplace_back(rgba, rgba + size_t(w) * size_t(h) * 4);
        out = gfx::TextureId(textures.size());
        return Error::success();
    }
    void destroyTexture(gfx::TextureId) override {}
    Error createMesh(const std::vector<gfx::Vertex> &v, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        vertices = v;
        out = gfx::MeshId(++meshes);
        return Error::success();
    }
    Error createIndexedMesh(gfx::MeshId, const std::vector<uint32_t> &, gfx::MeshId &) override { return {}; }
    Error setMeshIndices(gfx::MeshId, const std::vector<uint32_t> &) override { return {}; }
    Error setMeshVertices(gfx::MeshId, const std::vector<gfx::Vertex> &v) override {
        vertices = v;
        return Error::success();
    }
    void destroyMesh(gfx::MeshId) override {}
    int width() const override { return 640; }
    int height() const override { return 480; }
    std::string deviceName() const override { return "recorder"; }
    void beginFrame(const gfx::Mat4 &, const gfx::Vec3 &, Color) override { draws.clear(); }
    void draw(const gfx::DrawCall &call) override { draws.push_back(call); }
    void setView(const gfx::Mat4 &, const gfx::Vec3 &) override {}
    void setDynamicLights(const std::vector<gfx::DynamicLight> &) override {}
    void setViewport(int, int, int, int) override {}
    void setDepthRange(float) override {}
    void clearDepth() override { ++cleared; }
    bool hasStencil() const override { return false; }
    void setStencilMode(StencilMode) override {}
    void setMirrored(bool) override {}
    void setGamma(float) override {}
    void endFrame(const Surface *) override {}
    void captureNextFrame() override {}
    bool takeCapture(std::vector<uint8_t> &) override { return false; }
};

void testDraw(const std::filesystem::path &dir) {
    const std::vector<uint8_t> main = test::makeRpk({{"Subsystems/RE3D/Textures/half.bmp", [] {
                                                          const test::Bytes b = test::makePicture();
                                                          return std::string(b.begin(), b.end());
                                                      }()}});
    test::makeForceCommander(dir);
    test::writeMadeUp(dir, {{gamepp::kMainArchive, std::string(main.begin(), main.end())}});
    GameFiles files;
    CHECK(!files.open(dir));
    const std::vector<SceneVertex> triangle(3, SceneVertex{{1, 2, 3}, {0, 1}, {0.5f, 2, -1, 1}});
    SceneBatch plain{.texture = "half.bmp", .vertices = triangle};
    SceneBatch keyed{.texture = "half.bmp", .keyed = true, .vertices = triangle};
    SceneBatch bright{.texture = "half.bmp", .blended = true, .brightAsAlpha = true, .vertices = triangle};
    SceneBatch dark{.texture = "half.bmp", .blended = true, .darkAsAlpha = true, .vertices = triangle};
    SceneBatch missing{.texture = "none.bmp", .vertices = triangle};
    SceneView first;
    first.batches = {plain, keyed};
    SceneView second;
    second.flat = true;
    second.batches = {bright, missing, {}, dark};
    Recorder recorder;
    TextureStore textures(files);
    SceneRenderer renderer(recorder, textures);
    CHECK(!renderer.draw({first, second}) && !renderer.draw({first, second}));
    // Each stage has depths of its own; a texture is made once for each way it's read.
    CHECK(recorder.cleared == 4 && recorder.meshes == 1 && recorder.textures.size() == 4);
    CHECK(recorder.draws.size() == 5 && recorder.draws[3].firstIndex == 9 && recorder.draws[3].indexCount == 3);
    CHECK(recorder.draws[0].texture != recorder.draws[1].texture && !recorder.draws[3].texture);
    CHECK(recorder.draws[1].state.alphaTest == gfx::AlphaTest::kGe128 && !recorder.draws[2].state.depthWrite);
    // Magenta, on the right: shown, not shown, and as bright as it gets.
    const size_t right = 15 * 4;
    CHECK(recorder.textures[0][right + 3] == 255 && recorder.textures[1][right + 3] == 0 &&
          recorder.textures[2][right + 1] == 255 && recorder.textures[2][right + 3] == 255);
    CHECK(recorder.textures[3][right] == 0 && recorder.textures[3][right + 3] == 0);
    CHECK(recorder.vertices[0].color[0] == 128 && recorder.vertices[0].color[1] == 255 &&
          recorder.vertices[0].color[2] == 0);
}

void testFiles(const std::filesystem::path &dir) {
    const auto text = [](const test::Bytes &b) { return std::string(b.begin(), b.end()); };
    test::makeForceCommander(dir);
    const std::vector<uint8_t> main =
        test::makeRpk({{"Fonts/plain.fnt", text(test::makeFont())},
                       {"Fonts/broken.fnt", "no font"},
                       {"Subsystems/RE3D/Textures/_0_plain.bmp", text(test::makePicture())}});
    test::writeMadeUp(dir, {{gamepp::kMainArchive, std::string(main.begin(), main.end())}});
    GameFiles files;
    CHECK(!files.open(dir));
    Scene scene(files);
    const uint32_t font = scene.fontOf("One/plain.fnt");
    CHECK(font && scene.fontOf("One/plain.fnt") == font && !scene.fontOf("One/broken.fnt") && !scene.modelOf("None"));
    const uint32_t flat = scene.addFlat(5);
    Group g;
    g.kind = Group::Kind::kText;
    g.shown = true;
    g.font = font;
    g.text = layText(scene.font(font)->characters, "AB", 0, 0, {});
    scene.addGroup(flat, g);
    Scene::Instance i;
    i.shown = true;
    i.flat = flat;
    scene.addInstance(i);
    scene.stage(0).active = true;
    const std::vector<SceneView> views = scene.views();
    CHECK(views.size() == 1 && views[0].batches.size() == 1);
    const SceneBatch &batch = views[0].batches[0];
    CHECK(batch.texture == "_0_plain.bmp" && batch.brightAsAlpha && batch.vertices.size() == 12);
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.scene", {{"text", testText},
                                                              {"stages", testStages},
                                                              {"far", testFar},
                                                              {"sprites", testSprites},
                                                              {"shapes", testShapes},
                                                              {"lights", testLights},
                                                              {"same depth", testSameDepth},
                                                              {"lines", testLines},
                                                              {"ribbons", testRibbons},
                                                              {"backs", testBacks},
                                                              {"bounds", testBounds},
                                                              {"files", testFiles},
                                                              {"draw", testDraw}});
