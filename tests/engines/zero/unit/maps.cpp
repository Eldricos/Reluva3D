// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: settings, skies, classes, worlds, ground and what grows, on data made here.

#include "common/maths.h"
#include "engines/zero/formats/config.h"
#include "engines/zero/formats/foliage.h"
#include "engines/zero/formats/sky.h"
#include "engines/zero/formats/terrain.h"
#include "engines/zero/formats/water.h"
#include "engines/zero/formats/worlds.h"
#include "engines/zero/render/map_scene.h"
#include "engines/zero/render/plant_patch.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <bit>
#include <cmath>
#include <initializer_list>
#include <utility>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

Data setting(uint32_t name, std::initializer_list<uint32_t> values, const std::string &words) {
    Data texts;
    if (!words.empty())
        texts = text(words);
    return chunk(tag("DATA"),
                 join({u32s({name}), {uint8_t(values.size())}, u32s(values), u32s({uint32_t(texts.size())}), texts}));
}

Data setting(const char *name, std::initializer_list<uint32_t> values, const std::string &words) {
    return setting(hashName(name), values, words);
}

uint32_t bits(float v) {
    return std::bit_cast<uint32_t>(v);
}

Data within(const Data &settings) {
    return chunk(tag("SCOP"), settings);
}

void testConfig() {
    // A text's place counts from its size, 4 bytes before it.
    const Data inner = join({setting("Geometry", {4}, "dome"), setting("Offset", {std::bit_cast<uint32_t>(2.5f)}, "")});
    const Data sky = join({chunk(tag("NAME"), u32s({77})), setting("DomeInfo", {}, ""), chunk(tag("SCOP"), inner),
                           setting("SunInfo", {}, "")});
    ConfigItem read;
    CHECK(!readConfig(as(tag("sky_"), sky), read));
    CHECK(read.name == 77u);
    CHECK(read.items.size() == size_t(2));
    const ConfigItem *dome = read.find("domeinfo");
    CHECK(dome && dome->find("Geometry") && dome->find("Offset"));
    if (!(dome && dome->find("Geometry") && dome->find("Offset")))
        return;
    CHECK(dome->find("Geometry")->text(0) == std::string("dome"));
    CHECK(dome->find("Offset")->number(0) == 2.5f);
    CHECK(dome->find("Offset")->number(1) == 0.0f);
    CHECK(!read.find("Geometry"));
    // With more values before it, it counts from the end of the first.
    const Data textures = setting("Frames", {12, bits(25), bits(4)}, "mask_");
    CHECK(!readConfig(as(tag("fx__"), textures), read));
    CHECK(read.find("Frames") && read.find("Frames")->text(0) == std::string("mask_"));
    const Data loose = chunk(tag("SCOP"), inner); // within nothing
    CHECK(bool(readConfig(as(tag("sky_"), loose), read)));
}

Data property(const char *name, const std::string &value) {
    return chunk(tag("PROP"), join({u32s({hashName(name)}), text(value)}));
}

