// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// QuickTime VR scenes: reading a made-up one, and looking around in it.

#include "engines/ishell/game/cursors.h"
#include "engines/ishell/game/panorama.h"

#include "tests/engines/ishell/scene_writer.h"
#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::ishell;

namespace {

const uint8_t *middle(Panorama &panorama) {
    return panorama.picture()->row(4) + size_t(8) * 4;
}

void testScene(const std::filesystem::path &tmp) {
    ishell::test::writeScene(tmp / "a.scene");
    Scene scene;
    CHECK(!scene.open(tmp / "a.scene"));
    CHECK(scene.width() == 16 && scene.height() == 8 && scene.defaultNode() == 10);
    CHECK(scene.nodes().size() == 2 && !scene.node(11));
    const SceneNode *around = scene.node(10);
    const SceneNode *still = scene.node(20);
    CHECK(around && around->around && around->maxTilt == 38 && around->maxFov == 60 && around->fov == 40);
    CHECK(around && around->hotSpots.size() == 1 && around->hotSpots[0].id == 7);
    CHECK(around && around->hotSpots[0].name == "there" && around->hotSpots[0].toNode == 20);
    CHECK(around && around->hotSpots[0].toPan == 90.0F && !around->hotSpots[0].toTilt);
    CHECK(still && !still->around && still->hotSpots.size() == 1 && still->hotSpots[0].toNode == 0);
    Surface picture;
    Surface hotSpots;
    CHECK(around && !scene.readPictures(*around, picture, hotSpots));
    CHECK(picture.w == 4 && picture.h == 16 && hotSpots.w == 4 && hotSpots.h == 16);
    CHECK(hotSpots.row(3)[0] == 7 && hotSpots.row(4)[0] == 0 && hotSpots.row(12)[0] == 7);
    CHECK(still && !scene.readPictures(*still, picture, hotSpots));
    CHECK(picture.w == 16 && picture.row(7)[1] == 255 && hotSpots.row(7)[15] == 8);

    // One that ends early, and one that's no movie.
    std::filesystem::resize_file(tmp / "a.scene", std::filesystem::file_size(tmp / "a.scene") / 2);
    CHECK(Scene().open(tmp / "a.scene"));
    CHECK(Scene().open(tmp / "none.scene"));
}

void testLooking(const std::filesystem::path &tmp) {
    ishell::test::writeScene(tmp / "b.scene");
    Panorama panorama;
    CHECK(!panorama.open(tmp / "b.scene", 999));
    CHECK(panorama.node() == 10); // there's no 999
    CHECK(middle(panorama)[0] == 0);
    // Rows 2 to 6 of 16 are 45 to 135 degrees.
    panorama.setAngle(0, 90, false);
    CHECK(panorama.idle(0));
    CHECK(middle(panorama)[0] == 255);
    CHECK(!panorama.idle(10));

    // Within the limits: the view is 40 degrees of 76.
    panorama.setAngle(1, 80, false);
    CHECK(std::abs(panorama.view().tilt - 18) < 0.001);
    panorama.setAngle(2, 100, false);
    CHECK(panorama.view().fov == 60 && std::abs(panorama.view().tilt - 8) < 0.001);
    panorama.setAngle(0, -100, true);
    CHECK(panorama.view().pan == 350);
    CHECK(panorama.get(4, 0) == "350.0000" && panorama.get(4, 2) == "60.0000" && panorama.get(2, 2) == "10");

    // The hot spot, by where its picture has it.
    panorama.setAngle(0, 45, false);
    panorama.setAngle(1, 0, false);
    panorama.idle(20);
    CHECK(panorama.hotSpotAt(8, 4) == 7);
    panorama.setHotSpot(7);
    CHECK(panorama.get(3, 1) == "there" && panorama.get(3, 2) == "7");
    panorama.setAngle(0, 180, false);
    panorama.idle(30);
    CHECK(panorama.hotSpotAt(8, 4) == 0);

    CHECK(!panorama.goToNode(20));
    CHECK(panorama.node() == 20 && panorama.hotSpot() == 0);
    CHECK(middle(panorama)[1] == 255 && panorama.hotSpotAt(15, 7) == 8);
    CHECK(!panorama.hasNode(11) && panorama.goToNode(11) && panorama.node() == 20);
    CHECK(!panorama.goToNode(Panorama::kDefaultNode) && panorama.node() == 10);
}

void testTurning(const std::filesystem::path &tmp) {
    ishell::test::writeScene(tmp / "c.scene");
    Panorama panorama;
    CHECK(!panorama.open(tmp / "c.scene", 10));
    // A swing goes the shorter way, past no red, and ends where it was sent.
    panorama.setAngle(0, 10, false);
    panorama.idle(0);
    panorama.setAngle(0, 320, false);
    panorama.swing(0);
    bool red = false;
    int moved = 0;
    for (double now = 0; now < 1500; now += 10) {
        moved += panorama.idle(now) ? 1 : 0;
        red |= middle(panorama)[0] == 255;
    }
    CHECK(!red && moved > 50 && !panorama.idle(1510) && panorama.view().pan == 320);

    // 43.6 degrees take 21 steps, as in the recording: 656 ms, at an even speed.
    panorama.setAngle(0, 0, false);
    panorama.idle(1520);
    panorama.setAngle(0, 43.6, false);
    panorama.swing(1600);
    CHECK(panorama.idle(1600 + 650) && panorama.idle(1600 + 657) && !panorama.idle(1600 + 700));
    panorama.setAngle(0, 320, false);
    panorama.idle(1990);

    // Held to the right of where it was pressed, it keeps turning that way; let go, it stops.
    panorama.press(8, 4, 2000);
    CHECK(panorama.clicked(2010));
    panorama.drag(16, 4);
    CHECK(!panorama.clicked(2010));
    for (double now = 2000; now < 2500; now += 10)
        panorama.idle(now);
    double turned = panorama.view().pan;
    CHECK(turned < 320 && turned > 270);
    // Then as fast as it gets: 8 pixels, less 2, by 0.0086 of 40 degrees.
    for (double now = 2500; now < 2700; now += 10)
        panorama.idle(now);
    const double before = panorama.view().pan;
    for (double now = 2700; now < 2800; now += 10)
        panorama.idle(now);
    turned = panorama.view().pan;
    CHECK(std::abs(before - turned - 0.2064) < 0.001);
    panorama.release();
    panorama.idle(2810);
    CHECK(panorama.view().pan == turned);
    panorama.press(8, 4, 3000);
    CHECK(!panorama.clicked(3600)); // held too long

    panorama.release();
    panorama.zoom(1);
    for (double now = 4000; now < 9000; now += 10)
        panorama.idle(now);
    CHECK(panorama.view().fov == 10);
}

void testPointers(const std::filesystem::path &tmp) {
    ishell::test::writeScene(tmp / "d.scene");
    Panorama panorama;
    CHECK(!panorama.open(tmp / "d.scene", 10));
    panorama.setAngle(0, 180, false); // away from the hot spot
    panorama.idle(0);
    Cursors cursors;
    cursors.load([](const std::string &) {
        return std::optional<std::filesystem::path>();
    }); // a game without pictures of its own
    const auto at = [&](int x, int y) {
        panorama.drag(8 + x, 4 + y);
        const std::string name = panorama.pointer();
        const Cursor *cursor = cursors.find(name, 0);
        CHECK(cursor && !cursor->empty());
        return name;
    };
    CHECK(panorama.pointer() == "scene");
    panorama.press(8, 4, 0);
    CHECK(at(4, 4) == "scene");
    CHECK(at(5, 0) == "sceneRight" && at(-5, 0) == "sceneLeft" && at(0, -5) == "sceneUp" && at(0, 5) == "sceneDown");
    CHECK(at(5, 5) == "sceneDownRight" && at(-5, 5) == "sceneDownLeft");
    CHECK(at(5, -5) == "sceneUpRight" && at(-5, -5) == "sceneUpLeft");
    panorama.setAngle(0, 45, false);
    panorama.idle(0);
    CHECK(at(5, 0) == "sceneOver");
    panorama.setAngle(0, 180, false);
    panorama.setAngle(1, 90, false); // as high as it goes
    panorama.idle(0);
    CHECK(at(0, -5) == "sceneUpStop" && at(5, -5) == "sceneUpRightStop" && at(-5, -5) == "sceneUpLeftStop");
    CHECK(at(0, 5) == "sceneDown" && at(5, 0) == "sceneRight");
    panorama.setAngle(1, -90, false);
    panorama.idle(0);
    CHECK(at(0, 5) == "sceneDownStop" && at(5, 5) == "sceneDownRightStop" && at(-5, 5) == "sceneDownLeftStop");
    CHECK(at(0, -5) == "sceneUp");
    panorama.release();
    CHECK(panorama.pointer() == "scene");
    panorama.setHotSpot(7);
    CHECK(panorama.pointer() == "sceneHand" && cursors.find("sceneHand", 0));
    // Outlined: the tip of the arrow to the left, and beyond it.
    const Cursor *left = cursors.find("sceneLeft", 0);
    CHECK(left && left->pixel(0, 7)[0] == 255 && left->pixel(0, 6)[0] == 0 && left->pixel(0, 6)[3] == 255);
}

} // namespace

static const reluva::test::Suite
    kSuite("ishell.unit.panorama",
           {{"scene", testScene}, {"looking", testLooking}, {"turning", testTurning}, {"pointers", testPointers}});
