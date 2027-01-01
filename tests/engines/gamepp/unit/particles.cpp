// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Particles: how many come and where, how they move and change from one
// stage to the next, what's drawn of them, and the scripts' commands.
//
//   reluva-tests gamepp.unit.particles

#include "engines/gamepp/commands/particles.h"
#include "engines/gamepp/game_files.h"
#include "engines/gamepp/world/emitter.h"
#include "engines/gamepp/world/weather.h"

#include "tests/engines/gamepp/scripts.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <random>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

constexpr int kStage = 20;
constexpr uint32_t kWhite = 0xff7f7f7f;

bool near(float a, float b) {
    return std::fabs(a - b) < 0.001f;
}

struct Made {
    GameFiles files;
    Scene scene{files};
    EmitterChance chance;
    Emitter emitter;

    explicit Made(float rate) {
        emitter.start(rate);
        emitter.setStage(kStage);
        emitter.addPicture("ad_one.bmp", {0, 0, 0.5f, 1});
        emitter.addPicture("two.bmp", {0, 0, 1, 1});
    }
    /** A white one that lasts, and moves to the right. */
    Emitter::Stage &stage(int32_t number, int32_t life, float speed) {
        Emitter::Stage &s = *emitter.newStage(number);
        s.life = life;
        s.velocity.middle = {speed, 0, 0};
        s.colours = {kWhite, kWhite};
        return s;
    }
    const std::vector<SceneBatch> &draw(float part = 0) {
        scene.clearDrawn();
        emitter.draw(scene, part);
        return scene.stage(kStage).drawn;
    }
    /** The middle of one that's drawn. */
    float across(size_t which, float part = 0) {
        const std::vector<SceneVertex> &v = draw(part).at(0).vertices;
        return (v.at(which * 6).place[0] + v.at(which * 6 + 5).place[0]) / 2;
    }
};

void testComing(const std::filesystem::path &) {
    Made made(2.5f);
    made.stage(0, 10, 0);
    // The half that's left counts for the next, and they're spread along the way from the last place.
    made.emitter.emit(made.chance, 0, {10, 0, 0}, true);
    CHECK(made.emitter.count() == 2 && near(made.across(0), 10) && near(made.across(1), 10));
    made.emitter.emit(made.chance, 0, {40, 0, 0}, true);
    CHECK(made.emitter.count() == 5 && near(made.across(2), 20) && near(made.across(4), 40));
    made.emitter.emit(made.chance, 0, {70, 0, 0}, false);
    CHECK(made.emitter.count() == 7 && near(made.across(5), 70));
    made.emitter.emit(made.chance, 3, {70, 0, 0}, false); // no such stage
    CHECK(made.emitter.count() == 7);
    // Room comes 64 at a time, once for each command, up to 256.
    Made many(1000);
    many.stage(0, 10, 0);
    for (const size_t count : {64u, 128u, 192u, 256u, 256u}) {
        many.emitter.emit(many.chance, 0, {}, false);
        CHECK(many.emitter.count() == count);
    }
}

void testMoving(const std::filesystem::path &) {
    Made made(1);
    Emitter::Stage &s = made.stage(0, 4, 2);
    s.acceleration.middle = {1, 0, 0};
    s.fastest = {3.5f, 10, 10};
    s.size.middle = 1;
    s.growth.middle = 1;
    made.emitter.emit(made.chance, 0, {100, 0, 0}, false);
    // It's a step on as it comes, seen from where it came.
    CHECK(near(made.across(0), 100) && near(made.across(0, 0.5f), 101));
    made.emitter.update(made.chance);
    CHECK(near(made.across(0), 102) && near(made.across(0, 0.5f), 103.5f)); // 3 a frame now
    made.emitter.update(made.chance);
    CHECK(near(made.across(0, 0.5f), 106.75f)); // no faster than 3.5
    const std::vector<SceneVertex> &v = made.draw().at(0).vertices;
    // Its size is from its middle to its side, less for being 4/3 nearer.
    CHECK(near(v[1].place[0] - v[0].place[0], 4 * (1 - 4 / 3.0f / 105)));
    made.emitter.update(made.chance);
    CHECK(made.emitter.count() == 1);
    made.emitter.update(made.chance);
    CHECK(made.emitter.count() == 0);
}

void testStages(const std::filesystem::path &) {
    Made made(1);
    made.stage(0, 2, 1).next = 1;
    Emitter::Stage &after = made.stage(1, 3, 1);
    after.becomes = 3;
    after.keepsVelocity = true;
    made.emitter.emit(made.chance, 0, {}, false);
    made.emitter.update(made.chance);
    CHECK(made.emitter.count() == 1);
    // The first goes on, at its speed and the new one, with two more like it.
    made.emitter.update(made.chance);
    CHECK(made.emitter.count() == 3 && near(made.across(0), 2) && near(made.across(0, 1), 4) &&
          near(made.across(1, 1), 2));
    for (int i = 0; i < 3; ++i)
        made.emitter.update(made.chance);
    CHECK(made.emitter.count() == 0);

    // One that leaves others behind it.
    Made flare(1);
    Emitter::Stage &s = flare.stage(0, 3, 1);
    s.trail = 1;
    s.trails = 2;
    flare.stage(1, 10, 0);
    flare.emitter.emit(flare.chance, 0, {}, false);
    flare.emitter.update(flare.chance);
    flare.emitter.update(flare.chance);
    CHECK(flare.emitter.count() == 5);
    flare.emitter.update(flare.chance);
    CHECK(flare.emitter.count() == 4);
}