void testWorld() {
    const Data place = floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 7, 8, 9});
    const auto instance = [&](const Data &more) {
        return chunk(
            tag("inst"),
            join({chunk(tag("INFO"), join({chunk(tag("TYPE"), text("crate")), chunk(tag("NAME"), text("c1")), more})),
                  property("Team", "2")}));
    };
    const auto region = [&place](const char *shape, const char *name) {
        return chunk(tag("regn"),
                     chunk(tag("INFO"), join({chunk(tag("TYPE"), text(shape)), chunk(tag("NAME"), text(name)),
                                              chunk(tag("XFRM"), place), chunk(tag("SIZE"), floats({3, 4, 12}))})));
    };
    const Data good = join({chunk(tag("NAME"), text("town")), chunk(tag("TNAM"), text("sand")),
                            chunk(tag("SNAM"), text("blue")), instance(chunk(tag("XFRM"), place)),
                            region("Box", "soundspace cave"), region("sphere", "soundstream wind 1.0")});
    World world;
    CHECK(!readWorld(as(tag("wrld"), good), world));
    CHECK(world.terrain == std::string("sand"));
    CHECK(world.sky == std::string("blue"));
    CHECK(world.regions.size() == 2);
    if (world.regions.size() != 2)
        return;
    const WorldRegion &box = world.regions[0];
    CHECK(box.name == "soundspace cave" && box.shape == WorldRegion::Shape::kBox);
    const auto from = [&box](float x, float y, float z) {
        return gfx::Vec3{box.place[12] + x, box.place[13] + y, box.place[14] + z};
    };
    CHECK(box.contains(from(0, 3.9f, 0)) && !box.contains(from(0, 4.1f, 0)));
    const WorldRegion &ball = world.regions[1];
    CHECK(ball.shape == WorldRegion::Shape::kSphere && std::abs(ball.radius() - 13) < 0.001f);
    CHECK(ball.contains(from(12, 0, 0)) && !ball.contains(from(12, 12, 0)));
    CHECK(world.objects.size() == 1);
    if (!(world.objects.size() == 1))
        return;
    CHECK(world.objects[0].type == std::string("crate"));
    CHECK(world.objects[0].place[13] == 8.0f);
    const Data nowhere = instance({});
    CHECK(bool(readWorld(as(tag("wrld"), nowhere), world)));

    ObjectClass type;
    const Data classData = join({chunk(tag("BASE"), text("prop")), chunk(tag("TYPE"), text("crate")),
                                 property("GeometryName", "old.msh"), property("GeometryName", "box.MSH")});
    CHECK(!readClass(as(tag("entc"), classData), type));
    CHECK(type.base == std::string("prop"));
    WorldObject object;
    CHECK(geometryOf(object, type) == std::string("box")); // the last one says
    object.properties.emplace_back(hashName("GeometryName"), "own");
    CHECK(geometryOf(object, type) == std::string("own"));
    CHECK(geometryOf({}, {}).empty());
}

// A patch of one cell, its corners 2 apart and `height` high, with two
// textures or more, the first's weight 255 - 51 and the second's 51.
Data patch(const Data &textures, float height, const Data &strip) {
    Data plain;
    Data packed;
    for (int z = 0; z < 2; ++z)
        for (int x = 0; x < 2; ++x) {
            plain = join({plain, floats({float(x * 2), height, float(z * 2), 0, 1, 0}), {30, 20, 10, 51}});
            packed = join({packed, Data(8), {0, 0, 0, 51}, {30, 20, 10, 204}});
        }
    return chunk(tag("PTCH"), join({chunk(tag("INFO"), join({{uint8_t(textures.size())}, textures, Data(6)})),
                                    chunk(tag("VBUF"), join({u32s({4, 16, 0x5122}), packed})),
                                    chunk(tag("VBUF"), join({u32s({4, 28, 0x122}), plain})), strip}));
}

Data ground(const Data &patches) {
    const Data strip = chunk(tag("IBUF"), join({u32s({4}), u16s({0, 1, 2, 3})}));
    const Data info = join({floats({2, 0.1f, 0, 5}), u16s({2, 1, 16, 1}), u32s({16})});
    const Data water = join({chunk(tag("INFO"), join({u32s({2, 2}), floats({2, 2, 2}), u32s({4})})),
                             chunk(tag("LAYR"), join({text("sea"), u32s({10}), floats({3, 0, 0, 1, 1}), {1, 2, 3, 4}})),
                             chunk(tag("WMAP"), {0x10, 0x00})});
    return join({chunk(tag("NAME"), text("sand")), chunk(tag("INFO"), info),
                 chunk(tag("LTEX"), join({text("dune"), text("")})), chunk(tag("SCAL"), floats({8, 1})),
                 chunk(tag("PCHS"), join({chunk(tag("COMN"), strip), patches})), chunk(tag("WATR"), water)});
}

