// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's levels as they're drawn: its numbers, the order things
// are sorted in, a level put together from its files, and pictures of it.

#include "engines/jedi/game_files.h"
#include "engines/jedi/world/fixed_math.h"
#include "engines/jedi/world/renderer.h"
#include "engines/jedi/world/scene.h"
#include "engines/jedi/world/sorting.h"
#include "tests/engines/jedi/install.h"
#include "tests/engines/jedi/levels.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <algorithm>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

void testNumbers(const std::filesystem::path &) {
    CHECK(multiply(-1, kHalf) == -1 && multiply(3 * kOne, kHalf) == kOne + kHalf);
    CHECK(divide(-kOne, 3 * kOne) == -0x5555 && divide(kOne, 0) == 0);
    CHECK(divide(0x4000 * kOne, kHalf) == 0); // too large: what's left in the register it divides from
    CHECK(toWhole(kHalf) == 1 && toWhole(-kHalf) == 0 && toWhole(-kHalf - 1) == -1);
    CHECK(squareRoot(0) == 0 && squareRoot(kOne) == kOne && squareRoot(2 * kOne) == 0x16a09);
    CHECK(sine(0) == 0 && sine(kQuarterTurn) == kOne && sine(3 * kQuarterTurn) == -kOne);
    CHECK(cosine(0) == kOne && cosine(-kFullTurn) == kOne && cosine(kFullTurn / 2) == -kOne);
    CHECK(angleOf(0, kOne) == 0 && angleOf(kOne, 0) == kQuarterTurn && angleOf(0, -kOne) == kFullTurn / 2);
    CHECK((angleOf(-kOne, 0) & (kFullTurn - 1)) == 3 * kQuarterTurn && angleOf(kOne, kOne) == kQuarterTurn / 2);

    // A quarter of a turn takes what's ahead to the right.
    const Vector3 turned = rotation(0, kQuarterTurn, 0) * Vector3{0, 0, kOne};
    CHECK(turned.x == kOne && turned.y == 0 && turned.z == 0);
    const Vector3 length = normalized(Vector3{3 * kOne, 0, 4 * kOne});
    CHECK(std::abs(length.x - divide(3 * kOne, 5 * kOne)) <= 1 && length.y == 0);
    CHECK(normalized(Vector3{}).x == 0);
}

void testSorting(const std::filesystem::path &) {
    struct Item {
        int key;
        int id;
    };
    const auto sorted = [](size_t count, int keys) {
        std::vector<Item> items;
        for (size_t i = 0; i < count; ++i)
            items.push_back({int(i * 37 % 101) % keys, int(i)});
        sortAsOriginal(std::span(items), [](const Item &a, const Item &b) { return a.key > b.key; });
        return items;
    };
    // Each of the ways it has for few and many, with and without equals.
    for (const size_t count : {0, 1, 2, 7, 15, 16, 29, 30, 42, 43, 100}) {
        for (const int keys : {1, 3, 101}) {
            const std::vector<Item> items = sorted(count, keys);
            CHECK(items.size() == count && std::ranges::is_sorted(items, {}, &Item::key));
            std::vector<int> ids;
            for (const Item &item : items)
                ids.push_back(item.id);
            std::ranges::sort(ids);
            CHECK(std::ranges::adjacent_find(ids) == ids.end());
        }
    }
    // The order it leaves equals in shows on the screen, and is the original's own.
    std::string ids;
    for (const Item &item : sorted(16, 3))
        ids += std::to_string(item.id) + " ";
    CHECK(ids == "5 7 11 0 9 1 3 8 10 12 14 2 6 15 4 13 ");
}

/** Puts a level in a folder and loads it. */
Error load(const std::filesystem::path &tmp, const std::vector<Packed> &level, Scene &scene, int difficulty = 1) {
    makeDarkForces(tmp);
    writeBytes(tmp / "DARK.GOB", makeGob(level));
    GameFiles files;
    if (Error err = files.open(tmp))
        return err;
    return loadScene(files, "ONE", difficulty, scene);
}

/** A picture of a level. */
struct Shot {
    Surface screen;

    Shot(const Scene &scene, const Camera &camera) {
        screen.create(kScreenWidth, kScreenHeight, PixelFormat::kCLUT8);
        SceneRenderer(scene).draw(camera, screen);
    }
    int at(int x, int y) const { return screen.pixels[size_t(y) * kScreenWidth + size_t(x)]; }
    /** Its colours down a column, each once for all its rows, and the row each starts at. */
    std::string column(int x) const {
        std::string out;
        for (int y = 0; y < kScreenHeight; ++y)
            if (y == 0 || at(x, y) != at(x, y - 1))
                out += (y == 0 ? "" : " ") + std::to_string(at(x, y)) + "@" + std::to_string(y);
        return out;
    }
    size_t count(int color) const { return size_t(std::ranges::count(screen.pixels, uint8_t(color))); }
};

