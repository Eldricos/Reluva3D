// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: settings, classes, worlds and ground, on data made here.

#include "engines/zero/formats/config.h"
#include "engines/zero/formats/terrain.h"
#include "engines/zero/formats/worlds.h"
#include "engines/zero/render/map_scene.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

Data setting(const char *name, std::initializer_list<uint32_t> values, const std::string &words) {
    Data texts;
    if (!words.empty())
        texts = text(words);
    return chunk(
        tag("DATA"),
        join({u32s({hashName(name)}), {uint8_t(values.size())}, u32s(values), u32s({uint32_t(texts.size())}), texts}));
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
    const Data good =
        join({chunk(tag("NAME"), text("town")), chunk(tag("TNAM"), text("sand")), chunk(tag("SNAM"), text("blue")),
              instance(chunk(tag("XFRM"), place)), chunk(tag("regn"), {}), chunk(tag("regn"), {})});
    World world;
    CHECK(!readWorld(as(tag("wrld"), good), world));
    CHECK(world.terrain == std::string("sand"));
    CHECK(world.sky == std::string("blue"));
    CHECK(world.regions == size_t(2));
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
    const Data water = join({chunk(tag("INFO"), join({u32s({2, 2}), floats({2, 2, 2}), u32s({0})})),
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
    CHECK(read.water[0].texture == std::string("sea"));
    CHECK(read.water[0].height == 3.0f);
    CHECK(int(read.water[0].color[0]) == 3);
    CHECK(read.water[0].cells == std::vector<bool>({false, true, false, false}));

    const Data short1 = ground(three);
    CHECK(bool(readTerrain(as(tag("tern"), short1), read)));
}

const test::Suite kSuite("zero.unit.maps", {
                                               {"config", [](const auto &) { testConfig(); }},
                                               {"world", [](const auto &) { testWorld(); }},
                                               {"ground", [](const auto &) { testGround(); }},
                                           });

} // namespace