void testGround() {
    const Data three = join({patch({0}, 1, {}), patch({1, 0}, 2, {}), patch({0}, 3, {})});
    // The last has a hole: a strip of its own, with one triangle.
    const Data holed = patch({0}, 4, chunk(tag("IBUF"), join({u32s({3}), u16s({0, 1, 2})})));
    Terrain read;
    const Data good = ground(join({three, holed}));
    CHECK(!readTerrain(as(tag("tern"), good), read));
    CHECK(read.name == std::string("sand"));
    CHECK(read.textures[0] == std::string("dune"));
    CHECK(read.tileSizes[0] == 8.0f);
    CHECK(read.patches.size() == 4);
    if (!(read.patches.size() == 4))
        return;
    // The second is next along x; the grid is a cell further along z.
    const TerrainVertex &v = read.patches[1].vertices[0];
    CHECK(v.position[0] == 0.0f);
    CHECK(v.position[1] == 2.0f);
    CHECK(v.position[2] == 0.0f);
    CHECK(read.patches[2].vertices[0].position[2] == 2.0f);
    CHECK(int(v.color[0]) == 10);
    CHECK(std::abs(v.weights[0] - 0.8f) < 0.001f);
    CHECK(std::abs(v.weights[1] - 0.2f) < 0.001f);
    CHECK(read.patches[0].vertices[0].weights[0] == 1.0f); // alone
    CHECK(read.patches[0].indices.size() == size_t(6));
    CHECK(read.patches[3].indices.size() == size_t(3));

    CHECK(read.water.size() == 1);
    if (!(read.water.size() == 1))
        return;
    CHECK(read.water[0].height == 3.0f);
    CHECK(read.water[0].units == 4);
    CHECK(read.water[0].cells == std::vector<bool>({false, true, false, false}));

    const Data short1 = ground(three);
    CHECK(bool(readTerrain(as(tag("tern"), short1), read)));
}

void testFarGround() {
    const Data info = join({floats({2, 0.1f, 0, 5}), u16s({1, 1, 16, 1}), u32s({16})});
    const Data places = join({u32s({4, 12, 0x2}), floats({-1, 5, -1, 1, 5, -1, -1, 5, 1, 1, 5, 1})});
    const Data strip = chunk(tag("IBUF"), join({u32s({4}), u16s({0, 1, 2, 3})}));
    const Data packed = chunk(tag("VBUF"), join({u32s({4, 8, 0x1002}), Data(32)}));
    const auto far = [&](const Data &vertices) {
        return chunk(tag("PCHS"),
                     join({chunk(tag("COMN"), strip), chunk(tag("LPTC"), join({chunk(tag("INFO"), Data(24)), packed,
                                                                               chunk(tag("VBUF"), vertices)}))}));
    };
    const auto terrain = [&](const Data &vertices) {
        return join({chunk(tag("NAME"), text("sand")), chunk(tag("INFO"), info),
                     chunk(tag("PCHS"),
                           join({chunk(tag("COMN"), strip), chunk(tag("LOWR"), far(vertices)), patch({0}, 1, {})}))});
    };
    Terrain read;
    CHECK(!readTerrain(as(tag("tern"), terrain(places)), read));
    CHECK(read.far.positions.size() == size_t(4));
    CHECK(read.far.indices.size() == size_t(6));
    CHECK(read.far.positions.size() == 4 && read.far.positions[3][0] == 1.0f && read.far.positions[3][1] == 5.0f);
    CHECK(bool(readTerrain(as(tag("tern"), terrain(u32s({5, 12, 0x2}))), read))); // cut short
}