void testScene(const std::filesystem::path &tmp) {
    Scene scene;
    CHECK(!load(tmp, makeLevel(), scene));
    CHECK(scene.sectors.size() == 2 && scene.objects.size() == 2 && scene.start.sector == 0);
    if (scene.sectors.size() != 2)
        return;
    const SceneWall &opening = scene.sectors[0].walls[1];
    CHECK(opening.parts == (SceneWall::kHasTop | SceneWall::kHasBottom) && opening.length == 128 * kOne);
    CHECK(opening.topHeight == 16 * kOne && opening.bottomHeight == 16 * kOne);
    CHECK(scene.sectors[1].walls[3].parts == 0);

    // A lift that goes up changes the walls on both sides.
    scene.setHeights(0, -4 * kOne, -10 * kOne);
    CHECK(opening.parts == SceneWall::kHasTop && scene.sectors[1].walls[3].parts == SceneWall::kHasBottom);
    CHECK(scene.sectors[1].walls[3].bottomHeight == 16 * kOne);

    CHECK(scene.sectorAt({8 * kOne, -5 * kOne, 8 * kOne}) == 0 &&
          scene.sectorAt({8 * kOne, -5 * kOne, 20 * kOne}) == 1);
    CHECK(scene.sectorAt({8 * kOne, -9 * kOne, 20 * kOne}) == -1); // over its ceiling
    CHECK(scene.sectorAt({17 * kOne, -5 * kOne, 8 * kOne}) == -1);
    scene.moveObject(1, 0);
    CHECK(scene.sectors[1].objects.empty() && scene.sectors[0].objects == std::vector<int>({0, 1}));
    scene.moveObject(1, -1);
    CHECK(scene.sectors[0].objects == std::vector<int>({0}) && scene.objects[1].sector == -1);
}

void testDifficulty(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    const auto lamp = [](int difficulty) {
        return "CLASS: FRAME DATA: 0 X: 4.00 Y: 0.00 Z: 8.00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: " +
               std::to_string(difficulty) + "\n";
    };
    made.objects = lamp(2) + lamp(-2) + lamp(3);
    made.count = 3;
    for (const auto &[difficulty, count] : {std::pair(1, 1), {2, 2}, {3, 2}}) {
        Scene scene;
        CHECK(!load(tmp, makeLevel(made), scene, difficulty) && scene.objects.size() == size_t(2 + count));
    }
}

void testDamaged(const std::filesystem::path &tmp) {
    Scene scene;
    std::vector<Packed> level = makeLevel();
    const auto without = [&level](const std::string &name) {
        std::vector<Packed> rest;
        for (const Packed &file : level)
            if (file.name != name)
                rest.push_back(file);
        return rest;
    };
    CHECK(load(tmp, without("ONE.O"), scene).message.find("ONE.O") != std::string::npos);
    // A picture that's missing is the game's own instead, if there is one.
    CHECK(load(tmp, without("SKY.BM"), scene).message.find("SKY.BM") != std::string::npos);
    level.push_back({"DEFAULT.BM", makeTexture(8, 9)});
    CHECK(!load(tmp, without("SKY.BM"), scene) && Shot(scene, cameraAtStart(scene)).count(9) != 0);

    MadeUpLevel made;
    made.objects = "CLASS: 3D DATA: 1 X: 4.00 Y: 0.00 Z: 8.00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: 1\n";
    made.count = 1;
    CHECK(load(tmp, makeLevel(made), scene).message == "ONE.O: a 3D is number 1 of its list, which is shorter");
}

void testRooms(const std::filesystem::path &tmp) {
    Scene scene;
    CHECK(!load(tmp, makeLevel(), scene));
    const Camera start = cameraAtStart(scene);
    // The eyes are 5.8 up, 14 from the opening and 30 from the wall behind:
    // each height falls on row 100 + 160 * (height + 5.8) / distance.
    const Shot shot(scene, start);
    CHECK(shot.column(200) == "0@0 42@1 44@52 43@76 40@88 41@121 45@143 41@167 0@199");
    // To the left, the near room's own wall.
    CHECK(shot.column(60) == "0@0 42@1 40@48 41@173 0@199");
    // The lamp: 2 by 2 on the far floor, 22 away.
    CHECK(shot.at(160, 120) == kLampPaint && shot.at(153, 120) == kLampPaint && shot.at(150, 120) != kLampPaint);

    // Looking up moves the picture down, and turned about there's a wall.
    Camera camera = start;
    camera.pitch = kFullTurn / 32;
    CHECK(Shot(scene, camera).at(200, 100) == kTopPaint);
    camera = start;
    camera.yaw = kFullTurn / 2;
    CHECK(Shot(scene, camera).at(160, 100) == kWallPaint && Shot(scene, camera).count(kLampPaint) == 0);
    camera.sector = -1;
    CHECK(Shot(scene, camera).count(0) == size_t(kScreenWidth) * kScreenHeight);
}

