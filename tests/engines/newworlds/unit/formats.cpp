// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: the game's file formats: textures, models, maps, model descriptions, fonts, the level list.
//
//   reluva-tests newworlds.unit.formats

#include "engines/newworlds/game/ai_sides.h"
#include "engines/newworlds/formats/arf.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/field_work.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/repairs.h"
#include "engines/newworlds/game/research.h"
#include "engines/newworlds/game/script_effects.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/ui/front_end.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/game/placement.h"
#include "engines/newworlds/game/model_pose.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/render/star_system.h"
#include "engines/newworlds/game/start_data.h"
#include "engines/newworlds/game/world.h"

#include "tests/engines/newworlds/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <numeric>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::newworlds;
using namespace reluva::newworlds::testing;

namespace {

void testTexture() {
    Texture t;
    CHECK(!decodeTexture(textureBytes(4, 2), t));
    CHECK(t.width == 4 && t.height == 2 && t.rgba.size() == 32);
    CHECK(t.rgba[0] == 0xf0 && t.rgba[1] == 0x20 && t.rgba[2] == 0x10 && t.rgba[3] == 255); // pixel 0
    CHECK(t.rgba[4] == 0x00 && t.rgba[5] == 0x00 && t.rgba[6] == 0xff && t.rgba[7] == 255); // pixel 1
    CHECK(t.alpha.size() == 8 && t.alpha[0] == 0 && t.alpha[1] == 10 && t.alpha[7] == 70);  // separate layer

    // Format 1: one layer, opaque.
    CHECK(!decodeTexture(textureBytes(4, 2, 1), t));
    CHECK(t.format == 1 && t.width == 4 && t.height == 2 && !t.colourKeyed);
    CHECK(t.rgba[4] == 0x00 && t.rgba[6] == 0xff && t.rgba[7] == 255 && t.alpha.empty());

    // Colour key: pixels using the key index become transparent.
    CHECK(!decodeTexture(textureBytes(5, 3, 1, 1), t));
    CHECK(t.colourKeyed && t.keyIndex == 1 && t.width == 5 && t.height == 3);
    CHECK(t.rgba[3] == 255 && t.rgba[7] == 0); // index 0 opaque, index 1 keyed out
    CHECK(!decodeTexture(textureBytes(4, 2, 6, 0), t));
    CHECK(t.rgba[3] == 0 && t.rgba[7] == 255 && t.alpha[1] == 10); // key is separate from the alpha layer

    CHECK(decodeTexture(textureBytes(4, 2, 7), t)); // unknown format
    auto bad = textureBytes(4, 2);
    bad.pop_back();
    CHECK(decodeTexture(bad, t));                // wrong size
    CHECK(decodeTexture(textureBytes(0, 2), t)); // zero width
}

void testGeo() {
    GeoModel m;
    Error err = parseGeo(triangleGeo(), m);
    CHECK(!err);
    if (err) {
        std::fprintf(stderr, "  %s\n", err.message.c_str());
        return;
    }
    CHECK(m.parts.size() == 1 && m.parts[0].vertices.size() == 3 && m.parts[0].vertices[2].y == 200.0f);
    CHECK(m.faces.size() == 2 && m.faces[0].corners.size() == 3 && m.faces[1].corners[0].vertex == 2);
    CHECK(m.faces[0].corners[1].vertex == 1 && m.faces[0].corners[1].u == 1.0f);
    const auto &part = m.parts[0];
    CHECK(part.edges.size() == 3 && part.edges[1].v1 == 2 && part.edges[1].faceB == 1);
    CHECK(part.normalLists.size() == 1 && part.normalLists[0].size() == 2 && m.radius == 224.0f);

    CHECK(!parseGeo(triangleGeo(false), m) && m.parts[0].edges.empty()); // terrain-style: no edges

    err = parseGeo(triangleGeo(true, true), m);
    CHECK(!err && m.parts[0].vertices.size() == 3 && m.parts[0].vertices[1].x == 100.0f);

    err = parseGeo(triangleGeo(false, false, true), m);
    CHECK(!err && m.parts.size() == 2 && m.faces[1].part == 1 && m.parts[1].vertices.size() == 3 &&
          m.parts[1].node == 1);

    auto bad = triangleGeo();
    bad[bad.size() - 16] = 7; // last edge now starts at vertex 7
    CHECK(parseGeo(bad, m));
}

void testGmf() {
    GmfMap m;
    Error err = parseGmf(tinyGmf(), m);
    CHECK(!err);
    if (err) {
        std::fprintf(stderr, "  %s\n", err.message.c_str());
        return;
    }
    CHECK(m.width == 2 && m.height == 1 && m.tiles.size() == 2 && m.blocks.size() == 1 && m.cells.size() == 2);
    CHECK(m.tiles[1].model == 7 && m.tiles[0].layers[0] == 2 && m.tiles[0].layers[1] == 11);
    CHECK(m.tiles[0].rotation == 2 && m.tiles[1].rotation == 3);
    CHECK(m.tiles[0].walkLayers == 1 && m.tiles[0].walk[0][3] == 0xdf && m.tiles[0].walk[0][4] == 0xff);
    CHECK(m.tiles[0].layerLinks == (1 << 1 | 1 << 3) && m.tiles[1].layerLinks == 0);
    CHECK(m.tiles[0].edgeSegments[1][0].layer == 0 && m.tiles[0].edgeSegments[1][0].cost == 0x80);
    CHECK(m.tiles[1].edgeSegments[3][0].cost == 0x200 && m.tiles[1].edgeSegments[3][1].layer == -1);
    CHECK(m.blocks[0][2] == 1 && m.cells[1].block == 0 && m.cells[1].value == 50);
    CHECK(m.scenery.size() == 1 && m.scenery[0].bx == 0 && m.scenery[0].x == 7 && m.scenery[0].y == 7);
    CHECK(m.scenery[0].type == 1 && m.scenery[0].size == 4 && m.scenery[0].variant == 2 && m.scenery[0].extra == 2);
    CHECK(m.palette.size() == 2 && m.palette[1][0] == 0x42 && m.palette[1][1] == 0xc6 && m.palette[1][2] == 0xf9);
    // Model numbers: the planet's fixed tile list first, then the rest, lod last.
    const std::vector<std::string> geos = {"geo/map/d/brid_01.geo",  "geo/map/d/d_01.geo", "geo/map/d/lod/d_01.geo",
                                           "geo/map/d/needle_0.geo", "geo/map/d/d_26.geo", "geo/map/d/ramp.geo"};
    const std::vector<size_t> order = tileModelOrder(geos);
    // brid_01 at 27, ramp 29, d_26 40 (STNW.exe's tile tables), needle_0 51, then the lod
    // model after the 55 places.
    CHECK(order.size() == 56 && order[0] == 1 && order[27] == 0 && order[24] == kNoModel && order[29] == 5 &&
          order[40] == 4 && order[51] == 3 && order[55] == 2);
    auto bad = tinyGmf();
    bad[bad.size() - 1024 - 10] = 5; // the last cell uses block 5 of 1
    CHECK(parseGmf(bad, m));
}

// A model description: title, four name lists (the first with leftovers after it,
// as when its count is larger than its entries), then u32 0 and the states.
void testMdl() {
    std::vector<uint8_t> b;
    auto name = [&](const char *n, uint32_t v) {
        char buf[32] = {};
        std::snprintf(buf, sizeof buf, "%s", n);
        b.insert(b.end(), buf, buf + 32);
        put32(b, v);
    };
    char title[32] = "testmodel";
    b.insert(b.end(), title, title + 32);
    put32(b, 3);
    name("main", 0);
    name("turret_1", 1);
    name("terminate", 0xffffffffu);
    put32(b, 0x150);
    put32(b, 0x009a0300); // leftovers
    put32(b, 1);
    name("gun_muzzle_1", 0);
    name("terminate", 0xffffffffu);
    put32(b, 0);
    name("terminate", 0xffffffffu);
    put32(b, 0);
    name("terminate", 0xffffffffu);
    put32(b, 0);
    put32(b, 2);
    name("normal", 0);
    name("low detail", 1);
    name("terminate", 0xffffffffu);
    MdlModel m;
    Error err = parseMdl(b, m);
    CHECK(!err);
    CHECK(m.title == "testmodel" && m.parts.size() == 2 && m.parts[1].name == "turret_1" && m.parts[1].value == 1);
    CHECK(m.points.size() == 1 && m.points[0].name == "gun_muzzle_1" && m.places.empty() && m.animated.empty());
    CHECK(m.states.size() == 2 && m.states[1] == "low detail");
}

// A ground tile's slots' node layers (the model description's last block), and
// the ground of one layer under a point.
void testFaceLayers() {
    std::vector<uint8_t> b;
    for (uint32_t v : {0x1234u, 3u, 1u, 0xffffffffu, 0u, 1u})
        put32(b, v);
    CHECK((mdlSlotLayers(b, 3) == std::vector<int>{-1, 0, 1}));
    CHECK(mdlSlotLayers(b, 2).empty()); // (not a table for two)
    GeoModel g;
    GeoModel::Part part;
    // A riverbed at 0 (slot 0, layer 0) under a deck at 500 (slot 1, layer 1).
    part.vertices = {{-100, -100, 0},   {100, -100, 0},   {100, 100, 0},   {-100, 100, 0},
                     {-100, -100, 500}, {100, -100, 500}, {100, 100, 500}, {-100, 100, 500}};
    g.parts.push_back(part);
    GeoModel::Face bed;
    GeoModel::Face deck;
    for (uint32_t v : {0u, 1u, 2u, 3u})
        bed.corners.push_back({v, 0, 0, {0, 0, 0, 0, 0}});
    for (uint32_t v : {4u, 5u, 6u, 7u})
        deck.corners.push_back({v, 0, 0, {0, 0, 0, 0, 1}});
    g.faces = {bed, deck};
    const std::vector<int> layers{0, 1};
    float z = -1;
    CHECK(geoLayerHeight(g, layers, 2, 0, 0, z) && z == 0);   // layer 0
    CHECK(geoLayerHeight(g, layers, 4, 0, 0, z) && z == 500); // layer 1
    CHECK(!geoLayerHeight(g, layers, 8, 0, 0, z));            // no layer 2
    CHECK(geoGroundHeight(g, 0, 0) == 500);                   // the top
}

// The ground's height and slope under a point: the highest face there,
// its normal turned up (decor lies on it, as the game's does).
void testGroundNormal() {
    GeoModel g;
    GeoModel::Part part;
    // A ramp rising 1 in x (45 degrees), and a flat face 100 below it.
    part.vertices = {{-100, -100, -100}, {100, -100, 100},  {100, 100, 100}, {-100, 100, -100},
                     {-100, -100, -200}, {100, -100, -200}, {100, 100, -200}};
    g.parts.push_back(part);
    GeoModel::Face ramp;
    GeoModel::Face flat;
    for (uint32_t v : {0u, 1u, 2u, 3u})
        ramp.corners.push_back({v, 0, 0, {}});
    for (uint32_t v : {4u, 6u, 5u}) // (wound the other way: still up)
        flat.corners.push_back({v, 0, 0, {}});
    g.faces = {ramp, flat};
    CHECK(std::abs(geoGroundHeight(g, 50, 0) - 50) < 1e-3f);
    const GeoModel::Vec3 n = geoGroundNormal(g, 50, 0);
    CHECK(std::abs(n.x + 0.70711f) < 1e-4f && std::abs(n.y) < 1e-4f && std::abs(n.z - 0.70711f) < 1e-4f);
    const GeoModel::Vec3 off = geoGroundNormal(g, 500, 0);
    CHECK(off.x == 0 && off.y == 0 && off.z == 1);
}

// game.ini's campaign progress (campaign.h): levels numbered by their
// place in level.dat without its comment lines, values raised after a win.
// J4's empty cargo pods: each race's, at the map positions the exe's
// records give, by the rule the hubs' own placements follow.
// The decor tables: sizes, and each slot's far sprite (the volcanic slot
// 28 a tree's though its group's model is the specimen's).
void testDecorTables() {
    CHECK(std::abs(decorScale(0) - 0.65f) < 1e-6f && std::abs(decorScale(7) - 1.0f) < 1e-6f &&
          std::abs(decorScale(15) - 1.4f) < 1e-6f);
    CHECK(decorBillboard(1, 0) == 0x0500011f && decorBillboard(1, 16) == 0x05000113);
    CHECK(decorBillboard(3, 28) == 0x060000d8 && decorBillboard(3, 29) == 0x060000e0);
    CHECK(decorBillboard(0, 0) == 0 && decorBillboard(7, 0) == 0);
}

// A material list as the units' and buildings' model descriptions have it: a
// plain texture, a layered one (type 1, one layer more), one whose first
// layer is the environment map (a 28-byte record), and an animated sheet
// (a lone 3, then a 40-byte record).
void testMdlMaterials() {
    std::vector<uint8_t> b;
    for (uint32_t v : {0x2cu, 0xffffffffu}) // something before the list
        put32(b, v);
    put32(b, 4);
    for (uint32_t v : {0x0eu, 0u, 0u, 0x0b000092u})
        put32(b, v);
    for (uint32_t v : {1u, 1u, 0x0eu, 0u, 0u, 0x0b000092u, 0x0au, 0u, 0u, 0x0b000092u})
        put32(b, v);
    for (uint32_t v : {1u, 1u, 0x10u, 0u, 0u, 0x17000014u, 0x8000u, 0x2000u, 0x17000018u, 0x0eu, 0u, 0u, 0x0f000095u})
        put32(b, v);
    for (uint32_t v : {3u, 0x13u, 0u, 0u, 0x0f00007du, 2u, 4u, 0x3f000000u, 0x3e800000u, 0x8000u, 0x4000u})
        put32(b, v);
    put32(b, 0x2df8);
    const std::vector<MdlMaterial> m = mdlMaterials(b, 4);
    CHECK(m.size() == 4);
    if (m.size() == 4) {
        CHECK(m[0].textureSet == 0x0b000092 && !m[0].env);
        CHECK(m[1].kind == 0x0e && m[1].textureSet == 0x0b000092 && !m[1].env);
        CHECK(m[2].textureSet == 0x0f000095 && m[2].env);
        CHECK(m[3].kind == kMdlAnimatedSheet && m[3].textureSet == 0x0f00007d && m[3].columns == 2 && m[3].rows == 4);
    }
    CHECK(mdlMaterials(b, 5).empty()); // too few for a model with five slots

    // The alpine water's: a fixed map alone (24 bytes), then one under a texture.
    std::vector<uint8_t> w;
    put32(w, 2);
    for (uint32_t v : {0x0fu, 0u, 0u, 0x0a000122u, 0x8000u, 0x2000u})
        put32(w, v);
    for (uint32_t v : {1u, 1u, 0x0fu, 0u, 0u, 0x0a000122u, 0x8000u, 0x2000u, 0x0eu, 0u, 0u, 0x0a000102u})
        put32(w, v);
    const std::vector<MdlMaterial> water = mdlMaterials(w, 2);
    CHECK(water.size() == 2);
    if (water.size() == 2) {
        CHECK(water[0].kind == kMdlFixedEnvironmentMap && water[0].env && water[0].envSet == 0x0a000122);
        CHECK(water[1].kind == 0x0e && water[1].textureSet == 0x0a000102 && water[1].env &&
              water[1].envSet == 0x0a000122);
    }
    CHECK(m.size() == 4 && m[2].envSet == 0); // the planet's pair
}

// An animation frame: u32 count, then per part 9 f32 rotation, f32 scale and
// a position chunk (u16 0x1c, u32 12, 3 f32).
void testArf() {
    std::vector<uint8_t> b;
    auto putf = [&](float f) {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        put32(b, v);
    };
    put32(b, 2);
    for (int part = 0; part < 2; ++part) {
        for (float f : {0.f, 0.f, -1.f, 0.f, 1.f, 0.f, 1.f, 0.f, 0.f, 1.f})
            putf(f);
        b.push_back(0x1c);
        b.push_back(0);
        put32(b, 12);
        putf(float(part));
        putf(2);
        putf(52);
    }
    std::vector<PartTransform> t;
    CHECK(!parseArf(b, t));
    CHECK(t.size() == 2 && t[1].position.x == 1 && t[1].position.z == 52 && t[0].rotation[2] == -1 && t[0].scale == 1);
    b.pop_back();
    CHECK(bool(parseArf(b, t))); // a byte short
}

void testFif() {
    // Three glyphs from 32: space (2 wide), '!' (1 wide), '"' (none).
    std::vector<uint8_t> b(std::begin("FONTPROP"), std::end("FONTPROP") - 1);
    b.push_back(32);
    b.push_back(0);
    b.push_back(3);
    b.push_back(0);
    put32(b, 2);
    put32(b, 4);
    put32(b, 0);
    for (uint32_t v : {0u, 0u, 2u, 4u, 2u, 0u, 1u, 4u, 0u, 0u, 0u, 0u})
        put32(b, v);
    GameFont f;
    CHECK(!parseFif(b, f));
    CHECK(f.first == 32 && f.lineHeight == 4 && f.size == 2 && f.glyphs.size() == 3);
    CHECK(f.glyphs[1].x == 2 && f.glyphs[1].width == 1 && f.glyphs[2].height == 0);
    // No glyph for '"' or U+2603: drawn as '?', which this font lacks too.
    CHECK(f.glyph('!') == &f.glyphs[1] && f.glyph('"') == nullptr && f.glyph(0x2603) == nullptr);
    CHECK(f.textWidth(" ! !") == 2 + 1 + 2 + 1);
    // '!' is a full-coverage column: drawn red over black at x = 2 after the space.
    f.imageWidth = 3, f.imageHeight = 4;
    f.coverage = {0, 0, 255, 0, 0, 255, 0, 0, 128, 0, 0, 0};
    Surface s;
    s.create(8, 4, PixelFormat::kRGBA32);
    CHECK(f.drawText(s, 0, 0, " !", {200, 0, 0}) == 3);
    CHECK(s.row(0)[2 * 4] == 200 && s.row(2)[2 * 4] == 100 && s.row(3)[2 * 4] == 0 && s.row(0)[1 * 4] == 0);
    b.push_back(0);
    CHECK(bool(parseFif(b, f))); // a byte too many
}

void testLevels() {
    std::vector<Level> l;
    CHECK(!parseLevelList("// format comment\r\nF1,2,Power Corrupts\r\n// J1,6,Defiant\r\n"
                          "J1,3,Into the Arena\r\n\r\n//C9,2,(Bonus) \"Slaver's Run\"  \r\n",
                          l));
    // (The commented-out J1 gives way to the listed one; C9 has only its own.)
    CHECK(l.size() == 3 && l[0].shortName == "F1" && l[0].maxPlayers == 2 && l[0].title == "Power Corrupts");
    CHECK(!l[1].commentedOut && l[1].title == "Into the Arena");
    CHECK(l[2].commentedOut && l[2].title == "(Bonus) \"Slaver's Run\"");
    CHECK(levelForMap(l, "map/f1.gmf") == &l[0] && levelForMap(l, "MAP\\J1.GMF") == &l[1]);
    CHECK(levelForMap(l, "map/kurt64.gmf") == nullptr);
    CHECK(bool(parseLevelList("F1,two,Power Corrupts\n", l)));

    CHECK(missionSides("F1") == std::vector<char>{'F'} && missionSides("K12") == std::vector<char>{'K'});
    CHECK(missionSides("J4").size() == 3 && missionSides("C1") == std::vector<char>{'F'});
    // Winning J9 wins a campaign (its race's movie), not F14, K14 or R14.
    CHECK(isCampaignFinale("J9") && !isCampaignFinale("F14") && !isCampaignFinale("R12"));
    CHECK(missionTableName("F1", 'F') == "str/eng/miss/fed01.stb");
    CHECK(missionTableName("K12", 'K') == "str/eng/miss/klg12.stb");
    CHECK(missionTableName("R2", 'R') == "str/eng/miss/rom02.stb");
    CHECK(missionTableName("J1", 'K') == "str/eng/miss/jnt01klg.stb");
    CHECK(missionTableName("C5", 'F') == "str/eng/miss/cvr03.stb");
    CHECK(missionTableName("Test", 'F') == "str/eng/miss/tst.stb" && missionTableName("E1", 'F').empty());
    CHECK(missionMapNames("F1") == std::vector<std::string>{"map/f1.gmf"});
    CHECK((missionMapNames("R14") == std::vector<std::string>{"map/r14.gmf", "map/r12.gmf"}));
    CHECK(isMissionClip("F1005", "F1", 'F') && isMissionClip("f1015", "F1", 'F'));
    CHECK(!isMissionClip("F12005", "F1", 'F') && isMissionClip("F12005", "F12", 'F'));
    CHECK(isMissionClip("K12009A", "K12", 'K') && !isMissionClip("K12009", "K1", 'K'));
    CHECK(isMissionClip("J1R011", "J1", 'R') && !isMissionClip("J1R011", "J1", 'F'));
    CHECK(planetTheme("ICEWRLD.CAT") == "IceStart" && planetTheme("fedgui.cat").empty());
}

void testModelTextures() {
    std::vector<TextureFile> tex;
    for (const char *name : {"k_bop_a", "k_bop_b", "k_bop_g", "kcs", "kcs_g", "kcs_l", "k_bop2_a", "kwb"})
        tex.push_back({name, "kln", {0, 0}});
    tex.push_back({"kwb", "fed", {0, 0}}); // same name elsewhere: the model's own folder wins
    for (const char *name :
         {"fapc", "fapc_g", "fapc_l", "fconb", "fconb_a", "fhf_g", "fpdt", "fpdt_s", "fvpy", "fvpy", "landpad"})
        tex.push_back({name, "fed", {0, 0}});
    auto names = [&](const char *model, size_t needed) {
        std::string out;
        for (const TextureFile *t : findModelTextures(model, tex, needed))
            out += (out.empty() ? "" : " ") + (t ? t->stem + (t->folder == "kln" ? "" : "@" + t->folder) : "?");
        return out;
    };
    CHECK(names("geo/kln/k_bop.geo", 3) == "k_bop_a k_bop_b k_bop_g");   // not k_bop2_a
    CHECK(names("geo/kln/k_bop_l.geo", 3) == "k_bop_a k_bop_b k_bop_g"); // falls back without _l
    CHECK(names("geo/kln/kcs_l.geo", 1) == "kcs_l");                     // its own texture first
    CHECK(names("geo/kln/kcs_s.geo", 1) == "?");                         // outlines don't fall back
    CHECK(names("geo/fed/kwb.geo", 1) == "kwb@fed");
    CHECK(names("geo/fed/fhf.geo", 3) == "fhf_g@fed ? ?");                    // own textures from 0, _g included
    CHECK(names("geo/fed/fpdt.geo", 2) == "fpdt@fed ?");                      // fpdt_s is the outline's
    CHECK(names("geo/fed/fvpy_a.geo", 1) == "fvpy@fed");                      // duplicates count once
    CHECK(names("geo/fed/landpd_d.geo", 2) == "landpad@fed ?");               // a shortened name
    CHECK(names("geo/fed/fapc2.geo", 3) == "fapc@fed fapc_g@fed fapc_l@fed"); // a number apart
    CHECK(names("geo/fed/fapc2_l.geo", 1) == "fapc_l@fed");                   // its low-detail texture
    CHECK(names("geo/fed/fconbee.geo", 2) == "fconb@fed fconb_a@fed");        // the texture's name shortened
    // A door: one upright 1000-unit face showing the whole texture, number 1;
    // a roof face (number 2) isn't.
    GeoModel g;
    g.parts.resize(1);
    g.parts[0].vertices = {{0, 0, 0},    {1000, 0, 0},    {1000, 0, 1000},    {0, 0, 1000},
                           {0, 0, 1000}, {1000, 0, 1000}, {1000, 1000, 1000}, {0, 1000, 1000}};
    auto face = [&](uint32_t first, uint32_t slot) {
        GeoModel::Face f;
        for (uint32_t i = 0; i < 4; ++i)
            f.corners.push_back({first + i, float(i == 1 || i == 2), float(i >= 2), {0, 0, 0, 0, slot}});
        g.faces.push_back(f);
    };
    face(4, 0);
    face(0, 1);
    face(4, 2);
    CHECK(isDoorSlot(g, 1) && !isDoorSlot(g, 2) && !isDoorSlot(g, 3));
    std::vector<TextureFile> doors = {{"door3", "fed", {0, 0}}, {"kcdoor", "kln", {0, 0}}};
    std::vector<const TextureFile *> slots(3, nullptr);
    addDoorTextures(g, "geo/fed/fch.geo", doors, slots);
    CHECK(!slots[0] && slots[1] == &doors[0] && !slots[2]);
    doors.push_back({"fch_door", "fed", {0, 0}}); // a model's own door wins
    addDoorTextures(g, "geo/fed/fch.geo", doors, slots);
    CHECK(slots[1] == &doors[2]);
}

// Corrupt files the readers must turn down cleanly (or, for level.dat,
// read round).
void testCorruptReaders() {
    // level.dat: a line that isn't a mission is skipped, the rest kept.
    std::vector<Level> l;
    std::vector<std::string> skipped;
    CHECK(!parseLevelList("F1,2,Power Corrupts\nF2,two,Bad\nF3,2,Third\n", l, &skipped));
    CHECK(l.size() == 2 && l[1].shortName == "F3" && skipped.size() == 1 &&
          skipped[0].find("line 2") != std::string::npos);

    // A map whose list runs off the table's end, unended; and one whose
    // cells both start one list, more objects than the table has.
    GmfMap map;
    const size_t lists = tinyGmf().size() - 1024 - 2 * 10 - 3 * 4;
    auto bad = tinyGmf();
    set32(bad, lists + 8, 0x00a1b277);
    CHECK(parseGmf(bad, map));
    bad = tinyGmf();
    set32(bad, lists + 4, 0x00a1b277);
    set32(bad, lists + 8, 0xffffffffu);
    set32(bad, bad.size() - 1024 - 4, 0); // the last cell's list at 0 too
    CHECK(parseGmf(bad, map));

    // A glyph whose right edge overflows an int lies outside the image.
    std::vector<uint8_t> b(std::begin("FONTPROP"), std::end("FONTPROP") - 1);
    b.push_back(32);
    b.push_back(0);
    b.push_back(1);
    b.push_back(0);
    put32(b, 2);
    put32(b, 4);
    put32(b, 0);
    for (uint32_t v : {0x7ffffff0u, 0u, 0x20u, 1u})
        put32(b, v);
    GameFont f;
    CHECK(!parseFif(b, f));
    const Error outside = setFontImage(textureBytes(4, 4), f);
    CHECK(outside && outside.message.find("outside") != std::string::npos && f.coverage.empty());

    // A model with no part data fails there.
    GeoModel m;
    auto geo = triangleGeo();
    geo[268] = 2; // the part data's u32 1
    const Error err = parseGeo(geo, m);
    CHECK(err && err.message == "no part data");

    // A system model with a texture number past the limit draws nothing.
    GeoModel sys;
    sys.parts.resize(1);
    sys.parts[0].vertices = {{0, 0, 0}, {10, 0, 0}, {0, 10, 0}};
    GeoModel::Face face;
    for (uint32_t c = 0; c < 3; ++c)
        face.corners.push_back({c, 0, 0, {0, 0, 0, 0, 0}});
    face.corners.back().extra[4] = 0xfffffff0u;
    sys.faces.push_back(face);
    const StarSystemLayout layout = readStarSystem(sys);
    CHECK(layout.bodies.empty() && layout.faceSlot == std::vector<int>{-1} &&
          starSystemTextures(layout, "ice").empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("newworlds.unit.formats",
           {
               {"texture", [](const std::filesystem::path &) { testTexture(); }},
               {"geo", [](const std::filesystem::path &) { testGeo(); }},
               {"gmf", [](const std::filesystem::path &) { testGmf(); }},
               {"mdl", [](const std::filesystem::path &) { testMdl(); }},
               {"face layers", [](const std::filesystem::path &) { testFaceLayers(); }},
               {"ground normal", [](const std::filesystem::path &) { testGroundNormal(); }},
               {"decor tables", [](const std::filesystem::path &) { testDecorTables(); }},
               {"mdl materials", [](const std::filesystem::path &) { testMdlMaterials(); }},
               {"arf", [](const std::filesystem::path &) { testArf(); }},
               {"fif", [](const std::filesystem::path &) { testFif(); }},
               {"levels", [](const std::filesystem::path &) { testLevels(); }},
               {"model textures", [](const std::filesystem::path &) { testModelTextures(); }},
               {"corrupt readers", [](const std::filesystem::path &) { testCorruptReaders(); }},
           });