void testHeights() {
    Terrain terrain;
    terrain.cell = 2;
    TerrainPatch corners;
    for (int z = -1; z < 2; ++z)
        for (int x = -1; x < 2; ++x) {
            TerrainVertex v;
            v.position = {float(x * 2), float(x * 10 + z), float(z * 2)};
            v.color.fill(x < 0 ? 255 : 0);
            corners.vertices.push_back(v);
        }
    terrain.patches.push_back(corners);
    const GroundGrid ground(terrain);
    CHECK(std::abs(ground.height(0, 0)) < 0.001f);
    CHECK(std::abs(ground.height(1, 0) - 5) < 0.001f);
    CHECK(std::abs(ground.height(-1, 1) - -4.5f) < 0.001f);
    CHECK(ground.height(50, 0) == 0.0f);
    CHECK(ground.light(-2, 0) == 1.0f && std::abs(ground.light(-1, 0) - 0.5f) < 0.001f);
    CHECK(GroundGrid().height(0, 0) == 0.0f);
}

void testSky() {
    const Data info = join({setting("AmbientColor", {bits(51), bits(0), bits(255)}, ""),
                            setting("FogColor", {bits(255), bits(0), bits(0)}, ""),
                            setting("NearSceneRange", {bits(90), bits(150), bits(120), bits(200)}, ""),
                            setting("FarSceneRange", {bits(600), bits(1000)}, "")});
    const Data sun =
        join({setting("Angle", {bits(90), bits(0)}, ""), setting("Color", {bits(255), bits(0), bits(0)}, "")});
    const Data low = join({setting("Texture", {4}, "coarse"), setting(0xcc60f1a1, {bits(700)}, ""),
                           setting(0x7e28d534, {bits(1000)}, ""),
                           setting("FogColor", {bits(0), bits(255), bits(0), bits(127.5f)}, "")});
    const Data dome = join({setting("DomeModel", {}, ""),
                            within(join({setting("Geometry", {4}, "hills"), setting("Offset", {bits(-40)}, ""),
                                         setting("MovementScale", {bits(0.5f)}, "")})),
                            setting("LowResTerrain", {}, ""), within(low)});
    const Data all = join({setting("SkyInfo", {}, ""), within(info), setting("SunInfo", {}, ""), within(sun),
                           setting("DomeInfo", {}, ""), within(dome)});
    ConfigItem config;
    CHECK(!readConfig(as(tag("sky_"), all), config));
    const Sky sky = readSky(config);
    CHECK(std::abs(sky.ambientTop[0] - 0.2f) < 0.001f);
    CHECK(sky.fog[0] == 0.0f && sky.fog[1] == 1.0f); // SkyInfo's isn't read
    CHECK(sky.nearFade == 150.0f && sky.nearEnd == 200.0f && sky.farEnd == 1000.0f);
    CHECK(sky.hasFar());
    CHECK(std::abs(sky.toSun[1] - 1) < 0.001f); // straight up
    CHECK(sky.ground && sky.farTexture == std::string("coarse"));
    CHECK(sky.fogNear == 700.0f && std::abs(sky.fogFar - 1300) < 0.1f); // half thick at 1000
    CHECK(sky.domes.size() == size_t(1));
    CHECK(sky.domes.size() == 1 && sky.domes[0].geometry == "hills" && sky.domes[0].offset == -40.0f &&
          sky.domes[0].movement == 0.5f);

    // No further than the near scene; and no terrain.
    const Data close = join({setting("SkyInfo", {}, ""), within(setting("FarSceneRange", {bits(10), bits(20)}, "")),
                             setting("DomeInfo", {}, ""), within(setting("TerrainEnable", {bits(0)}, ""))});
    CHECK(!readConfig(as(tag("sky_"), close), config));
    CHECK(!readSky(config).hasFar());
    CHECK(!readSky(config).ground);
}