void testOpenings(const std::filesystem::path &tmp) {
    // A door that's shut: only its upper part, and nothing behind it.
    MadeUpLevel made;
    made.farFloor = made.farCeiling = 0;
    Scene scene;
    CHECK(!load(tmp, makeLevel(made), scene));
    CHECK(Shot(scene, cameraAtStart(scene)).column(200) == "0@0 42@1 44@52 41@167 0@199");

    // A fence whose left half can be seen through, 8 pixels to 1: it goes on
    // from its left end, and hides the lamp where it isn't.
    made = {};
    made.hasFence = true;
    CHECK(!load(tmp, makeLevel(made), scene));
    const Shot fence(scene, cameraAtStart(scene));
    CHECK(fence.at(100, 110) == kWallPaint && fence.at(150, 110) == kFencePaint);
    CHECK(fence.at(157, 120) == kFencePaint && fence.at(163, 120) == kLampPaint);

    // The sky goes on over a wall between two sectors of it.
    made = {};
    made.farFlags = Level::kSectorSky | Level::kSectorJoinsSky;
    CHECK(!load(tmp, makeLevel(made), scene));
    CHECK(Shot(scene, cameraAtStart(scene)).count(kTopPaint) == 0);

    made = {};
    made.hasSign = true;
    CHECK(!load(tmp, makeLevel(made), scene));
    // 8 pixels to 1, it's a unit wide and high, half a unit up.
    CHECK(Shot(scene, cameraAtStart(scene)).column(160).find(" 46@149") != std::string::npos);
}

void testLight(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    made.floorPaint = 8;
    Scene scene;
    CHECK(!load(tmp, makeLevel(made), scene));
    CHECK(Shot(scene, cameraAtStart(scene)).at(160, 190) == kLitPaint); // full light changes nothing
    made.light = 20;
    CHECK(!load(tmp, makeLevel(made), scene));
    CHECK(Shot(scene, cameraAtStart(scene)).at(160, 190) == kLitPaint + 20);
    // It's darker with distance, but no darker than 7 eighths of it.
    for (SceneWall &wall : scene.sectors[0].walls)
        wall.middle.texture = 8;
    Camera camera = cameraAtStart(scene);
    camera.yaw = kFullTurn / 2;
    CHECK(Shot(scene, camera).at(160, 100) == kLitPaint + 20);
    camera.place.z = 15 * kOne + kHalf;
    CHECK(Shot(scene, camera).at(160, 100) == kLitPaint + 20);
    scene.sectors[0].vertices[0].z = scene.sectors[0].vertices[3].z = -200 * kOne;
    CHECK(Shot(scene, camera).at(160, 100) == kLitPaint + 17);
}

void testModels(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    made.objects = "CLASS: 3D DATA: 0 X: 8.00 Y: -5.80 Z: 12.00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: 1\n";
    made.count = 1;
    Scene scene;
    CHECK(!load(tmp, makeLevel(made), scene) && scene.objects.size() == 3);
    if (scene.objects.size() != 3)
        return;
    // Two units wide, ten away: 32 pixels, both edges in.
    const Shot shot(scene, cameraAtStart(scene));
    CHECK(shot.at(160, 100) == kBoxPaint && shot.at(145, 85) == kBoxPaint && shot.at(175, 115) == kBoxPaint);
    CHECK(shot.at(142, 100) != kBoxPaint && shot.at(178, 100) != kBoxPaint);
    // From behind it can't be seen, nor from its edge.
    for (const int yaw : {kFullTurn / 2, kQuarterTurn}) {
        scene.objects[2].turn = rotation(0, yaw, 0);
        CHECK(Shot(scene, cameraAtStart(scene)).count(kBoxPaint) == 0);
    }
    // What stands farther is hidden by it.
    scene.objects[2].turn = {};
    scene.objects[1].place = {8 * kOne, -5 * kOne, 14 * kOne};
    scene.moveObject(1, 0);
    CHECK(Shot(scene, cameraAtStart(scene)).at(160, 97) == kBoxPaint);
    scene.objects[1].place.z = 6 * kOne;
    CHECK(Shot(scene, cameraAtStart(scene)).at(160, 97) == kLampPaint);
}

