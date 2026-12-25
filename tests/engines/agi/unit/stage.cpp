// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: the figures on a picture, how they move and what stops
// them.

#include "engines/agi/game/stage.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

constexpr uint8_t kDone = 40; // a flag

/** A view whose loops have some cels each, all of one size and colour. */
std::shared_ptr<const View> makeView(size_t loops, size_t cels, int width = 4, int height = 3) {
    View view;
    const Cel cel{width, height, 0, false, std::vector<uint8_t>(size_t(width) * size_t(height), 4)};
    view.loops.assign(loops, {std::vector<Cel>(cels, cel)});
    return std::make_shared<const View>(view);
}

/** A stage with some figures of one view, standing apart, on a picture. */
struct Scene {
    explicit Scene(const Picture &picture = {}, size_t figures = 3) : dice(1), stage(state, dice, screen) {
        stage.setFigures(figures);
        stage.clear();
        stage.drawPicture(picture);
        stage.showPicture();
        for (uint8_t i = 0; i < figures; ++i) {
            Figure &figure = stage.figure(i);
            stage.animate(figure);
            stage.position(figure, 20 + 40 * i, 100);
            stage.setView(figure, 1, makeView(4, 3));
            stage.draw(figure);
        }
    }

    /** Some cycles, with nothing done by a script. */
    void run(int cycles) {
        for (int i = 0; i < cycles; ++i) {
            stage.steer();
            stage.step();
        }
    }
    bool isAt(uint8_t number, int x, int y) {
        const Figure &figure = stage.figure(number);
        return figure.x == x && figure.y == y;
    }

    State state;
    Dice dice;
    Screen screen;
    Stage stage;
};

/** A picture with a line down it of one kind of ground, at x = 60. */
Picture groundLine(uint8_t mark) {
    Picture picture;
    picture.steps = {{PictureOp::kPriority, mark, {}, {}}, {PictureOp::kLines, 0, {{60, 0}, {60, 167}}, {}}};
    return picture;
}

void testWalking() {
    Scene scene;
    Figure &figure = scene.stage.figure(1);
    figure.direction = 3;
    scene.run(5);
    CHECK(scene.isAt(1, 65, 100) && scene.isAt(0, 20, 100));
    figure.direction = 8;
    figure.stepSize = 2;
    scene.run(2);
    CHECK(scene.isAt(1, 61, 96) && figure.loop == 1);
    // A step only every third cycle.
    figure.direction = 5;
    figure.stepTime = figure.stepsLeft = 3;
    scene.run(2);
    CHECK(scene.isAt(1, 61, 96));
    scene.run(1);
    CHECK(scene.isAt(1, 61, 98) && figure.loop == 2);
}

void testEdges() {
    Scene scene;
    Figure &player = scene.stage.figure(0);
    Figure &other = scene.stage.figure(1);
    scene.stage.position(player, 1, 100);
    player.direction = 7;
    scene.run(1);
    CHECK(scene.isAt(0, 0, 100) && scene.state.variables[variable::kPlayerEdge] == edge::kNone);
    scene.run(1);
    CHECK(scene.isAt(0, 0, 100) && scene.state.variables[variable::kPlayerEdge] == edge::kLeft);
    player.direction = 0;
    scene.stage.position(other, 80, 38);
    other.direction = 1;
    scene.run(2);
    CHECK(scene.isAt(1, 80, 37) && scene.state.variables[variable::kEdgeFigure] == 1);
    CHECK(scene.state.variables[variable::kFigureEdge] == edge::kTop);
    other.flags |= kIgnoresHorizon;
    scene.run(1);
    CHECK(scene.isAt(1, 80, 36) && scene.state.variables[variable::kEdgeFigure] == 0);

    // The next room is entered from the other side.
    scene.stage.enter(edge::kRight);
    CHECK(player.x == 0);
    scene.stage.enter(edge::kLeft);
    CHECK(player.x == 156);
    scene.stage.enter(edge::kTop);
    CHECK(player.y == 167);
    scene.stage.enter(edge::kBottom);
    CHECK(player.y == 37);
}

/** Where a figure stops that walks right from x = 20 towards a line at 60. */
int stopsAt(uint8_t mark, uint16_t flags) {
    Scene scene(groundLine(mark), 1);
    Figure &figure = scene.stage.figure(0);
    figure.flags |= flags;
    figure.direction = 3;
    scene.run(60);
    return figure.x;
}

void testGround() {
    CHECK(stopsAt(0, 0) == 56 && stopsAt(0, kIgnoresBlocks) == 56);
    CHECK(stopsAt(1, 0) == 56 && stopsAt(1, kIgnoresBlocks) == 80);
    CHECK(stopsAt(2, 0) == 80);

    Scene scene(groundLine(2), 1);
    scene.stage.position(scene.stage.figure(0), 58, 100);
    scene.run(1);
    CHECK(scene.state.flags[flag::kOnSignal] && !scene.state.flags[flag::kOnWater]);
}

void testBumping() {
    Scene scene;
    Figure &figure = scene.stage.figure(0);
    figure.direction = 3;
    scene.run(40);
    CHECK(scene.isAt(0, 55, 100) && figure.has(kStuck));
    figure.flags |= kIgnoresObjects;
    scene.run(5);
    CHECK(scene.isAt(0, 60, 100) && !figure.has(kStuck));
}