void testWater() {
    const Data water = join({setting("MainTexture", {4}, "sea"), setting("Tile", {bits(2), bits(3)}, ""),
                             setting("Velocity", {bits(0.5f), bits(0)}, ""),
                             setting("RefractionColor", {bits(51), bits(0), bits(255)}, ""),
                             setting("SpecularMaskTextures", {12, bits(25), bits(4)}, "glint_"),
                             setting("SpecularMaskTile", {bits(4), bits(5)}, "")});
    const Data all = join({setting("Effect", {4}, "Blur"), within(setting("MainTexture", {4}, "other")),
                           setting("Effect", {4}, "Water"), within(water)});
    ConfigItem config;
    CHECK(!readConfig(as(tag("fx__"), all), config));
    const WaterLook look = readWaterLook(config);
    CHECK(look.texture == std::string("sea"));
    CHECK(look.tiles[0] == 2.0f && look.tiles[1] == 3.0f && look.speed[0] == 0.5f);
    CHECK(std::abs(look.color[0] - 0.2f) < 0.001f && look.color[2] == 1.0f);
    CHECK(look.color[3] == 1.0f); // not said
    CHECK(look.glints == std::string("glint_"));
    CHECK(look.glintCount == 25 && look.glintsPerSecond == 4.0f && look.glintTiles[1] == 5.0f);
    CHECK(readWaterLook({}).texture.empty());
}

void testFoliage() {
    const auto mesh = [&](const Data &settings) { return join({setting("Mesh", {}, ""), within(settings)}); };
    const Data grass = join({setting(0x156b70a1, {123, bits(80)}, ""), setting("File", {456, bits(30)}, ""),
                             setting(0x2fb31c01, {bits(100)}, "")});
    const Data bush = join({setting("File", {789, bits(30)}, ""), setting(0x2fb31c01, {bits(0)}, "")});
    const Data layers = join({setting(0x07a640f6, {bits(1)}, ""),
                              within(join({setting("SpreadFactor", {bits(0.5f)}, ""), mesh(grass), mesh(bush)}))});
    ConfigItem config;
    CHECK(!readConfig(as(tag("prp_"), layers), config));
    const std::vector<FoliageLayer> read = readFoliageLayers(config);
    CHECK(read.size() == size_t(2) && read[0].kinds.empty() && read[1].kinds.size() == size_t(2));
    if (!(read.size() == 2 && read[1].kinds.size() == 2))
        return;
    CHECK(read[1].kinds[0].patch == 123u && read[1].kinds[0].model == 456u && read[1].kinds[0].distance == 80.0f);
    CHECK(read[1].every == 1 && read[1].count == 2);
    CHECK(read[1].kinds[1].patch == 0u && read[1].kinds[1].distance == 30.0f);

    // Layer 1 on the first four cells of two rows, two plants to each.
    std::vector<uint8_t> cells(size_t(kFoliageAcross) * kFoliageAcross);
    for (size_t x = 0; x < 4; ++x)
        cells[x] = cells[size_t(kFoliageAcross) + x] = 2;
    const std::vector<Plant> plants = placePlants(cells, read);
    CHECK(plants.size() == size_t(16));
    for (const Plant &plant : plants) {
        CHECK(plant.layer == size_t(1) && plant.kind == size_t(0)); // the other's weight is 0
        CHECK(plant.x > -1024 && plant.x < -1024 + 16 && plant.z > -1024 && plant.z < -1024 + 8);
    }
    CHECK(plants.size() == 16 && plants[1].x == placePlants(cells, read)[1].x);

    // A factor of 3 puts one on every third cell instead.
    std::vector<FoliageLayer> thin = read;
    thin[1].every = 3;
    thin[1].count = 1;
    CHECK(placePlants(cells, thin).size() == size_t(2));
    CHECK(placePlants({}, read).empty());
}

ObjectClass classOf(const char *base, std::initializer_list<std::pair<const char *, const char *>> properties) {
    ObjectClass out;
    out.base = base;
    for (const auto &[name, value] : properties)
        out.properties.emplace_back(hashName(name), value);
    return out;
}

