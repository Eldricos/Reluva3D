// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid's fades, keyboard, clock, title and boxes, on made-up data.

#include "common/random.h"
#include "engines/noid/game/fade.h"
#include "engines/noid/game/session.h"
#include "tests/engines/noid/play.h"
#include "tests/support/test.h"

#include <cstdlib>

using namespace reluva;
using namespace reluva::noid;

namespace {

void testFades(const std::filesystem::path &) {
    const Picture from{kScreenW, kScreenH, std::vector<uint8_t>(size_t(kScreenW * kScreenH), 9)};
    const Picture to{kScreenW, kScreenH, std::vector<uint8_t>(size_t(kScreenW * kScreenH), 6)};
    for (int kind = 0; kind < kDrawnFades; ++kind) {
        uint32_t random = 7;
        Fade fade(FadeKind(kind), to, random);
        Picture screen = from;
        CHECK(fade.stepMicros() > 0 && fade.step(screen) && screen.pixels != to.pixels);
        int steps = 1;
        while (steps < 1000 && fade.step(screen))
            ++steps;
        // All of the new screen, at a pace anyone would wait for.
        const double seconds = steps * fade.stepMicros() / 1e6;
        CHECK(screen.pixels == to.pixels && seconds > 0.5 && seconds < 6);
        CHECK(!fade.step(screen));
    }
    // From the outside in; the bottom comes a step after the top.
    uint32_t random = 7;
    Picture screen = from;
    Fade inward(FadeKind::kRowsInward, to, random);
    inward.step(screen);
    CHECK(screen.at(100, 0) == 6 && screen.at(100, 1) == 9 && screen.at(100, kScreenH - 1) == 9);
    inward.step(screen);
    CHECK(screen.at(100, 1) == 6 && screen.at(100, kScreenH - 1) == 6 && screen.at(100, 100) == 9);
    // Two of them stop at a key.
    CHECK(Fade(FadeKind::kColumnsOutward, to, random).endsOnKey() && !inward.endsOnKey());
}

// All the keys waiting.
std::vector<Command> takeKeys(Console &console) {
    std::vector<Command> keys;
    while (console.hasKey())
        keys.push_back(console.takeKey().command);
    return keys;
}

void testKeys(const std::filesystem::path &) {
    CHECK(commandOf(key::kLeft, 0) == Command::kLeft && commandOf(key::kKp0 + 7, 0) == Command::kJumpLeft);
    CHECK(commandOf('x', keymod::kAlt) == Command::kQuit && commandOf('x', 0) == Command::kOther);
    CHECK(commandOf('r', 0) == Command::kAvoider && commandOf(key::kKpMinus, 0) == Command::kAvoider);
    CHECK(!commandOf(key::kLShift, 0));

    test::NoidPlayer system;
    system.press(100, key::kRight);
    system.press(120, key::kSpace, 1000);
    system.press(3000, '7');
    Console console(system);
    CHECK(!console.open() && system.width() == kScreenW && !system.cursorVisible());
    console.wait(50000);
    CHECK(!console.hasKey() && system.getMillis() == 50);
    console.wait(100000);
    CHECK(takeKeys(console) == (std::vector<Command>{Command::kRight, Command::kJump}));
    // A key held repeats after half a second, 10.9 times a second.
    console.wait(460000);
    CHECK(!console.hasKey());
    console.wait(200000);
    CHECK(takeKeys(console).size() == 3);
    console.wait(1000000);
    const size_t last = takeKeys(console).size();
    CHECK(last == 3 || last == 4);
    console.wait(1000000);
    CHECK(!console.hasKey());
    const KeyPress press = console.takeKey();
    CHECK(press.key == '7' && press.command == Command::kOther && system.getMillis() >= 3000);
    CHECK(system.frames() > 100);
}

void testMostKeys(const std::filesystem::path &) {
    test::NoidPlayer system;
    for (int i = 0; i < 20; ++i)
        system.press(uint64_t(i), key::kRight);
    system.press(30, key::kSpace, 5000);
    system.add(100, EventType::kFocusLost);
    system.add(2000, EventType::kReturnToLauncher);
    Console console(system);
    CHECK(!console.open());
    console.wait(1500000);
    CHECK(takeKeys(console).size() == 15);
    // Leaving ends every wait.
    CHECK(console.takeKey().command == Command::kOther && console.left() && system.getMillis() < 2100);
    console.wait(5000000);
    CHECK(system.getMillis() < 2100);
}

void testClock(const std::filesystem::path &) {
    test::NoidPlayer system;
    Console console(system);
    CHECK(!console.open());
    // Two ticks are 109.85 ms, whatever is spent in between.
    for (int i = 0; i < 100; ++i) {
        system.delayMillis(uint32_t(i % 90));
        console.waitTicks(2);
    }
    CHECK(system.getMillis() >= 10984 && system.getMillis() <= 10987);
    // Time lost isn't caught up with.
    system.delayMillis(5000);
    console.waitTicks(2);
    const uint64_t then = system.getMillis();
    for (int i = 0; i < 10; ++i)
        console.waitTicks(2);
    CHECK(system.getMillis() - then >= 900);
}

using Shown = std::vector<std::pair<uint8_t, uint8_t>>;

bool has(const test::NoidPlayer &system, uint8_t color) {
    for (const auto &[top, middle] : system.shown())
        if (top == color && middle == color)
            return true;
    return false;
}

void testTitle(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    // Left alone, the title comes round again and again.
    test::NoidPlayer system;
    system.add(100000, EventType::kQuit);
    Console console(system);
    CHECK(!console.open());
    Session session(console, data, 1);
    session.run();
    CHECK(system.getMillis() >= 100000 && system.getMillis() < 100100 && !session.playing());
    // Credits, title, and the Noid laughing four times, twice over at least.
    Shown whole;
    for (const auto &corners : system.shown())
        if (corners.first == 2 || corners.first == 3 || corners == std::pair<uint8_t, uint8_t>(4, 4) ||
            corners == std::pair<uint8_t, uint8_t>(4, 5))
            whole.push_back(corners);
    CHECK(std::ranges::count(whole, std::pair<uint8_t, uint8_t>(4, 5)) >= 8);
    CHECK(has(system, 2) && has(system, 3) && has(system, 4));
}

void testPlay(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    test::NoidPlayer system;
    system.press(5000, key::kSpace);  // from the credits
    system.press(6000, key::kSpace);  // from the title
    system.press(14000, key::kRight); // a step
    system.press(15000, key::kLeft);
    system.press(16000, key::kF1);
    system.press(23000, key::kSpace); // which doesn't jump
    system.press(32000, key::kEscape);
    system.press(33000, key::kSpace);
    system.press(40000, 'x');
    system.add(41000, EventType::kReturnToLauncher);
    Console console(system);
    CHECK(!console.open());
    Session session(console, data, 1);
    session.run();
    CHECK(system.getMillis() >= 41000 && system.getMillis() < 41100 && !session.playing());
    CHECK(session.game().floor() == kStreet && session.game().player().animation == kStanding);
    CHECK(session.game().player().x > 150 && session.game().player().x < 200);
    bool box = false;
    for (const auto &[top, middle] : system.shown())
        box = box || (top == 1 && middle == 6);
    CHECK(box && system.shown().back() == (std::pair<uint8_t, uint8_t>(1, 1)));
}

// From a floor on, without the title: what stops the game, and for how long.
void testStops(const std::filesystem::path &) {
    GameData data = test::makeNoidData();
    data.tables.floors[1].phones = {{1, 150, PhoneKind::kKey}};
    data.effects.assign(6, SpeakerSound(2072)); // a second each
    test::NoidPlayer system;
    system.press(8000, 'r');
    system.press(8400, key::kRight); // lost, as the Noid Avoider goes on
    system.press(10000, key::kReturn);
    system.press(18000, key::kSpace); // from the box
    system.press(26000, key::kReturn);
    system.add(50000, EventType::kQuit);
    Console console(system);
    CHECK(!console.open());
    Session session(console, data, 1);
    session.run(1);
    const Status &status = session.game().status();
    CHECK(status.avoiders == 4 && status.keys == 1 && status.lives == 4 && session.game().floor() == 1);
    // Its clock stands still in the meantime: 50 seconds would be nearly two of its minutes.
    CHECK(status.minutes == 29);
    const auto seen = [&](uint8_t top, uint8_t middle) {
        return std::ranges::count(system.shown(), std::pair<uint8_t, uint8_t>(top, middle)) > 0;
    };
    // The box over the floor, and the Noid laughing at the pizza lost.
    CHECK(seen(2, 7) && seen(4, 5) && !has(system, 3));
}

// Once the last pizza is lost there's the box over the floor, and the title again.
void testGameOver(const std::filesystem::path &) {
    GameData data = test::makeNoidData();
    data.tables.floors[2].waves = {{1, false, NoidKind::kWalking, 1, 8}};
    data.tables.floors[2].mostNoids = 1;
    test::NoidPlayer system;
    system.add(200000, EventType::kQuit);
    Console console(system);
    CHECK(!console.open());
    Session session(console, data, 1);
    session.run(2);
    CHECK(session.game().status().lives == 0 && has(system, 3));
    const auto boxes =
        std::ranges::count_if(system.shown(), [](const auto &c) { return c.first == 3 && c.second == 10; });
    CHECK(boxes > 0);
}

void testBorlandDraws(const std::filesystem::path &) {
    // The same seed plays the same fades.
    const GameData data = test::makeNoidData();
    Shown first;
    for (int run = 0; run < 2; ++run) {
        test::NoidPlayer system;
        system.add(60000, EventType::kQuit);
        Console console(system);
        CHECK(!console.open());
        Session(console, data, 5).run();
        if (run)
            CHECK(system.shown() == first);
        first = system.shown();
    }
}

} // namespace

static const test::Suite kSuite("noid.unit.screens", {{"fades", testFades},
                                                      {"keys", testKeys},
                                                      {"most keys", testMostKeys},
                                                      {"clock", testClock},
                                                      {"title", testTitle},
                                                      {"play", testPlay},
                                                      {"stops", testStops},
                                                      {"Game Over", testGameOver},
                                                      {"same seed", testBorlandDraws}});
