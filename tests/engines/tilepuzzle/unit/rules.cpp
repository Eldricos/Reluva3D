// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's rules (docs/engines/tilepuzzle/systems/rules.md), one small
// level each.

#include "tests/engines/tilepuzzle/pictures.h"

using namespace reluva;
using namespace reluva::tilepuzzle;
using test::hold;
using test::levelOf;
using test::playerAt;
using test::walk;

namespace {

constexpr Direction kUp = Direction::kUp;
constexpr Direction kRight = Direction::kRight;
constexpr Direction kDown = Direction::kDown;
constexpr Direction kLeft = Direction::kLeft;
constexpr Direction kStill = Direction::kNone;

void testWalking() {
    World world(levelOf({"#####", "#@..#", "#####"}));
    CHECK(world.ready());
    world.tick(kRight);
    // It's in the next cell from the start, but only just on the way.
    CHECK(playerAt(world, 2, 1) && world.player().left == kWalkTicks - 1 && !world.ready());
    hold(world, kStill, kWalkTicks - 1);
    CHECK(world.ready());
    walk(world, kRight, 3);
    CHECK(playerAt(world, 3, 1) && world.player().facing == kRight);
    walk(world, kUp);
    CHECK(playerAt(world, 3, 1) && world.player().facing == kUp);
}

void testGemsAndExit() {
    World world(levelOf({"#####", "#*@X#", "#####"}));
    CHECK(world.gemsLeft() == 1 && !world.exitOpen());
    walk(world, kRight);
    CHECK(playerAt(world, 2, 1));
    walk(world, kLeft);
    CHECK(world.exitOpen() && world.item(1, 1) == ThingKind::kNone);
    CHECK(world.happened() == (happening::kGem | happening::kExitOpened));
    walk(world, kRight, 2);
    CHECK(world.status() == Status::kWon && world.happened() == happening::kWon);
    const int ticks = world.ticks();
    world.tick(kLeft);
    CHECK(world.ticks() == ticks && world.happened() == 0);

    // Fewer gems than there are, or more.
    Level level = levelOf({"#####", "#*@X#", "#####"});
    level.gemsNeeded = 0;
    CHECK(World(level).exitOpen());
    level.gemsNeeded = 2;
    CHECK(World(level).gemsLeft() == 2);
}

void testDoors() {
    World world(levelOf({"#######", "#@RrrB#", "#######"}));
    walk(world, kRight, 2);
    CHECK(playerAt(world, 3, 1) && world.keys(0) == 0 && world.ground(3, 1) == Ground::kFloor);
    walk(world, kRight);
    CHECK(playerAt(world, 3, 1)); // the one key opened the one door
}

void testBoulders() {
    World world(levelOf({"########", "#@O.O..#", "########"}));
    walk(world, kRight);
    CHECK(playerAt(world, 2, 1) && world.movers()[0].x == 3);
    walk(world, kRight);
    CHECK(playerAt(world, 2, 1)); // two at a time don't move

    World water(levelOf({"######", "#@O~X#", "######"}));
    walk(water, kRight);
    CHECK(water.ground(3, 1) == Ground::kSteppingStone && water.movers()[0].gone);
    walk(water, kRight, 2);
    CHECK(water.status() == Status::kWon);

    // Neither a gem nor a creature makes way for one.
    World gem(levelOf({"#####", "#@O*#", "#####"}));
    walk(gem, kRight);
    CHECK(playerAt(gem, 1, 1));
}

void testDrowning() {
    World world(levelOf({"####", "#@~#", "####"}));
    hold(world, kRight, kWalkTicks - 1);
    CHECK(world.status() == Status::kPlaying);
    world.tick(kRight);
    CHECK(world.status() == Status::kDied && world.death() == Death::kDrowned);
}

void testIce() {
    World world(levelOf({"########", "#@===..#", "########"}));
    walk(world, kRight);
    CHECK(!world.ready());
    hold(world, kLeft, 3 * kSlideTicks);
    CHECK(playerAt(world, 5, 1) && world.ready()); // off the ice, and turning back was no use on it

    // Stopped on the ice, the player can set off any way.
    World stopped(levelOf({"#####", "#@==#", "###=#", "###.#", "#####"}));
    walk(stopped, kRight);
    hold(stopped, kStill, kSlideTicks);
    CHECK(playerAt(stopped, 3, 1) && stopped.ready());
    walk(stopped, kDown);
    hold(stopped, kStill, kSlideTicks);
    CHECK(playerAt(stopped, 3, 3));

    World boulder(levelOf({"########", "#@O==..#", "########"}));
    walk(boulder, kRight);
    hold(boulder, kStill, 2 * kSlideTicks);
    CHECK(boulder.movers()[0].x == 5 && boulder.movers()[0].left == 0);
}

void testRollers() {
    World world(levelOf({"######", "#@>>.#", "######"}));
    walk(world, kRight);
    hold(world, kLeft, 2 * kSlideTicks);
    CHECK(playerAt(world, 4, 1) && world.ready());

    // They go on pushing at what stops a boulder until it's out of the way.
    World boulder(levelOf({"#####", "#O@##", "#>.##", "#####"}));
    CHECK(boulder.movers()[0].x == 1);
    World held(levelOf({"######", "#@O>.#", "####.#", "######"}));
    walk(held, kRight);
    hold(held, kStill, kSlideTicks);
    CHECK(held.movers()[0].x == 4);
}

void testGates() {
    // A switch swaps every gate each time.
    World toggled(levelOf({"#######", "#@s..|#", "#..../#", "#######"}));
    CHECK(!toggled.gateOpen(5, 1) && toggled.gateOpen(5, 2));
    walk(toggled, kRight);
    CHECK(toggled.gateOpen(5, 1) && !toggled.gateOpen(5, 2));
    CHECK((toggled.happened() & happening::kGates) != 0);
    walk(toggled, kRight);
    CHECK(toggled.gateOpen(5, 1));
    walk(toggled, kLeft);
    CHECK(!toggled.gateOpen(5, 1));

    // A plate, only while something rests on it.
    World plate(levelOf({"#######", "#@Op.|#", "#######"}));
    walk(plate, kRight);
    CHECK(plate.pressed(3, 1) && plate.gateOpen(5, 1));
    walk(plate, kRight);
    CHECK(plate.gateOpen(5, 1)); // the player took the boulder's place
    walk(plate, kLeft);
    CHECK(!plate.pressed(3, 1) && !plate.gateOpen(5, 1));

    World atStart(levelOf({"#####", "#@.|#", "#####"}));
    CHECK(atStart.happened() == 0);
}

void testLinkColors() {
    Level level = levelOf({"########", "#@sOp.|#", "#....||#", "########"});
    level.setGround(2, 1, Ground::kSwitch, 1);
    level.setGround(4, 1, Ground::kPlate, 5);
    level.setGround(6, 1, Ground::kGateShut, 1);
    level.setGround(5, 2, Ground::kGateShut, 5);
    World world(level); // the gate at (6, 2) is red, and nothing works it
    CHECK(world.linkColor(2, 1) == 1 && world.linkColor(1, 1) == 0);
    walk(world, kRight);
    CHECK(world.gateOpen(6, 1) && !world.gateOpen(5, 2) && !world.gateOpen(6, 2));
    walk(world, kRight);
    CHECK(world.gateOpen(6, 1) && world.gateOpen(5, 2) && !world.gateOpen(6, 2));
    walk(world, kLeft);
    CHECK(!world.gateOpen(6, 1) && world.gateOpen(5, 2) && !world.gateOpen(6, 2));
}

void testSign() {
    World world(levelOf({"#####", "#@O?#", "#.?.#", "#####"}));
    walk(world, kRight);
    CHECK(playerAt(world, 1, 1)); // a boulder can't cover a sign
}

void testTimeLimit() {
    Level level = levelOf({"####", "#@.#", "####"});
    level.timeLimit = 2;
    World world(level);
    CHECK(world.ticksLeft() == 2 * kTicksPerSecond);
    hold(world, kStill, 2 * kTicksPerSecond - 1);
    CHECK(world.status() == Status::kPlaying && world.ticksLeft() == 1);
    world.tick(kStill);
    CHECK(world.death() == Death::kTime);
}

// The cells a creature sets off to, one after the other.
std::string wayOf(World &world, int steps) {
    std::string way;
    int lastX = world.movers()[0].x;
    int lastY = world.movers()[0].y;
    for (int i = 0; i < steps * kMummyTicks * 2 && int(way.size()) < steps; ++i) {
        world.tick(kStill);
        const Mover &m = world.movers()[0];
        if (m.x == lastX && m.y == lastY)
            continue;
        way += m.x > lastX ? 'R' : m.x < lastX ? 'L' : m.y > lastY ? 'D' : 'U';
        lastX = m.x;
        lastY = m.y;
    }
    return way;
}

void testCreatures() {
    const std::vector<std::string> ring = {"#####", "#S..#", "#.#.#", "#...#", "###,#", "###@#", "#####"};
    std::vector<std::string> rows = ring;
    World spider(levelOf(rows));
    CHECK(wayOf(spider, 9) == "RRDDLLUUR"); // sand keeps it from the player
    rows[1][1] = 'C';
    World scorpion(levelOf(rows));
    CHECK(wayOf(scorpion, 9) == "DDRRUULLD");
    rows[1] = "#..C#";
    World turned(levelOf(rows));
    CHECK(wayOf(turned, 4) == "DDLL");

    // In the open, they circle to their own side.
    World left(levelOf({"######", "#....#", "#..S.#", "#....#", "####,#", "####@#", "######"}));
    CHECK(wayOf(left, 4) == "ULDR");
    World right(levelOf({"######", "#....#", "#..C.#", "#....#", "####,#", "####@#", "######"}));
    CHECK(wayOf(right, 4) == "DLUR");

    // A gem stops a beetle.
    World beetle(levelOf({"#######", "#.E.*@#", "#######"}));
    CHECK(wayOf(beetle, 6) == "RLLRRL");

    World mummy(levelOf({"#######", "#U....#", "#.###.#", "#.....#", "####,##", "####@##", "#######"}));
    CHECK(wayOf(mummy, 5) == "DDRRR");
}

void testCaught() {
    World into(levelOf({"#####", "#@.E#", "#####"}));
    hold(into, kRight, 2 * kWalkTicks);
    CHECK(into.death() == Death::kCaught);

    // Changing places counts, too: they don't pass through each other.
    World passing(levelOf({"######", "#E@.##", "######"}));
    hold(passing, kLeft, 1);
    CHECK(passing.death() == Death::kCaught);

    World found(levelOf({"######", "#E..@#", "######"}));
    hold(found, kStill, 3 * kBeetleTicks);
    CHECK(found.death() == Death::kCaught);
}

void testSnake() {
    const std::vector<std::string> open = {"########", "#N....@#", "########"};
    World world(levelOf(open));
    world.tick(kStill);
    CHECK((world.happened() & happening::kSpit) != 0 && world.venom().size() == 1);
    hold(world, kStill, 4 * kVenomTicks);
    CHECK(world.death() == Death::kVenom);

    std::vector<std::string> rows = open;
    rows[1] = "#N.O..@#";
    World hidden(levelOf(rows));
    hold(hidden, kStill, 200);
    CHECK(hidden.status() == Status::kPlaying && hidden.venom().empty());

    // It flies over water and gems, and is gone where something stops it.
    rows[1] = "#N~*.@.#";
    World over(levelOf(rows));
    hold(over, kStill, 4 * kVenomTicks);
    CHECK(over.death() == Death::kVenom);

    // Slow enough to cross in front of, some way off, but not close by.
    World far(levelOf({"#######", "#####@#", "#N....#", "#####.#", "#######"}));
    walk(far, kDown, 2);
    CHECK(far.status() == Status::kPlaying && playerAt(far, 5, 3));
    hold(far, kStill, 60);
    CHECK(far.venom().empty());
    World near(levelOf({"#####", "##@##", "#N..#", "##.##", "#####"}));
    walk(near, kDown, 2);
    CHECK(near.death() == Death::kVenom);
}

void testNoPlayer() {
    World world(levelOf({"###", "#.#", "###"}));
    hold(world, kRight, 50);
    CHECK(world.status() == Status::kPlaying);
}

} // namespace

static const reluva::test::Suite kSuite("tilepuzzle.unit.rules",
                                        {
                                            {"walking", [](const auto &) { testWalking(); }},
                                            {"gems and exit", [](const auto &) { testGemsAndExit(); }},
                                            {"doors", [](const auto &) { testDoors(); }},
                                            {"boulders", [](const auto &) { testBoulders(); }},
                                            {"drowning", [](const auto &) { testDrowning(); }},
                                            {"ice", [](const auto &) { testIce(); }},
                                            {"rollers", [](const auto &) { testRollers(); }},
                                            {"gates", [](const auto &) { testGates(); }},
                                            {"link colours", [](const auto &) { testLinkColors(); }},
                                            {"sign", [](const auto &) { testSign(); }},
                                            {"time limit", [](const auto &) { testTimeLimit(); }},
                                            {"creatures", [](const auto &) { testCreatures(); }},
                                            {"caught", [](const auto &) { testCaught(); }},
                                            {"snake", [](const auto &) { testSnake(); }},
                                            {"no player", [](const auto &) { testNoPlayer(); }},
                                        });
