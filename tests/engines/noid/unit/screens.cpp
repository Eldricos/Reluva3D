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

// Every fade, from one colour to another.
void checkFades(const Picture &from, const Picture &to) {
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
        CHECK(screen.pixels == to.pixels && seconds > 0.15 && seconds < 6);
        CHECK(!fade.step(screen));
    }
}

void testFades(const std::filesystem::path &) {
    const Picture from{kScreenW, kScreenH, std::vector<uint8_t>(size_t(kScreenW * kScreenH), 9)};
    const Picture to{kScreenW, kScreenH, std::vector<uint8_t>(size_t(kScreenW * kScreenH), 6)};
    checkFades(from, to);
    checkFades({kScreenW, kScreenH, std::vector<uint8_t>(from.pixels.size(), 1), Card::kCga},
               {kScreenW, kScreenH, std::vector<uint8_t>(from.pixels.size(), 2), Card::kCga});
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

void testCgaTitle(const std::filesystem::path &) {
    GameData data = test::makeNoidData();
    drawFor(data, Card::kCga);
    drawFor(data, Card::kCga); // which changes nothing more
    test::NoidPlayer system;
    system.add(60000, EventType::kQuit);
    Console console(system);
    CHECK(!console.open(data.card));
    Session(console, data, 1).run();
    // The credits, black by the table; red before the title, and that in cyan; and the Noid.
    CHECK(has(system, 0) && has(system, 2) && has(system, 1));
    CHECK(std::ranges::count(system.shown(), std::pair<uint8_t, uint8_t>(2, 2)) > 0);
}

// A System that keeps what it was last shown.
class KeepingSystem : public HeadlessSystem {
public:
    Surface last;
    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        last = s;
    }
};

void testHerculesDots(const std::filesystem::path &) {
    KeepingSystem system;
    Console console(system);
    CHECK(!console.open(Card::kHercules) && system.width() == 720);
    // Black, cyan, red and white at the top left; and white in the next row, and at the bottom right.
    for (int x = 0; x < 4; ++x)
        console.screen().at(x, 0) = uint8_t(x);
    console.screen().at(0, 1) = console.screen().at(319, 199) = 3;
    console.wait(1000);
    CHECK(system.last.h == 348 && std::ranges::count(system.last.pixels, 0) == 720 * 348); // not copied yet
    console.refresh();
    console.screen().at(10, 10) = 3; // too late
    console.wait(1000);
    const Surface &s = system.last;
    CHECK(std::vector<uint8_t>(s.row(24) + 40, s.row(24) + 48) == (std::vector<uint8_t>{0, 0, 0, 1, 1, 0, 1, 1}));
    for (const int row : {25, 26, 322, 323}) // odd rows are there twice
        CHECK(row < 30 ? s.row(row)[40] == 1 && s.row(row)[41] == 1 : s.row(row)[678] == 1 && s.row(row)[679] == 1);
    CHECK(std::ranges::count(s.pixels, 1) == 4 + 4 + 4);
}