void testBlock() {
    Scene scene;
    scene.stage.setBlock({30, 90, 50, 110});
    Figure &figure = scene.stage.figure(0);
    figure.direction = 3;
    scene.state.variables[variable::kDirection] = 3;
    scene.run(20);
    CHECK(scene.isAt(0, 30, 100) && figure.has(kBlocked) && scene.state.variables[variable::kDirection] == 0);
    scene.stage.setBlock({});
    figure.direction = 3;
    scene.run(1);
    CHECK(scene.isAt(0, 31, 100) && !figure.has(kBlocked));
}

void testMoving() {
    Scene scene;
    Figure &figure = scene.stage.figure(1);
    scene.state.flags[kDone] = true;
    scene.stage.moveTo(figure, 70, 105, 2, kDone);
    CHECK(figure.motion == Motion::kMoveTo && figure.stepSize == 2 && !scene.state.flags[kDone]);
    scene.run(5);
    CHECK(scene.isAt(1, 70, 104) && !scene.state.flags[kDone]);
    scene.run(1);
    CHECK(scene.isAt(1, 70, 104) && scene.state.flags[kDone]);
    CHECK(figure.motion == Motion::kNormal && figure.stepSize == 1 && figure.direction == 0);

    // The player gets control back when they're there.
    scene.stage.moveTo(scene.stage.figure(0), 22, 100, 0, kDone);
    CHECK(!scene.state.playerControl && scene.state.variables[variable::kDirection] == 3);
    scene.run(3);
    CHECK(scene.state.playerControl && scene.isAt(0, 22, 100));
}

void testFollowing() {
    Scene scene;
    Figure &figure = scene.stage.figure(1);
    scene.stage.follow(figure, 10, kDone);
    scene.run(40);
    CHECK(scene.state.flags[kDone] && figure.motion == Motion::kNormal && scene.isAt(1, 29, 100));
    CHECK(scene.stage.distance(figure, scene.stage.figure(0)) == 9);
    scene.stage.erase(figure);
    CHECK(scene.stage.distance(figure, scene.stage.figure(0)) == 255);
}

void testWandering() {
    Scene scene;
    Figure &figure = scene.stage.figure(1);
    scene.stage.wander(figure);
    scene.run(200);
    CHECK(!scene.isAt(1, 60, 100) && figure.motion == Motion::kWander && scene.state.fault.empty());
    CHECK(figure.x >= 0 && figure.x <= 156 && figure.y > 36 && figure.y < 168);
}

void testCels() {
    Scene scene;
    Figure &figure = scene.stage.figure(1);
    // The first change of cel after it's drawn, and then round.
    scene.run(2);
    CHECK(figure.cel == 2);
    scene.run(2);
    CHECK(figure.cel == 1);
    scene.stage.setCel(figure, 0);
    scene.stage.playLoop(figure, Cycling::kToLast, kDone);
    scene.run(2);
    CHECK(figure.cel == 1 && !scene.state.flags[kDone]);
    scene.run(1);
    CHECK(figure.cel == 2 && scene.state.flags[kDone] && !figure.has(kCycling));
    scene.stage.playLoop(figure, Cycling::kToFirst, kDone);
    figure.celTime = figure.celsLeft = 2;
    scene.run(6);
    CHECK(figure.cel == 0 && scene.state.flags[kDone]);
}

void testShown() {
    Scene scene({}, 2);
    constexpr uint8_t kRed = 4;
    constexpr uint8_t kWhite = 15;
    const auto pixel = [&](int x, int y) { return scene.screen.surface().row(y)[x * 2]; };
    CHECK(pixel(20, 100) == kRed && pixel(23, 98) == kRed && pixel(24, 100) == kWhite && pixel(20, 97) == kWhite);
    // One that isn't updated stays, though it's moved, until all is drawn again.
    scene.stage.setUpdated(scene.stage.figure(0), false);
    scene.stage.figure(0).x = 30;
    scene.stage.figure(1).direction = 3;
    scene.run(1);
    CHECK(pixel(20, 100) == kRed && pixel(30, 100) == kWhite && pixel(60, 100) == kWhite && pixel(64, 100) == kRed);
    scene.stage.forceUpdate();
    CHECK(pixel(20, 100) == kWhite && pixel(30, 100) == kRed);
    scene.stage.erase(scene.stage.figure(0));
    CHECK(pixel(30, 100) == kWhite);
}

void testFaults() {
    Scene scene;
    scene.stage.setLoop(scene.stage.figure(1), 9);
    CHECK(scene.state.fault == "Figure 1 is given loop 9, which view 1 hasn't.");
    scene.stage.figure(200);
    CHECK(scene.state.fault == "Figure 1 is given loop 9, which view 1 hasn't.");
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.stage",
                                        {
                                            {"walking", [](const std::filesystem::path &) { testWalking(); }},
                                            {"edges", [](const std::filesystem::path &) { testEdges(); }},
                                            {"ground", [](const std::filesystem::path &) { testGround(); }},
                                            {"bumping", [](const std::filesystem::path &) { testBumping(); }},
                                            {"block", [](const std::filesystem::path &) { testBlock(); }},
                                            {"moving", [](const std::filesystem::path &) { testMoving(); }},
                                            {"following", [](const std::filesystem::path &) { testFollowing(); }},
                                            {"wandering", [](const std::filesystem::path &) { testWandering(); }},
                                            {"cels", [](const std::filesystem::path &) { testCels(); }},
                                            {"shown", [](const std::filesystem::path &) { testShown(); }},
                                            {"faults", [](const std::filesystem::path &) { testFaults(); }},
                                        });