// How large and how plain the player can have the picture.
void testPlainer(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    made.objects = "CLASS: 3D DATA: 0 X: 8.00 Y: -5.80 Z: 12.00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: 1\n";
    made.count = 1;
    Scene scene;
    CHECK(!load(tmp, makeLevel(made), scene));
    Surface screen;
    for (int size = 0; size <= 9; ++size) {
        constexpr uint8_t kUntouched = 0xee;
        screen.create(kScreenWidth, kScreenHeight, PixelFormat::kCLUT8);
        std::ranges::fill(screen.pixels, kUntouched);
        const Frame frame = frameOfSize(size);
        SceneRenderer renderer(scene);
        renderer.set({frame});
        renderer.draw(cameraAtStart(scene), screen);
        CHECK(size_t(std::ranges::count(screen.pixels, kUntouched)) ==
              screen.pixels.size() - size_t(frame.w * frame.h));
        // The box is as much smaller as the picture is.
        const auto at = [&screen](int x, int y) { return screen.pixels[size_t(y) * kScreenWidth + size_t(x)]; };
        const int half = 16 * frame.w / kScreenWidth;
        CHECK(at(frame.middleX - half + 2, frame.middleY) == kBoxPaint);
        CHECK(at(frame.middleX - half - 2, frame.middleY) != kBoxPaint);
    }
    for (const int step : {2, 4}) {
        SceneRenderer renderer(scene);
        renderer.set({{}, step});
        renderer.draw(cameraAtStart(scene), screen);
        renderer.widenColumns();
        bool areWide = true;
        for (size_t i = 0; i < screen.pixels.size(); ++i)
            areWide = areWide && screen.pixels[i] == screen.pixels[i - i % size_t(step)];
        CHECK(areWide);
    }
}

void testEverywhere(const std::filesystem::path &tmp) {
    // Nothing is drawn out of its place from anywhere, however near a wall
    // or far off, and whichever way it looks.
    MadeUpLevel made;
    made.hasFence = made.hasSign = true;
    made.objects = "CLASS: 3D DATA: 0 X: 5.00 Y: -3.00 Z: 9.00 PCH: 30.00 YAW: 40.00 ROL: 50.00 DIFF: 1\n";
    made.count = 1;
    Scene scene;
    CHECK(!load(tmp, makeLevel(made), scene));
    for (const Fixed x : {0, 1, 5 * kOne, 16 * kOne - 1, 16 * kOne, 30000 * kOne}) {
        for (const Fixed z : {-30000 * kOne, 0, 9 * kOne, 16 * kOne, 16 * kOne + 1, 32 * kOne}) {
            for (int yaw = 0; yaw < kFullTurn; yaw += kFullTurn / 16) {
                const Camera camera = {{x, -5 * kOne, z}, yaw, yaw % 3 * 700 - 700, z < 16 * kOne ? 0 : 1};
                const Shot shot(scene, camera);
                CHECK(shot.count(0) >= size_t(2) * kScreenWidth);
                CHECK(shot.column(yaw % kScreenWidth).starts_with("0@0"));
            }
        }
    }
}

void testDamagedFiles(const std::filesystem::path &tmp) {
    // Whatever can still be read can be drawn.
    MadeUpLevel made;
    made.hasFence = made.hasSign = true;
    made.objects = "CLASS: 3D DATA: 0 X: 5.00 Y: -3.00 Z: 9.00 PCH: 30.00 YAW: 40.00 ROL: 50.00 DIFF: 1\n";
    made.count = 1;
    const std::vector<Packed> level = makeLevel(made);
    int drawn = 0;
    for (size_t i = 0; i < level.size(); ++i) {
        std::vector<Packed> changed = level;
        // A texture without a width, or a height.
        for (const size_t at : {4, 6}) {
            if (!level[i].name.ends_with(".BM"))
                break;
            changed[i].data = level[i].data;
            changed[i].data[at] = 0;
            Scene scene;
            if (!load(tmp, changed, scene))
                (void)Shot(scene, cameraAtStart(scene));
        }
        eachDamaged(level[i].data, 25, [&](const Bytes &data) {
            changed[i].data = data;
            Scene scene;
            if (load(tmp, changed, scene))
                return;
            Camera camera = cameraAtStart(scene);
            camera.sector = std::max(camera.sector, 0);
            for (const int yaw : {0, 1000, kFullTurn / 2}) {
                camera.yaw = yaw;
                (void)Shot(scene, camera);
                ++drawn;
            }
        });
    }
    CHECK(drawn > 0);
}

} // namespace

static const test::Suite kSuite("jedi.unit.world", {{"numbers", testNumbers},
                                                    {"sorting", testSorting},
                                                    {"scene", testScene},
                                                    {"difficulty", testDifficulty},
                                                    {"damaged", testDamaged},
                                                    {"rooms", testRooms},
                                                    {"openings", testOpenings},
                                                    {"light", testLight},
                                                    {"models", testModels},
                                                    {"smaller and plainer", testPlainer},
                                                    {"everywhere", testEverywhere},
                                                    {"damaged files", testDamagedFiles}});
