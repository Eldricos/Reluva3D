// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's unit tests: meshes, materials, animations, and
// the models made of them.

#include "engines/starfighter/game/model_set.h"

#include "tests/engines/starfighter/install.h"
#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::starfighter;

namespace {

bool near(const Vector &a, const Vector &b) {
    return std::fabs(a.x - b.x) < 1e-4f && std::fabs(a.y - b.y) < 1e-4f && std::fabs(a.z - b.z) < 1e-4f;
}

std::vector<uint8_t> bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

void testMesh() {
    const std::vector<uint8_t> whole = bytesOf(test::makeMesh("a.mtl", 200));
    Mesh mesh;
    CHECK(!readMesh(whole, mesh) && mesh.parts.size() == 1);
    const Mesh::Part &part = mesh.parts[0];
    CHECK(part.material == "a.mtl" && part.points.size() == 4 && part.normals.size() == 4);
    CHECK(near(part.points[2], {1, 1, 0}) && part.colors[3][0] == 200 && part.colors[3][3] == 255);
    CHECK(part.textures.size() == 1 && part.textures[0][1].u == 1 && part.triangles.size() == 2);
    CHECK(part.triangles[1][2] == 3);
    // Cut short anywhere, with more after it, or a corner that isn't there.
    for (size_t n = 0; n < whole.size(); ++n)
        CHECK(readMesh(std::span(whole).first(n), mesh) && mesh.parts.empty());
    std::vector<uint8_t> bad = whole;
    bad.push_back(0);
    CHECK(readMesh(bad, mesh));
    bad = whole;
    bad[bad.size() - 2] = 4;
    CHECK(readMesh(bad, mesh));

    const std::string text = "MESH\r\n1.2\r\n1\r\na b.mtl\r\n3\r\n0,0,5\r\n1,0,0\r\n0,1e-1,0\r\n\r\n0\r\n0\r\n1\r\n"
                             "0,0\r\n1,0\r\n1,1\r\n\r\n1\r\n0,1,2\r\n";
    CHECK(!readMesh(bytesOf(text), mesh) && mesh.parts[0].material == "a b.mtl");
    CHECK(near(mesh.parts[0].points[2], {0, 0.1f, 0}) && mesh.parts[0].triangles[0][2] == 2);
    CHECK(readMesh(bytesOf(text.substr(0, text.size() - 4)), mesh));
}

void testMaterial() {
    Material m;
    CHECK(!readMaterial("MATERIAL\r\n1.3\r\nmap Map_#1 a.tga 0 0 1\r\nmap Map_#2 b.tga 1 0 0\r\n"
                        "diffuse 10 20 30 2 fixedblend Map_#1 1.000000 fixedblend Map_#2 0.250000 \r\n"
                        "material true false true false true \r\nUSERDATA 3\r\ntwosided\r\nscroll=.5,-1\r\n"
                        "animatetexture=4,2,15\r\n",
                        m));
    CHECK(m.red == 10 && m.blue == 30 && m.layers.size() == 2);
    CHECK(m.layers[0].picture == "a.tga" && m.layers[0].clampV && !m.layers[0].clampU);
    CHECK(m.layers[1].textureSet == 1 && m.layers[1].strength == 0.25f);
    CHECK(!m.selfLit && m.additive && !m.flatShaded && m.wireFrame && m.twoSided);
    CHECK(m.scrollU == 0.5f && m.scrollV == -1 && m.columns == 4 && m.rows == 2 && m.framesPerSecond == 15);
    CHECK(!readMaterial("MATERIAL\r\n1.2\r\nmap M a.tga 0 0 0\r\ndiffuse 137.0 50.0 50.0 1 replace M\r\n", m));
    CHECK(m.red == 137 && m.layers.size() == 1 && m.layers[0].blend == "replace" && m.layers[0].strength == 1);
    // A map with no picture, and a layer whose map isn't there.
    CHECK(!readMaterial("MATERIAL\r\n1.3\r\nmap M  0 0 0\r\ndiffuse 1 2 3 1 fixedblend N 1.0 \r\n", m));
    CHECK(m.layers.size() == 1 && m.layers[0].picture.empty());
    CHECK(readMaterial("MATERIAL\r\n9.9\r\n", m) && readMaterial("", m));
}

void testAnimation() {
    test::Bytes out;
    out.text("ANI\r\n2.0\r\n").word(1).text("open\r\n").numbers({0, 2}).byte(1).byte(0).byte(1);
    out.word(2).numbers({0, 0, 0, 0, 2, 4, 0, 0});
    // A quarter turn about z in the first second, and another in the next.
    const float quarter = 1.57079633f;
    out.word(3).numbers({0, 0, 0, 0, 0, 1, 0, 0, -1, quarter, 2, 0, 0, -1, quarter});
    out.word(1).numbers({0, 2, 1, 1});
    out.word(1).number(0.5f).word(4).text("boom");
    const std::vector<uint8_t> whole = out.bytes();
    Animation a;
    CHECK(!readAnimation(whole, a) && a.ranges.size() == 1 && a.ranges[0].name == "open");
    CHECK(a.ranges[0].startsItself && !a.ranges[0].loops && a.ranges[0].linear && a.length() == 2);
    CHECK(a.scripts.size() == 1 && a.scripts[0].text == "boom");
    const Placement rest;
    CHECK(near(a.at(0, rest) * Vector{1, 0, 0}, {2, 0, 0}));
    CHECK(near(a.at(1, rest) * Vector{1, 0, 0}, {2, 2, 0}));
    const float half = 2 * std::sqrt(0.5f);
    CHECK(near(a.at(0.5f, rest) * Vector{1, 0, 0}, {1 + half, half, 0}));
    CHECK(near(a.at(9, rest) * Vector{1, 0, 0}, {2, 0, 0})); // held at the end
    for (size_t n = 0; n < whole.size(); ++n)
        CHECK(readAnimation(std::span(whole).first(n), a) && a.positions.empty());

    std::string text = "ANI\r\n1.1\r\n1\r\nfly,0,2.5,true, false,loop,linear, false\r\nPOS_SMP,1\r\n0,1,2,3\r\n"
                       "ROT_SMP,1\r\n0,0,0,-1,1.57079633\r\nSCALE_SMP,0\r\nSCRIPT_KEYS,0\r\n";
    CHECK(!readAnimation(bytesOf(text), a) && a.ranges[0].name == "fly" && a.ranges[0].loops);
    CHECK(a.ranges[0].end == 2.5f && near(a.at(0, rest) * Vector{1, 0, 0}, {1, 3, 3}));
    text.replace(text.find("SMP,1"), 5, "SMP,2");
    CHECK(readAnimation(bytesOf(text), a));
}

void testModel() {
    Model m;
    CHECK(!readModel("MODEL\r\n1.6\r\nGroup Root 0 0 0 0 0 0 2\r\nUSERDATA 1\r\nanimated=true\r\n"
                     "Model Hull 1 2 3 0 0 90 1 2 0\r\na.msh 0 50\r\nnull 50 0\r\nUSERDATA 0\r\n"
                     "Light Lamp 0 0 0 0 0 0 0 directional 1 2 3\r\nFile Gun 5 0 0 0 0 0 gun.mdl 0\r\n",
                     m));
    CHECK(m.nodes.size() == 4 && m.nodes[0].notes.size() == 1 && m.nodes[1].details.size() == 2);
    CHECK(m.nodes[1].details[0].farthest == 50 && m.nodes[1].details[1].mesh.empty());
    CHECK(m.nodes[2].parent == 1 && m.nodes[2].values.size() == 4 && m.nodes[3].parent == 0);
    CHECK(m.nodes[3].file == "gun.mdl" && near(m.nodes[1].rest * Vector{1, 0, 0}, {1, 3, 3}));
    // Fewer children than it says are taken; a line that's no node isn't.
    CHECK(!readModel("MODEL\r\n1.2\r\nGroup Root 0 0 0 0 0 0 9\r\nUSERDATA 0\r\n", m) && m.nodes.size() == 1);
    CHECK(readModel("MODEL\r\n1.6\r\nGroup Root 0 0 0 0 0 0 1\r\nSphere S 0 0 0 0 0 0 0\r\n", m) && m.nodes.empty());
    CHECK(readModel("MODEL\r\n1.6\r\n", m) && readModel("MODEL\r\n2.0\r\nGroup Root 0 0 0 0 0 0 0\r\n", m));
}

// A model with another hung under one of its parts, and an animation of one.
void testSet() {
    test::Bytes ani;
    ani.text("ANI\r\n2.0\r\n").word(1).text("go\r\n").numbers({0, 1}).byte(0).byte(1).byte(1);
    ani.word(2).numbers({0, 0, 0, 0, 1, 0, 0, 10}).word(0).word(0).word(0);
    const std::vector<std::pair<std::string, std::string>> files = {
        {"ship.mdl", "MODEL\r\n1.6\r\nGroup Root 0 0 0 0 0 0 1\r\nFile Gun 5 0 0 0 0 0 ship-gun.mdl 0\r\n"},
        {"ship-gun.mdl", "MODEL\r\n1.6\r\nModel Barrel 70 0 0 0 0 0 0 1 0\r\nShip-Barrel.msh 0 0\r\n"},
        {"ship-barrel.msh", test::makeMesh("Ship-a.mtl")},
        {"ship-a.mtl", "MATERIAL\r\n1.3\r\n"},
        {"ship-gun.ani", ani.data},
        {"info.txt", ""}};
    ModelSet set;
    CHECK(!set.open(test::makePackfile(files)) && set.model().nodes.size() == 3);
    CHECK(set.model().nodes[2].parent == 1 && set.mesh("Ship-Barrel.msh") && set.material("Ship-a.mtl"));
    CHECK(!set.mesh("other.msh") && set.length() == 1 && set.rangeNames() == std::vector<std::string>{"go"});
    // The gun's own place is the node's that stands for it.
    CHECK(near(set.placements(false, 0)[2].position, {5, 0, 0}));
    CHECK(near(set.placements(true, 0.5f)[2].position, {0, 0, 5}) && set.detailLevels() == 1);
    std::vector<std::pair<std::string, std::string>> bad = files;
    bad.erase(bad.begin() + 1);
    CHECK(set.open(test::makePackfile(bad)));
    bad = files;
    bad[2].second = "MESH";
    CHECK(set.open(test::makePackfile(bad)).message.starts_with("ship-barrel.msh"));
    CHECK(set.open(test::makePackfile({{"info.txt", ""}})));
    // Two that stand for each other have no main one.
    CHECK(set.open(test::makePackfile({{"a.mdl", "MODEL\r\n1.6\r\nFile A 0 0 0 0 0 0 a.mdl 0\r\n"}})));
}

} // namespace

static const reluva::test::Suite kSuite("starfighter.unit.models",
                                        {
                                            {"mesh", [](const std::filesystem::path &) { testMesh(); }},
                                            {"material", [](const std::filesystem::path &) { testMaterial(); }},
                                            {"animation", [](const std::filesystem::path &) { testAnimation(); }},
                                            {"model", [](const std::filesystem::path &) { testModel(); }},
                                            {"set", [](const std::filesystem::path &) { testSet(); }},
                                        });