void testLooks(const std::filesystem::path &) {
    Made made(1);
    Emitter::Stage &s = made.stage(0, 4, 0);
    s.colours = {0xff00007f, 0x00007f00}; // red to green, and to nothing
    s.pictures = {0, 2};
    made.emitter.emit(made.chance, 0, {}, false);
    const SceneBatch first = made.draw().at(0);
    CHECK(first.texture == "ad_one.bmp" && first.blended && first.adds && first.vertices.size() == 6);
    CHECK((first.vertices[0].colour == SceneColour{1, 0, 0, 1}));
    CHECK(
        (first.vertices[0].uv == std::array<float, 2>{0, 0} && first.vertices[5].uv == std::array<float, 2>{0.5f, 1}));
    made.emitter.update(made.chance);
    made.emitter.update(made.chance);
    const SceneBatch half = made.draw().at(0);
    CHECK(half.texture == "two.bmp" && !half.adds);
    CHECK(near(half.vertices[0].colour[1], 63.0f / 127) && near(half.vertices[0].colour[3], 127.0f / 255));
    made.emitter.show(false);
    CHECK(made.draw().empty());
}

void testAlong(const std::filesystem::path &) {
    Made made(20);
    made.stage(0, 10, 0);
    made.emitter.emitAlong(made.chance, 0, {10, 0, 0}, {50, 0, 0});
    CHECK(made.emitter.count() == 20);
    float least = 50;
    float most = 10;
    for (size_t i = 0; i < 20; ++i) {
        least = std::min(least, made.across(i));
        most = std::max(most, made.across(i));
    }
    CHECK(least >= 10 && least < 25 && most <= 50 && most > 35);
}

void testWeather(const std::filesystem::path &) {
    const GameFiles files;
    Scene scene(files);
    std::mt19937 generator;
    Weather w;
    w.setPicture("a2_snow.bmp");
    w.setStage(kStage);
    w.setSize(2);
    w.start(100);
    w.setCount(generator, 50);
    w.setVelocity({0, -30, 0}, 0);
    const auto heights = [&](float part, float eye) {
        scene.stage(kStage).camera.place = {0, eye, 0};
        scene.clearDrawn();
        w.draw(scene, part);
        std::vector<float> out;
        const std::vector<SceneBatch> &drawn = scene.stage(kStage).drawn;
        for (size_t i = 0; !drawn.empty() && i < drawn[0].vertices.size(); i += 6)
            out.push_back((drawn[0].vertices[i].place[1] + drawn[0].vertices[i + 5].place[1]) / 2);
        return out;
    };
    const std::vector<float> before = heights(0, 0);
    w.update();
    const std::vector<float> after = heights(1, 0);
    const std::vector<float> higher = heights(1, 500);
    CHECK(before.size() == 50 && after.size() == 50 && higher.size() == 50);
    size_t round = 0;
    for (size_t i = 0; i < 50; ++i) {
        const float fell = before[i] - after[i];
        CHECK(near(fell, 30) || near(fell, 30 - 200));
        round += fell < 0;
        // All round the camera, wherever that is.
        CHECK(after[i] >= -100 && after[i] <= 100 && higher[i] >= 400 && higher[i] <= 600);
    }
    CHECK(round > 0);
    w.setCount(generator, 5);
    CHECK(heights(0, 0).size() == 5);
    w.show(false);
    CHECK(heights(0, 0).empty());
}

void testCommands(const std::filesystem::path &dir) {
    constexpr uint32_t kEmitter = 0x1ca;
    const GameFiles files;
    Scene scene(files);
    constexpr uint32_t kPicture = 0x31b;
    MadeUpScript s;
    s.names = {{"Smoke", kStructure, kEmitter},
               {"Place", kStructure, kVector},
               {"Black", kResource, kPicture},
               {"Whole", kStructure, kRect}};
    s.structures = {{"Smoke", kEmitter}, {"Place", kVector}, {"Whole", kRect}};
    // Black's offset is White's place.
    s.resources = {{"White", kPicture, "white.tga", 1}, {"Black", kPicture, "black.tga", 0}};
    const auto command = [](uint32_t which, std::initializer_list<Words> words) {
        return MadeUpLine{kEmitter, join({operation(0, which), structure(0), join(words)})};
    };
    s.messages = {{{},
                   {"Begin",
                    {{kSet, join({structure(0), operation(kEmitter, 0x10a), number(24.0f), operation(kEmitter, 0xa)})},
                     command(0xa, {part(kResource, 2), structure(3)}),
                     command(0x14, {number(kStage)}),
                     command(0x32, {number(0), number(-1), number(2), number(0), number(1)})}}},
                  {{}, {"Emit", {command(0x69, {number(0), structure(1)})}}},
                  {{}, {"Update", {{kSet, join({structure(0), operation(kEmitter, 0x114)})}}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    ParticleCommands particles(*w.machine, scene);
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    // 24 a second are 3 a frame.
    CHECK(w.machine->call(o, "Begin") && w.machine->call(o, "Emit") && particles.count() == 3);
    particles.clearUnused();
    particles.draw();
    CHECK(scene.stage(kStage).drawn.size() == 1 && scene.stage(kStage).drawn[0].texture == "white.tga");
    CHECK(w.machine->call(o, "Update") && particles.count() == 3);
    CHECK(w.machine->call(o, "Update") && particles.count() == 0);
    CHECK(w.machine->call(o, "Emit") && particles.count() == 3 && w.machine->unsupported().empty());
    o.data[o.is->slot(kStructure, kEmitter, "Smoke")->offset] = 0;
    particles.clearUnused();
    CHECK(particles.count() == 0);
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.particles", {{"coming", testComing},
                                                                  {"moving", testMoving},
                                                                  {"stages", testStages},
                                                                  {"looks", testLooks},
                                                                  {"along a line", testAlong},
                                                                  {"weather", testWeather},
                                                                  {"commands", testCommands}});
