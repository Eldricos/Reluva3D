// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech's unit tests: textures, sprites, fonts, courses, models and
// worlds, read, cut short and damaged.
//
//   reluva-tests lithtech.unit.formats

#include "engines/lithtech/formats/font.h"
#include "engines/lithtech/formats/model.h"
#include "engines/lithtech/formats/texture.h"
#include "engines/lithtech/formats/world.h"

#include "tests/engines/lithtech/made_up_formats.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <cmath>
#include <functional>

using namespace reluva;
using namespace reluva::lithtech;

namespace {

bool near(const Vec3 &v, float x, float y, float z) {
    return std::abs(v[0] - x) < 0.001f && std::abs(v[1] - y) < 0.001f && std::abs(v[2] - z) < 0.001f;
}

// Cut short anywhere, or with a byte too many, `read` refuses the file;
// damaged, it may read it, but comes to no harm.
void checkRefuses(const std::vector<uint8_t> &file, const std::function<Error(const std::vector<uint8_t> &)> &read) {
    CHECK(!read(file));
    for (size_t size = 0; size < file.size(); ++size)
        if (!read({file.begin(), file.begin() + std::ptrdiff_t(size)}))
            return test::fail("read when cut to " + std::to_string(size) + " bytes");
    std::vector<uint8_t> longer = file;
    longer.push_back(0);
    CHECK(read(longer));
    test::eachDamaged(file, 4000, [&](const std::vector<uint8_t> &damaged) { (void)read(damaged); });
}

void testTexture(const std::filesystem::path &) {
    Texture t;
    CHECK(!readTexture(test::makeTexture(false), t));
    CHECK(t.kind == 8 && t.flags == 0x208 && !t.alpha);
    CHECK(t.sizes[0].w == 16 && t.sizes[0].h == 8 && t.sizes[3].w == 2 && t.sizes[3].h == 1);
    const std::vector<uint8_t> start(t.sizes[0].rgba.begin(), t.sizes[0].rgba.begin() + 8);
    CHECK(start == std::vector<uint8_t>({40, 50, 60, 255, 10, 20, 30, 255}));
    CHECK(!readTexture(test::makeTexture(true), t));
    // The first pixel is in the low half of its byte.
    CHECK(t.alpha && t.sizes[0].rgba[3] == 5 * 17 && t.sizes[0].rgba[7] == 10 * 17 && t.sizes[0].rgba[11] == 255);
    checkRefuses(test::makeTexture(true), [&](const auto &data) { return readTexture(data, t); });
}

void testSprite(const std::filesystem::path &) {
    Sprite s;
    CHECK(!readSprite(test::makeSprite(), s));
    CHECK(s.rate == 5 && s.textures == std::vector<std::string>({"Art\\one.dtx", "Art\\two.dtx"}));
    checkRefuses(test::makeSprite(), [&](const auto &data) { return readSprite(data, s); });
}

void testFont(const std::filesystem::path &) {
    Font f;
    CHECK(!readFont(test::makeFont(), f));
    CHECK(f.picture == "letters.pcx" && f.clear == 3 && f.space == 5 && f.height == 2);
    CHECK(f.letters['B'].x == 2 && f.letters['B'].width == 1);
    CHECK(f.width("AB A") == 2 + 1 + 5 + 2);
    checkRefuses(test::makeFont(), [&](const auto &data) { return readFont(data, f); });
}

void testCourse(const std::filesystem::path &) {
    std::vector<CourseValue> values;
    CHECK(!readCourse(test::makeCourse(), values));
    CHECK(values.size() == 2 && values[0].name == "name" && values[0].value == "Made Up A" &&
          values[1].name == "unlock_val" && values[1].value == "0.5");
    CHECK(readCourse({}, values) && readCourse(test::toBytes("name = \"x\"\n"), values) && values.empty());
    CHECK(readCourse(test::toBytes("[Course Info]\nname\n"), values));
}

void testModel(const std::filesystem::path &) {
    Model m;
    CHECK(!readModel(test::makeModel(), m));
    CHECK(m.command == "a command" && m.vertices.size() == 4 && m.wholeVertices == 3 && m.triangles.size() == 1);
    CHECK(m.simpler == std::vector<uint16_t>({1}) && m.vertices[3].joins[1] == 1);
    CHECK(m.nodes.size() == 2 && m.nodes[1].name == "arm" && m.nodes[1].parent == 0 && m.nodes[1].moved.size() == 1);
    CHECK(m.animations.size() == 2 && m.animations[1].name == "turn" && m.animations[1].length == 1000);
    CHECK(m.animations[1].size == Vec3({4, 5, 6}));

    // At rest: the second node 10 along x from the first.
    std::vector<PosedVertex> at = poseModel(m, 0, 12345);
    CHECK(near(at[0].at, 10, 0, 0) && near(at[1].at, 11, 0, 0) && near(at[2].at, 10, 1, 0));
    CHECK(near(at[0].normal, 0, 0, 1));
    // Halfway: a quarter turned about y, and the moved corner halfway up.
    at = poseModel(m, 1, 500);
    CHECK(near(at[1].at, 10, 0, -1) && near(at[2].at, 10, 3, 0) && near(at[0].normal, 1, 0, 0));
    // It goes round.
    at = poseModel(m, 1, 3000);
    CHECK(near(at[1].at, 11, 0, 0) && near(at[2].at, 10, 2, 0));

    checkRefuses(test::makeModel(), [&](const auto &data) {
        Error err = readModel(data, m);
        if (!err)
            for (size_t i = 0; i < m.animations.size(); ++i)
                CHECK(poseModel(m, i, 700).size() == m.vertices.size());
        return err;
    });
}

void testWorld(const std::filesystem::path &) {
    World w;
    CHECK(!readWorld(test::makeWorld(), w));
    CHECK(w.info == "a note" && w.objects.size() == 6 && w.parts.size() == 3);
    const WorldObject &tree = w.objects[5];
    CHECK(tree.type == "CModelDeco" && tree.text("model_name") == "tree.abc" && tree.number("scale") == 2);
    CHECK(tree.vector("Pos") == Vec3({5, 0, 5}) && tree.number("none", 7) == 7 && tree.text("none").empty());
    CHECK(w.objects[0].number("Default Position") == 1);
    const WorldPart &ground = w.parts[0];
    CHECK(ground.name.empty() && ground.textures == std::vector<std::string>({"ground.dtx"}));
    CHECK(ground.points.size() == 4 && ground.nodes == 1 && ground.leaves == 2 && ground.planes[0].normal[1] == 1);
    CHECK(ground.surfaces[0].flags == 0x81 && ground.surfaces[0].effect == "pan" &&
          ground.surfaces[0].effectValue == "8 0");
    const WorldPolygon &square = ground.polygons[0];
    CHECK(square.corners.size() == 4 && square.joined.size() == 4 && square.corners[2].point == 2 &&
          square.corners[2].light.b == 3);
    CHECK(square.lightWidth == 2 && square.light == std::vector<uint16_t>({0xf800, 0x07e0, 0x001f, 0xffff}));
    const Color green = lightColour(square.light[1]);
    CHECK(green.r == 0 && green.g == 255 && green.b == 0);
    CHECK(w.parts[1].name == "sky" && w.parts[1].polygons[0].light.empty() && w.high == Vec3({20, 50, 20}));
    checkRefuses(test::makeWorld(), [&](const auto &data) { return readWorld(data, w); });
}

} // namespace

static const reluva::test::Suite kSuite("lithtech.unit.formats", {
                                                                     {"texture", testTexture},
                                                                     {"sprite", testSprite},
                                                                     {"font", testFont},
                                                                     {"course", testCourse},
                                                                     {"model", testModel},
                                                                     {"world", testWorld},
                                                                 });