void testPatches() {
    PlantPatch patch;
    CHECK(!patch.grow(classOf("prop", {}), {0, 1, 0}));

    // Grass: every card on the ground, in reach, and facing the viewer.
    CHECK(patch.grow(classOf("grasspatch", {{"NumParticles", "30"},
                                            {"NumParts", "1"},
                                            {"MinSize", "1"},
                                            {"MaxSize", "2"},
                                            {"MaxDistance", "60"},
                                            {"RadiusFadeMin", "3"},
                                            {"RadiusFadeMax", "4"},
                                            {"Texture", "blades"}}),
                     {0, 1, 0}));
    CHECK(patch.size() == size_t(30) && patch.texture() == "blades");
    CHECK(patch.fadeNear(patch.distance(200)) == 40.0f);
    const Facing facing;
    const std::vector<gfx::Vertex> cards = patch.cards(facing, 1);
    CHECK(cards.size() == size_t(120) && patch.indices().size() == size_t(180));
    float last = -100;
    for (size_t i = 0; i + 3 < cards.size(); i += 4) {
        const gfx::Vertex *corner = &cards[i];
        CHECK(corner[0].pos[1] > corner[2].pos[1] && corner[2].pos[1] > -0.1f);
        CHECK(corner[1].pos[0] > corner[0].pos[0] && corner[3].pos[0] > corner[2].pos[0]);
        const float depth = (corner[2].pos[2] + corner[3].pos[2]) / 2;
        CHECK(depth >= last - 0.2f && std::abs(depth) < 4.2f); // from the furthest on
        last = depth;
        for (size_t c = 0; c < 4; ++c)
            CHECK(maths::hypot(corner[c].pos[0], corner[c].pos[1], corner[c].pos[2]) <= patch.radius());
    }

    // Six pictures: four standing ones, then those that lie down.
    CHECK(patch.grow(classOf("grasspatch", {{"NumParticles", "6"},
                                            {"NumParts", "6"},
                                            {"FlatCount", "2"},
                                            {"BoxSize", "2 2"},
                                            {"FlatFaceFactor", "0"}}),
                     {0, 1, 0}));
    size_t flat = 0;
    const std::vector<gfx::Vertex> mixed = patch.cards(facing, 0);
    for (size_t i = 0; i + 3 < mixed.size(); i += 4)
        flat += mixed[i].uv[1] == 1.0f;
    CHECK(flat == size_t(2));

    // Leaves: in half a ball stretched to the height, with a seed the same.
    const ObjectClass leaves = classOf("LeafPatch", {{"NumParticles", "50"},
                                                     {"Seed", "321651321"},
                                                     {"Radius", "10"},
                                                     {"Height", "20"},
                                                     {"MinSize", "1"},
                                                     {"MaxSize", "1"},
                                                     {"MaxDistance", "100"},
                                                     {"WiggleAmount", "0"}});
    CHECK(patch.grow(leaves, {0, 1, 0}));
    // As far as the near scene, whatever its class says.
    CHECK(patch.distance(200) == 200.0f && std::abs(patch.fadeNear(200) - 120) < 0.001f);
    for (const gfx::Vertex &v : patch.cards(facing, 0)) {
        CHECK(maths::hypot(v.pos[0], v.pos[2]) < 11.5f);
        CHECK(v.pos[1] > -1 && v.pos[1] < 21);
    }
    ObjectClass vine = leaves;
    vine.properties.emplace_back(hashName("Vine"), "2.0 0.0");
    CHECK(patch.grow(vine, {0, 1, 0}));
    CHECK(patch.size() == size_t(50));
    for (const gfx::Vertex &v : patch.cards(facing, 0))
        CHECK(std::abs(v.pos[2]) < 1); // it spreads along x alone
}

const test::Suite kSuite("zero.unit.maps", {
                                               {"config", [](const auto &) { testConfig(); }},
                                               {"world", [](const auto &) { testWorld(); }},
                                               {"ground", [](const auto &) { testGround(); }},
                                               {"far-ground", [](const auto &) { testFarGround(); }},
                                               {"heights", [](const auto &) { testHeights(); }},
                                               {"sky", [](const auto &) { testSky(); }},
                                               {"water", [](const auto &) { testWater(); }},
                                               {"foliage", [](const auto &) { testFoliage(); }},
                                               {"patches", [](const auto &) { testPatches(); }},
                                           });

} // namespace