void testHercules(const std::filesystem::path &) {
    GameData data = test::makeNoidData();
    drawFor(data, Card::kHercules);
    test::NoidPlayer system;
    system.press(5000, key::kSpace);
    system.press(6000, key::kSpace);
    system.press(8000, key::kF1);
    system.press(10000, key::kSpace);
    system.add(12000, EventType::kQuit);
    Console console(system);
    CHECK(!console.open(data.card));
    Session session(console, data, 1);
    uint32_t random = 0;
    system.watch = [&] {
        if (session.playing() && random == 0)
            random = Game(session.game()).random();
        // Nothing fades, so a key at the title is in play at once, and no chance is spent.
        if (system.getMillis() > 6050 && system.getMillis() < 11900)
            CHECK(session.playing());
    };
    session.run();
    uint32_t expected = 1;
    random::borlandRand(expected); // the code; fades would come after it
    CHECK(random == expected);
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

// The computer's box: figures typed, taken back and left off, and the right code and a wrong one.
void testTyping(const std::filesystem::path &) {
    GameData data = test::makeNoidData();
    data.tables.floors[size_t(kLockedDoorFloor)].phones = {{1, 150, PhoneKind::kComputer}};
    data.tables.floors[size_t(kLockedDoorFloor)].doors.shutLeft[size_t(kLockedDoorStorey - 1)] = true;
    const auto type = [&](const std::vector<uint32_t> &keys, const std::vector<uint32_t> &then, bool cheats = false) {
        test::NoidPlayer system;
        system.press(8000, key::kReturn);
        uint64_t at = 16000;
        for (const uint32_t key : keys)
            system.press(at += 200, key);
        if (!then.empty())
            system.press(26000, key::kReturn);
        at = 34000;
        for (const uint32_t key : then)
            system.press(at += 200, key);
        system.add(48000, EventType::kQuit);
        Console console(system, Controls({}, cheats));
        CHECK(!console.open());
        Session session(console, data, 1);
        session.run(kLockedDoorFloor);
        CHECK(std::ranges::count(system.shown(), std::pair<uint8_t, uint8_t>(3, 11)) > 0);
        return std::pair(session.game().status().lives, session.game().status().score);
    };
    uint32_t random = 1;
    const int code = random::borlandRand(random) % 1000;
    const auto figure = [&](int divisor) { return uint32_t(code / divisor % 10); };
    const uint32_t a = '0' + figure(100);
    const uint32_t b = key::kKp0 + figure(10);
    const uint32_t c = '0' + figure(1);
    const uint32_t other = '0' + (figure(1) + 1) % 10;
    constexpr int kFloorScore = 150;
    constexpr int kOpened = kFloorScore + 2500;
    CHECK(type({a, b, c, key::kReturn}, {}) == std::pair(5, kOpened));
    // Only three count, and none before the first can be taken back. Enter waits for three.
    CHECK(type({key::kBackspace, a, 'q', key::kReturn, b, other, key::kBackspace, c, other, key::kKpEnter}, {}) ==
          std::pair(5, kOpened));
    CHECK(type({a, b, other, key::kReturn}, {}) == std::pair(4, kFloorScore));
    CHECK(type({a, b, c, key::kEscape}, {a, b, c, key::kReturn}) == std::pair(5, kOpened));
    CHECK(type({'0', '0', '0', key::kReturn}, {}) == std::pair(4, kFloorScore));
    CHECK(type({'0', '0', '0', key::kReturn}, {}, true) == std::pair(5, kOpened));
}

// From the last door to the title.
void testEnding(const std::filesystem::path &) {
    GameData data = test::makeNoidData();
    data.tables.floors[1].keys = {{160, 150}, {164, 150}, {168, 150}};
    data.tables.floors[1].phones = {{1, 150, PhoneKind::kLastDoor}};
    test::NoidPlayer system;
    system.press(8000, key::kReturn);
    system.press(16000, key::kSpace); // from the box
    system.press(24000, key::kReturn);
    system.press(24500, key::kReturn);
    system.press(70000, key::kSpace); // from the last scene
    system.add(110000, EventType::kQuit);
    Console console(system);
    CHECK(!console.open());
    Session session(console, data, 1);
    session.run(1);
    const Status &status = session.game().status();
    CHECK(status.lives == 0 && status.minutes == 0 && status.seconds == 0 && status.keys == 0);
    CHECK(status.score > 17000);
    // The door opens in two pictures, and the scene has its Game Over beside it, but nobody laughs.
    const Shown expected = {{2, 12}, {2, 13}, {2, 14}, {12, 12}, {12, 10}, {3, 3}};
    size_t found = 0;
    for (const auto &corners : system.shown())
        if (found < expected.size() && corners == expected[found])
            ++found;
    CHECK(found == expected.size());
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
                                                      {"CGA title", testCgaTitle},
                                                      {"Hercules's dots", testHerculesDots},
                                                      {"Hercules", testHercules},
                                                      {"play", testPlay},
                                                      {"stops", testStops},
                                                      {"typing", testTyping},
                                                      {"ending", testEnding},
                                                      {"Game Over", testGameOver},
                                                      {"same seed", testBorlandDraws}});
