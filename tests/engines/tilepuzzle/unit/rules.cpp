// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's rules (docs/engines/tilepuzzle/systems/rules.md), one small
// level each.

#include "engines/tilepuzzle/game/solution.h"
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

void testTeleporters() {
    Level level = levelOf({"#########", "#@t..t.*#", "#.t.Ot..#", "#########"});
    level.setGround(5, 1, Ground::kTeleporter, 0);
    level.setGround(2, 2, Ground::kTeleporter, 3);
    level.setGround(5, 2, Ground::kTeleporter, 3);
    World world(level);
    walk(world, kRight);
    CHECK(playerAt(world, 5, 1) && (world.happened() & happening::kTeleport) != 0);
    // They stand on the other one until they step off it.
    hold(world, Direction::kNone, 30);
    CHECK(playerAt(world, 5, 1) && world.ready());
    walk(world, kLeft);
    CHECK(playerAt(world, 4, 1));
    walk(world, kRight);
    CHECK(playerAt(world, 2, 1));

    // A boulder goes through its own colour's; while it's on the far end, nobody follows.
    World pushed(level);
    walk(pushed, kDown);
    walk(pushed, kRight);
    CHECK(playerAt(pushed, 5, 2)); // yellow leads to yellow
    walk(pushed, kUp);
    CHECK(playerAt(pushed, 2, 1)); // and red to red
    walk(pushed, kRight);
    walk(pushed, kDown);
    CHECK(playerAt(pushed, 3, 2));
    walk(pushed, kRight);
    CHECK(pushed.movers()[0].x == 2 && pushed.movers()[0].y == 2 && playerAt(pushed, 4, 2));
    walk(pushed, kRight);
    CHECK(playerAt(pushed, 5, 2) && pushed.status() == Status::kPlaying);

    // What's on the other end is picked up; one alone of its colour does nothing.
    Level gem = levelOf({"######", "#@t.t#", "######"});
    gem.setThing(4, 1, {ThingKind::kGem, Direction::kNone});
    World found(gem);
    walk(found, kRight);
    CHECK(playerAt(found, 4, 1) && found.exitOpen());
    World alone(levelOf({"#####", "#@t.#", "#####"}));
    walk(alone, kRight, 2);
    CHECK(playerAt(alone, 3, 1));

    // With three, each leads to the next and the last to the first.
    const Level three = levelOf({"#####", "#t.t#", "#.t.#", "#####"});
    int x = 0;
    int y = 0;
    CHECK(three.leadsTo(1, 1, x, y) && x == 3 && y == 1);
    CHECK(three.leadsTo(3, 1, x, y) && x == 2 && y == 2);
    CHECK(three.leadsTo(2, 2, x, y) && x == 1 && y == 1);
}

void testWorn() {
    World ice(levelOf({"#########", "#@I====.#", "#########"}));
    walk(ice, kRight);
    CHECK(ice.wears(ThingKind::kSpikedBoots) && !ice.wears(ThingKind::kFlippers));
    walk(ice, kRight, 2);
    CHECK(playerAt(ice, 4, 1) && ice.ready());
    hold(ice, Direction::kNone, 30);
    CHECK(playerAt(ice, 4, 1));

    World water(levelOf({"########", "#@F~O~.#", "########"}));
    walk(water, kRight, 2);
    CHECK(playerAt(water, 3, 1) && water.status() == Status::kPlaying);
    walk(water, kRight); // the boulder ahead still fills the water
    CHECK(water.ground(5, 1) == Ground::kSteppingStone);
    walk(water, kRight, 2);
    CHECK(playerAt(water, 6, 1));

    World rollers(levelOf({"#######", "#@H<<.#", "#######"}));
    walk(rollers, kRight, 4);
    CHECK(playerAt(rollers, 5, 1));
}

void testCrumbling() {
    World world(levelOf({"######", "#@--.#", "######"}));
    walk(world, kRight);
    CHECK(world.ground(2, 1) == Ground::kCrumbling);
    walk(world, kRight);
    CHECK(world.ground(2, 1) == Ground::kPit && world.ground(3, 1) == Ground::kCrumbling);
    walk(world, kLeft);
    CHECK(world.status() == Status::kDied && world.death() == Death::kFell);

    // A boulder doesn't break it, and fills a pit.
    World boulder(levelOf({"########", "#@O-_..#", "########"}));
    walk(boulder, kRight);
    CHECK(boulder.ground(3, 1) == Ground::kCrumbling);
    walk(boulder, kRight);
    CHECK(boulder.ground(3, 1) == Ground::kCrumbling && boulder.ground(4, 1) == Ground::kFloor &&
          boulder.movers()[0].gone);
    walk(boulder, kRight, 2);
    CHECK(playerAt(boulder, 5, 1));
}

void testOneWay() {
    World world(levelOf({"######", "#@).O#", "######"}));
    walk(world, kRight, 2);
    CHECK(playerAt(world, 3, 1));
    walk(world, kLeft);
    CHECK(playerAt(world, 3, 1));
    World boulder(levelOf({"######", "#@O(.#", "######"}));
    walk(boulder, kRight);
    CHECK(playerAt(boulder, 1, 1));
    World beetle(levelOf({"#######", "#E.)..#", "#@#####", "#######"}));
    hold(beetle, Direction::kNone, 8 * kBeetleTicks);
    CHECK(beetle.movers()[0].x >= 4);
    // Venom goes only its way, so a snake sees only that way through it.
    World safe(levelOf({"#######", "#N.(.@#", "#######"}));
    hold(safe, Direction::kNone, 60);
    CHECK(safe.shots().empty() && safe.status() == Status::kPlaying);
}

void testKegs() {
    World world(levelOf({"#########", "#.......#", "#@.K.+..#", "#....+..#", "#########"}));
    const Mover &keg = world.movers()[0];
    walk(world, kRight, 2);
    CHECK(keg.x == 4 && keg.rest == 0);
    walk(world, kRight);
    CHECK(keg.x == 4 && keg.rest > 0 && playerAt(world, 3, 2));
    walk(world, kLeft, 2);
    hold(world, Direction::kNone, kFuseTicks);
    CHECK(keg.gone && world.status() == Status::kPlaying);
    CHECK(world.ground(5, 2) == Ground::kFloor && world.ground(5, 3) == Ground::kFloor);
    CHECK(world.ground(4, 4) == Ground::kWall && world.ground(5, 4) == Ground::kWall);

    World close(levelOf({"#####", "#@K##", "#####"}));
    hold(close, kRight, kFuseTicks);
    CHECK(close.death() == Death::kBlast && close.blasts().size() == 1);

    // One stops another, as a boulder would, and sets it off; so go the creatures next to them.
    World row(levelOf({"#########", "#@.KKN.N#", "#########"}));
    walk(row, kRight, 2);
    CHECK(playerAt(row, 2, 1) && row.movers()[0].rest > 0 && row.movers()[1].rest == 0);
    walk(row, kLeft);
    hold(row, Direction::kNone, kFuseTicks);
    CHECK(row.movers()[0].gone && row.movers()[1].gone && row.movers()[2].gone && !row.movers()[3].gone);
    CHECK(row.status() == Status::kPlaying);

    // Water and pits swallow it, and stay as they are.
    for (const char *into : {"#@K~.#", "#@K_.#"}) {
        World gone(levelOf({"######", into, "######"}));
        const Ground before = gone.ground(3, 1);
        walk(gone, kRight);
        CHECK(gone.movers()[0].gone && gone.ground(3, 1) == before);
    }

    // Venom that misses the player lights it.
    World venom(levelOf({"#########", "#N....@K#", "#.......#", "#########"}));
    hold(venom, Direction::kNone, 1);
    walk(venom, kDown);
    CHECK(venom.movers()[1].rest == 0);
    hold(venom, Direction::kNone, 20);
    CHECK(venom.movers()[1].rest > 0 && venom.status() == Status::kPlaying);
}

void testFire() {
    World burned(levelOf({"#####", "#@f.#", "#####"}));
    walk(burned, kRight);
    CHECK(burned.death() == Death::kBurned);
    World booted(levelOf({"######", "#@Aff#", "######"}));
    walk(booted, kRight, 3);
    CHECK(booted.wears(ThingKind::kFireproofBoots) && playerAt(booted, 4, 1) && booted.status() == Status::kPlaying);

    // A boulder puts it out, and stands on the floor that's left.
    World out(levelOf({"######", "#@Of.#", "######"}));
    walk(out, kRight);
    CHECK((out.happened() & happening::kBurn) != 0 && out.ground(3, 1) == Ground::kFloor && !out.movers()[0].gone);
    walk(out, kRight);
    CHECK(out.movers()[0].x == 4 && playerAt(out, 3, 1) && out.status() == Status::kPlaying);

    // It lights a keg, whose blast puts out what's around it.
    World lit(levelOf({"#######", "#..@Kf#", "#....f#", "#######"}));
    walk(lit, kRight);
    CHECK(lit.movers()[0].rest > 0 && lit.ground(5, 1) == Ground::kFire);
    walk(lit, kLeft, 3);
    hold(lit, Direction::kNone, kFuseTicks);
    CHECK(lit.movers()[0].gone && lit.ground(5, 1) == Ground::kFloor && lit.ground(5, 2) == Ground::kFloor);

    // Creatures stay out of it; venom doesn't.
    World kept(levelOf({"#######", "#fE.f@#", "#######"}));
    hold(kept, Direction::kNone, 10 * kBeetleTicks);
    CHECK(kept.status() == Status::kPlaying && !kept.movers()[0].gone);
    World over(levelOf({"######", "#N.f@#", "######"}));
    hold(over, Direction::kNone, 4 * kVenomTicks);
    CHECK(over.death() == Death::kVenom);
}

void testJets() {
    // A switch lights those that are off, and turns off the lit.
    World world(levelOf({"######", "#@s..#", "#..jJ#", "######"}));
    CHECK(!world.burning(3, 2) && world.burning(4, 2) && !world.burning(2, 1));
    walk(world, kRight);
    CHECK(world.burning(3, 2) && !world.burning(4, 2) && (world.happened() & happening::kGates) != 0);
    walk(world, kRight);
    walk(world, kDown);
    CHECK(world.death() == Death::kBurned);

    // They burn whatever is in them as they light: creatures for good, a keg till it blows up.
    World nest(levelOf({"#######", "#@.s..#", "#######", "#jjEjj#", "#######"}));
    walk(nest, kRight, 2);
    hold(nest, Direction::kNone, kBeetleTicks);
    CHECK(nest.movers()[0].gone && nest.status() == Status::kPlaying);
    World keg(levelOf({"#######", "#@sKj.#", "#######"}));
    walk(keg, kRight);
    CHECK(keg.movers()[0].rest == 0);
    walk(keg, kRight);
    CHECK(keg.movers()[0].rest > 0);

    // The player, too, who a plate can keep safe.
    World plate(levelOf({"######", "#.Op.#", "#.@J.#", "######"}));
    walk(plate, kLeft);
    walk(plate, kUp);
    walk(plate, kRight);
    CHECK(plate.pressed(3, 1) && !plate.burning(3, 2));
    walk(plate, kDown);
    walk(plate, kRight);
    CHECK(playerAt(plate, 3, 2) && plate.status() == Status::kPlaying);
    World opened(levelOf({"#####", "#@j.#", "#####"}));
    walk(opened, kRight);
    CHECK(opened.status() == Status::kPlaying);
    opened.setOpened(1);
    hold(opened, Direction::kNone, 1);
    CHECK(opened.death() == Death::kBurned);

    // One that's lit keeps creatures out, and one that isn't lets them by.
    World shut(levelOf({"########", "#.EJ..,#", "#.Ej..,#", "######@#", "########"}));
    hold(shut, Direction::kNone, 3 * kBeetleTicks);
    CHECK(shut.movers()[0].x < 3 && shut.movers()[1].x == 5);
}

void testMines() {
    World stepped(levelOf({"#####", "#@x.#", "#####"}));
    walk(stepped, kRight);
    CHECK(stepped.death() == Death::kMine && stepped.blasts().size() == 1 && stepped.blasts()[0].reach == 0);

    // What sets one off is gone with it, and leaves floor; the cells around it come to no harm.
    World boulder(levelOf({"######", "#@Ox.#", "#..E,#", "######"}));
    walk(boulder, kRight);
    CHECK(boulder.movers()[0].gone && !boulder.movers()[1].gone && boulder.ground(3, 1) == Ground::kFloor);
    CHECK((boulder.happened() & happening::kBlast) != 0);
    walk(boulder, kRight, 2);
    CHECK(playerAt(boulder, 4, 1) && boulder.status() == Status::kPlaying);
    World beetle(levelOf({"#######", "#.Ex.@#", "#######"}));
    hold(beetle, Direction::kNone, 2 * kBeetleTicks);
    CHECK(beetle.movers()[0].gone && beetle.ground(3, 1) == Ground::kFloor && beetle.status() == Status::kPlaying);

    // A keg goes off there and then; its blast sets off the mines around it.
    World keg(levelOf({"#######", "#@.Kx+#", "#...x.#", "#######"}));
    walk(keg, kRight, 2);
    CHECK(keg.movers()[0].gone && keg.ground(4, 1) == Ground::kFloor && keg.ground(4, 2) == Ground::kFloor &&
          keg.ground(5, 1) == Ground::kFloor && keg.death() == Death::kBlast);

    World over(levelOf({"######", "#N.x@#", "######"}));
    hold(over, Direction::kNone, 4 * kVenomTicks);
    CHECK(over.death() == Death::kVenom && over.ground(3, 1) == Ground::kMine);
}

void testTraps() {
    // It holds the player until its colour is worked.
    World player(levelOf({"######", "#@Tl.#", "######"}));
    walk(player, kRight);
    CHECK(player.holds(2, 1) && !player.holds(3, 1) && (player.happened() & happening::kSnap) != 0);
    walk(player, kRight, 2);
    CHECK(playerAt(player, 2, 1) && player.status() == Status::kPlaying && player.ready() && player.moves() == 1);
    player.setOpened(1);
    CHECK(!player.holds(2, 1) && player.holds(3, 1));
    walk(player, kRight);
    CHECK(playerAt(player, 3, 1) && (player.happened() & happening::kSnap) != 0);
    walk(player, kRight);
    CHECK(playerAt(player, 3, 1));

    // A creature, too; let go, it goes on the way it was going.
    World beetle(levelOf({"########", "#sET..,#", "#@.....#", "########"}));
    hold(beetle, Direction::kNone, 5 * kBeetleTicks);
    CHECK(beetle.movers()[0].x == 3);
    walk(beetle, kUp);
    hold(beetle, Direction::kNone, 2 * kBeetleTicks);
    CHECK(beetle.movers()[0].x == 5);

    // And a boulder: held, it can't be pushed on, nor can a player who's held push one.
    World boulder(levelOf({"#######", "#@OT..#", "#######"}));
    walk(boulder, kRight, 2);
    CHECK(playerAt(boulder, 2, 1) && boulder.movers()[0].x == 3);
    boulder.setOpened(1);
    walk(boulder, kRight);
    CHECK(playerAt(boulder, 3, 1) && boulder.movers()[0].x == 4);
    World held(levelOf({"#######", "#@TK..#", "#######"}));
    walk(held, kRight, 3);
    CHECK(playerAt(held, 2, 1) && held.movers()[0].x == 3 && held.movers()[0].rest == 0);
}

void testIceCorners() {
    World behind(levelOf({"#####", "#@1X#", "#####"}));
    walk(behind, kRight);
    CHECK(playerAt(behind, 1, 1) && behind.moves() == 0);
    World inside(levelOf({"#####", "#7=.#", "#=.@#", "#.X.#", "#####"}));
    hold(inside, kUp, kWalkTicks);
    hold(inside, kLeft, kWalkTicks + kSlideTicks);
    CHECK(playerAt(inside, 1, 1) && inside.player().facing == kDown);
    hold(inside, Direction::kNone, 2 * kSlideTicks);
    CHECK(playerAt(inside, 1, 3) && inside.ready() && inside.moves() == 2);

    // Stopped in one, the player can go back the way they came, but not through its walls.
    World stopped(levelOf({"#####", "#7=@#", "##..#", "#..X#", "#####"}));
    hold(stopped, kLeft, kWalkTicks + kSlideTicks);
    CHECK(playerAt(stopped, 1, 1) && stopped.player().facing == kDown && stopped.ready());
    for (const Direction wall : {kUp, kLeft}) {
        World there = stopped;
        walk(there, wall);
        CHECK(playerAt(there, 1, 1) && there.moves() == 1);
    }
    walk(stopped, kRight);
    CHECK(playerAt(stopped, 2, 1) && stopped.moves() == 2);

    // With spiked boots there's no sliding, but the walls are still there.
    World booted(levelOf({"######", "#.9I@#", "#....#", "#...X#", "######"}));
    walk(booted, kLeft, 2);
    CHECK(booted.wears(ThingKind::kSpikedBoots) && playerAt(booted, 3, 1));

    // A boulder goes round, and into the water.
    World boulder(levelOf({"#######", "#@O=9.#", "#...=.#", "#...~X#", "#######"}));
    walk(boulder, kRight);
    hold(boulder, Direction::kNone, 40);
    CHECK(boulder.ground(4, 3) == Ground::kSteppingStone);
    // Walls stop venom too: a snake sees through ice, but not through the back of a corner.
    World snake(levelOf({"########", "#N.7..@#", "#.....X#", "########"}));
    hold(snake, Direction::kNone, 3 * kSnakeRestTicks);
    CHECK(snake.status() == Status::kPlaying);
    World seen(levelOf({"########", "#N.=..@#", "#.....X#", "########"}));
    hold(seen, Direction::kNone, 3 * kSnakeRestTicks);
    CHECK(seen.status() == Status::kDied);

    for (int corner = 0; corner < 4; ++corner) {
        const Ground g = Ground(int(Ground::kIceCornerUpLeft) + corner);
        int open = 0;
        for (const Direction d : kDirections)
            if (isOpenTo(g, turned(d, 2))) {
                ++open;
                CHECK(isOpenTo(g, slideDirection(g, d)) && slideDirection(g, d) != turned(d, 2));
            }
        CHECK(open == 2);
    }
}

void testTheDark() {
    Level level = levelOf({"##########", "#@..P..zX#", "#........#", "#........#", "##########"});
    CHECK(!World(level).dark() && World(level).hasSeen(8, 3));
    level.dark = true;
    World world(level);
    CHECK(world.dark() && world.sees(3, 1) && !world.sees(4, 1) && !world.sees(3, 3) && !world.hasSeen(4, 1));
    walk(world, kRight, 2);
    CHECK(world.hasSeen(1, 3) && world.hasSeen(5, 1) && !world.hasSeen(6, 1));
    // The lantern shows more from the moment it's picked up; what's behind stays known.
    walk(world, kRight);
    CHECK(world.sight() == kLanternSight && world.hasSeen(8, 1) && world.sees(8, 1) && !world.sees(9, 3));
    walk(world, kRight, 2);
    CHECK(!world.sees(1, 1) && world.hasSeen(1, 1) && world.dark());
    hold(world, kRight, kWalkTicks);
    CHECK(!world.dark() && (world.happened() & happening::kLight) != 0 && world.sees(1, 1) && world.hasSeen(1, 3));

    // Nothing but the player lights a brazier, and the dark changes nothing else.
    Level boulder = levelOf({"#######", "#@Oz..#", "#######"});
    boulder.dark = true;
    World pushed(boulder);
    walk(pushed, kRight);
    CHECK(pushed.dark() && pushed.movers()[0].x == 3);
    walk(pushed, kRight);
    CHECK(!pushed.dark());
}

void testTreasures() {
    World world(levelOf({"#######", "#@V*VX#", "#######"}));
    walk(world, kRight);
    CHECK(world.treasures() == 1 && world.gemsLeft() == 1 && !world.exitOpen());
    CHECK((world.happened() & happening::kTreasure) != 0);
    walk(world, kRight);
    CHECK(world.treasures() == 1 && world.exitOpen());
    // The exit doesn't ask for them.
    const Level level = levelOf({"#####", "#@.X#", "#V..#", "#####"});
    CHECK(proveRun(level, "R20").solved && proveRun(level, "R20").treasures == 0);
    CHECK(proveRun(level, "D10R20U10").solved && proveRun(level, "D10R20U10").treasures == 1);
}

void testGemGates() {
    Level level = levelOf({"########", "#@*$*$X#", "########"});
    level.setGateGems(3, 1, 1);
    World world(level);
    CHECK(!world.gateOpen(3, 1) && world.gateGemsLeft(3, 1) == 1 && world.gateGemsLeft(5, 1) == 2);
    walk(world, kRight);
    CHECK(world.gateOpen(3, 1) && !world.gateOpen(5, 1) && world.gateGemsLeft(5, 1) == 1);
    // Without a number, it goes by the exit; the first gate's gem counts here too.
    walk(world, kRight, 2);
    CHECK(world.gateOpen(5, 1) && world.exitOpen());
    walk(world, kRight, 2);
    CHECK(world.status() == Status::kWon);

    World heard(level);
    uint32_t happened = 0;
    for (int i = 0; i < 2 * kWalkTicks; ++i) {
        heard.tick(kRight);
        happened |= heard.happened();
    }
    CHECK((happened & happening::kGates) != 0);

    // While it's shut nothing gets through; then everything does.
    World boulder(levelOf({"#######", "#*@O$.#", "#######"}));
    walk(boulder, kRight);
    CHECK(playerAt(boulder, 2, 1));
    walk(boulder, kLeft);
    walk(boulder, kRight, 2);
    CHECK(playerAt(boulder, 3, 1) && boulder.gateOpen(4, 1));
}

void testDirt() {
    World world(levelOf({"#######", "#@d*d.#", "#######"}));
    walk(world, kRight);
    CHECK(world.ground(2, 1) == Ground::kFloor && world.ground(4, 1) == Ground::kDirt && playerAt(world, 2, 1));
    walk(world, kRight, 2);
    CHECK(world.ground(4, 1) == Ground::kFloor && playerAt(world, 4, 1));

    // Boulders, creatures and venom are held up by it; a blast clears it.
    World boulder(levelOf({"######", "#@Od.#", "######"}));
    walk(boulder, kRight);
    CHECK(playerAt(boulder, 1, 1) && boulder.ground(3, 1) == Ground::kDirt);
    World beetle(levelOf({"#######", "#.Ed.@#", "#######"}));
    hold(beetle, Direction::kNone, 6 * kBeetleTicks);
    CHECK(beetle.movers()[0].x <= 2 && beetle.status() == Status::kPlaying);
    World snake(levelOf({"######", "#Nd.@#", "######"}));
    hold(snake, Direction::kNone, kSnakeRestTicks);
    CHECK(snake.shots().empty() && snake.status() == Status::kPlaying);
    World keg(levelOf({"#######", "#..@K##", "#...dd#", "#######"}));
    walk(keg, kRight);
    walk(keg, kLeft, 2);
    hold(keg, Direction::kNone, kFuseTicks);
    CHECK(keg.ground(4, 2) == Ground::kFloor && keg.ground(5, 2) == Ground::kFloor);
}

void testHiddenWalls() {
    // A fake wall lets the player through, and nothing else.
    World fake(levelOf({"######", "#@W..#", "######"}));
    walk(fake, kRight, 2);
    CHECK(playerAt(fake, 3, 1) && fake.ground(2, 1) == Ground::kFakeWall);
    World boulder(levelOf({"######", "#@OW.#", "######"}));
    walk(boulder, kRight);
    CHECK(playerAt(boulder, 1, 1));
    World snake(levelOf({"######", "#NW.@#", "######"}));
    hold(snake, Direction::kNone, kSnakeRestTicks);
    CHECK(snake.shots().empty() && snake.status() == Status::kPlaying);

    // A secret door is a wall until the player walks into it; that isn't a move.
    World door(levelOf({"######", "#@D.*#", "######"}));
    hold(door, kRight, 1);
    CHECK(playerAt(door, 1, 1) && door.moves() == 0 && door.ground(2, 1) == Ground::kFloor);
    CHECK((door.happened() & happening::kDoor) != 0);
    walk(door, kRight);
    CHECK(playerAt(door, 2, 1));
    World shut(levelOf({"######", "#@OD.#", "######"}));
    walk(shut, kRight);
    CHECK(shut.ground(3, 1) == Ground::kSecretDoor);
    World held(levelOf({"#####", "#@TD#", "#####"}));
    walk(held, kRight, 2);
    CHECK(held.ground(3, 1) == Ground::kSecretDoor);

    // An invisible wall stays one, and is seen from then on.
    World unseen(levelOf({"#####", "#@i.#", "#####"}));
    walk(unseen, kRight);
    CHECK(playerAt(unseen, 1, 1) && unseen.ground(2, 1) == Ground::kWall);

    // Each looks like what's nearest to it, however that changes later.
    const World looks(levelOf({"#######", "#.@.d.#", "%W:i..#", "%%D%###", "%.WW.##", "%%%%%##"}));
    CHECK(looks.looksLike(1, 2) == Ground::kBrick && looks.looksLike(3, 2) == Ground::kFloor);
    CHECK(looks.looksLike(2, 3) == Ground::kBrick && looks.looksLike(4, 1) == Ground::kDirt);
    CHECK(looks.looksLike(3, 4) == Ground::kBrick);
    World paved(levelOf({"#######", "#@d:i.#", "#######"}));
    CHECK(paved.looksLike(4, 1) == Ground::kFloor);
    World tiled(levelOf({"#######", "#@d:id#", "#######"}));
    CHECK(tiled.looksLike(4, 1) == Ground::kFlagstones);
    const World alone(levelOf({"@W", "i="}));
    CHECK(alone.looksLike(1, 0) == Ground::kWall && alone.looksLike(0, 1) == Ground::kFloor);
}

void testBurrows() {
    // Beetles come out of one and go into the other.
    Level level = levelOf({"########", "#m....m#", "########", "#@.....#", "########"});
    level.setThing(1, 1, {ThingKind::kBeetle, kRight});
    World world(level);
    CHECK(world.movers().empty());
    world.tick(Direction::kNone);
    CHECK(world.movers().size() == 1 && world.movers()[0].x == 2 && world.movers()[0].fromX == 1);
    hold(world, Direction::kNone, 5 * kBeetleTicks);
    CHECK(world.movers()[0].gone);
    hold(world, Direction::kNone, kBurrowTicks);
    CHECK(world.movers().size() == 1 && !world.movers()[0].gone); // in the first one's place
    walk(world, kUp);
    CHECK(playerAt(world, 1, 3));

    // Shut, it lets nothing out or in; a switch opens it, and the first is there at once.
    level = levelOf({"#######", "#w...s#", "###.###", "#E..w.#", "#@#####", "#######"});
    level.setThing(1, 1, {ThingKind::kSpider, kRight});
    World shut(level);
    hold(shut, Direction::kNone, kBurrowTicks);
    CHECK(shut.movers().size() == 1 && !shut.movers()[0].gone);
    level = levelOf({"#######", "#w....#", "#@s...#", "#######"});
    level.setThing(1, 1, {ThingKind::kSpider, kRight});
    World opened(level);
    hold(opened, Direction::kNone, kBurrowTicks);
    CHECK(opened.movers().empty());
    walk(opened, kRight);
    CHECK(opened.movers().size() == 1);

    // It can't be walked into, and waits while its way out is blocked.
    level = levelOf({"######", "#m...#", "#....#", "######"});
    level.setThing(1, 1, {ThingKind::kMummy, kRight});
    level.setThing(2, 1, {ThingKind::kBoulder, Direction::kNone});
    level.setThing(1, 2, {ThingKind::kPlayer, Direction::kNone});
    World blocked(level);
    walk(blocked, kUp);
    CHECK(playerAt(blocked, 1, 2) && blocked.status() == Status::kPlaying);
    CHECK(blocked.movers().size() == 1);
    // Whoever stands in front of it is caught.
    level.setThing(2, 1, {});
    level.setThing(1, 2, {});
    level.setThing(2, 1, {ThingKind::kPlayer, Direction::kNone});
    World front(level);
    front.tick(Direction::kNone);
    CHECK(front.death() == Death::kCaught);
}

void testMakers() {
    // With nothing to work it, its boulders come one after the other, each once the last has gone.
    World world(levelOf({"#########", "#.......#", "#}......#", "#.@.....#", "#########"}));
    world.tick(kStill);
    CHECK(world.movers().size() == 1 && world.movers()[0].x == 2 && world.happened() == happening::kPush);
    hold(world, kStill, 5 * kSlideTicks);
    CHECK(world.movers().size() == 1 && world.movers()[0].left == 0);
    walk(world, kUp);
    CHECK(playerAt(world, 2, 2) && world.movers().size() == 1);
    walk(world, kRight);
    hold(world, kStill, kSlideTicks);
    CHECK(world.movers().size() == 2 && world.movers()[1].x == 2 && world.movers()[1].left == 0);

    // It fills what's in front of it, one boulder in the place of the other.
    Level water = levelOf({"######", "#....#", "#~.@.#", "#....#", "######"});
    water.setGround(1, 1, Ground::kMakerDown);
    World filling(water);
    hold(filling, kStill, kSlideTicks + 2);
    CHECK(filling.ground(1, 2) == Ground::kSteppingStone && filling.movers().size() == 1);
    hold(filling, kStill, kSlideTicks);
    CHECK(filling.movers().size() == 1 && !filling.movers()[0].gone);

    // Worked, it gives one each time: not while there's one, a gem, or anyone in the way.
    World worked(levelOf({"########", "#.@s}..#", "#......#", "########"}));
    hold(worked, kStill, 20);
    CHECK(worked.movers().empty());
    walk(worked, kRight);
    hold(worked, kStill, kSlideTicks);
    CHECK(worked.movers().size() == 1 && worked.movers()[0].x == 5);
    walk(worked, kLeft);
    walk(worked, kRight);
    CHECK(worked.movers().size() == 1);
    CHECK(World(levelOf({"#####", "#}*@#", "#####"})).movers().empty());

    // A plate gives one as it goes down, and none for being down from the start.
    World plate(levelOf({"########", "#pO.@..#", "#......#", "#}.....#", "########"}));
    hold(plate, kStill, 20);
    CHECK(plate.movers().size() == 1);
    walk(plate, kLeft, 2);
    hold(plate, kStill, kSlideTicks);
    CHECK(plate.movers().size() == 2 && plate.movers()[1].x == 2 && plate.movers()[1].y == 3);
    hold(plate, kRight, kWalkTicks);
    hold(plate, kStill, 20);
    CHECK(plate.movers().size() == 2);
    World held(levelOf({"#####", "#p..#", "#}.@#", "#####"}));
    CHECK(held.movers().empty());

    // Levers do once they're all pulled.
    World lever(levelOf({"######", "#e...#", "#@}..#", "######"}));
    hold(lever, kStill, 5);
    CHECK(lever.movers().empty());
    hold(lever, kUp, 5);
    CHECK(lever.movers().size() == 1 && lever.movers()[0].x == 3);
}

void testThinWalls() {
    const auto divided = [](const std::vector<std::string> &rows, int x, int y, Direction side) {
        Level level = levelOf(rows);
        level.setThinWall(x, y, side, true);
        return World(level);
    };
    // The player stops at one from either side, and goes round it.
    World world = divided({"#####", "#@..#", "#...#", "#####"}, 2, 1, kLeft);
    walk(world, kRight);
    CHECK(playerAt(world, 1, 1) && world.moves() == 0);
    walk(world, kDown);
    walk(world, kRight);
    walk(world, kUp);
    CHECK(playerAt(world, 2, 1));
    walk(world, kLeft);
    CHECK(playerAt(world, 2, 1) && world.moves() == 3);

    // So do boulders, pushed or sliding, and creatures.
    World boulder = divided({"#######", "#@O...#", "#######"}, 3, 1, kRight);
    walk(boulder, kRight, 3);
    CHECK(playerAt(boulder, 2, 1) && boulder.movers()[0].x == 3);
    World sliding = divided({"#######", "#@O===#", "#######"}, 4, 1, kRight);
    walk(sliding, kRight);
    hold(sliding, kStill, 60);
    CHECK(sliding.movers()[0].x == 4);
    World beetle = divided({"#######", "#E....#", "#.@...#", "#######"}, 3, 1, kLeft);
    hold(beetle, kStill, 3 * kBeetleTicks);
    CHECK(beetle.movers()[0].x < 3);

    // Nothing is seen or shot through one, nor lit, and water stops at it.
    World snake = divided({"#######", "#N...@#", "#######"}, 3, 1, kRight);
    hold(snake, kStill, kSnakeRestTicks);
    CHECK(snake.shots().empty() && snake.status() == Status::kPlaying);
    World beam = divided({"#######", "#]...c#", "#@....#", "#######"}, 3, 1, kRight);
    CHECK(!beam.lit(5, 1) && beam.beams(3, 1) == 1 << 3);
    World water = divided({"#######", "#6....#", "#@....#", "#######"}, 3, 1, kRight);
    CHECK(water.flow(3, 1) == kRight && water.flow(4, 1) == kStill);

    // What's behind one isn't pulled, broken, opened or lit.
    World lever = divided({"####", "#@e#", "####"}, 1, 1, kRight);
    lever.tick(kRight);
    CHECK(!lever.pulled(2, 1));
    World pipe = divided({"####", "#@8#", "####"}, 1, 1, kRight);
    pipe.tick(kRight);
    CHECK(pipe.ground(2, 1) == Ground::kPipeUp);
    World keg = divided({"####", "#@K#", "####"}, 1, 1, kRight);
    keg.tick(kRight);
    CHECK(keg.movers()[0].rest == 0);
    World stopped = divided({"########", "#N..K.@#", "########"}, 3, 1, kRight);
    hold(stopped, kStill, 60);
    CHECK(stopped.movers()[1].rest == 0);
    World maker = divided({"######", "#}..@#", "######"}, 1, 1, kRight);
    hold(maker, kStill, 20);
    CHECK(maker.movers().empty());

    // A blast takes what's behind it all the same.
    World blast = divided({"########", "#.+....#", "##K@...#", "########"}, 2, 2, kUp);
    blast.tick(kLeft);
    walk(blast, kRight, 3);
    hold(blast, kStill, kFuseTicks);
    CHECK(blast.ground(2, 1) == Ground::kFloor && blast.status() == Status::kPlaying);
}

void testSpears() {
    constexpr int kIn = kSpearCycleTicks - kSpearOutTicks; // ticks before a red one first comes out
    const auto setRow = [](const std::string &row) {
        return std::vector<std::string>{"########", row, "#.....@#", "########"};
    };

    // Out, a cell at a time, for as long as it stays, and back.
    World world(levelOf(setRow("#k.....#")));
    hold(world, kStill, kIn - 1);
    CHECK(!world.speared(2, 1));
    world.tick(kStill);
    CHECK(world.speared(2, 1) && !world.speared(3, 1) && !world.speared(2, 2) && !world.speared(1, 1));
    hold(world, kStill, 2 * kSpearTicks);
    CHECK(world.speared(4, 1) && !world.speared(5, 1));
    hold(world, kStill, kSpearOutTicks - 2 * kSpearTicks - 1);
    CHECK(world.speared(4, 1) && !world.speared(5, 1));
    hold(world, kStill, kSpearReach * kSpearTicks);
    CHECK(!world.speared(2, 1) && world.spears()[0].out == 0);
    hold(world, kStill, kSpearCycleTicks);
    CHECK(world.spears()[0].out == 0 && world.status() == Status::kPlaying);

    // It kills who stands there, and who walks into it.
    World stood(levelOf({"######", "#k..@#", "######"}));
    hold(stood, kStill, kIn + 2 * kSpearTicks - 1);
    CHECK(stood.status() == Status::kPlaying);
    stood.tick(kStill);
    CHECK(stood.death() == Death::kSpear);
    World walked(levelOf({"#####", "#k..#", "#.@.#", "#####"}));
    hold(walked, kStill, kIn);
    walked.tick(kUp);
    CHECK(walked.death() == Death::kSpear);

    // A boulder jams it, and can't be pushed into it; pushed out of its way, it lets the spear on.
    World jammed(levelOf({"#######", "#.....#", "#k.O..#", "#..@..#", "#######"}));
    hold(jammed, kStill, kIn + kSpearOutTicks - 20);
    CHECK(jammed.speared(2, 2) && !jammed.speared(3, 2) && jammed.spears()[0].out == kSpearTicks);
    jammed.tick(kUp);
    CHECK(jammed.movers()[0].y == 1 && jammed.speared(3, 2) && jammed.death() == Death::kSpear);
    World beside(levelOf({"######", "#k...#", "#.O..#", "#.@..#", "######"}));
    hold(beside, kStill, kIn);
    hold(beside, kUp, 5);
    CHECK(playerAt(beside, 2, 3) && beside.movers()[0].y == 2);

    // So do walls, shut gates, thin walls, statues and golems, but not gems, fire or a pit.
    const auto reach = [](const Level &level) {
        World w(level);
        hold(w, kStill, kSpearCycleTicks - 1);
        return w.spears()[0].out / kSpearTicks;
    };
    CHECK(reach(levelOf(setRow("#k.#...#"))) == 1 && reach(levelOf(setRow("#k.|...#"))) == 1 &&
          reach(levelOf(setRow("#kr....#"))) == 0 && reach(levelOf(setRow("#k.Z...#"))) == 1 &&
          reach(levelOf(setRow("#k*f_..#"))) == 3);
    Level golem = levelOf(setRow("#k.....#"));
    golem.setThing(3, 1, {ThingKind::kGolem, kUp, 1});
    CHECK(reach(golem) == 1);
    Level thin = levelOf(setRow("#k.....#"));
    thin.setThinWall(3, 1, kRight, true);
    CHECK(reach(thin) == 2);

    // Creatures it gets are gone, and none walks into it.
    Level beetles = levelOf({"#######", "#k....#", "#.....#", "#######"});
    beetles.setThing(3, 1, {ThingKind::kSnake, kRight});
    beetles.setThing(2, 2, {ThingKind::kBeetle, kUp});
    beetles.setThing(5, 2, {ThingKind::kPlayer, kDown});
    World creatures(beetles);
    hold(creatures, kStill, kIn + 2 * kSpearTicks);
    CHECK(creatures.movers()[0].gone);

    // A keg it gets to is lit.
    World keg(levelOf(setRow("#k.K...#")));
    hold(keg, kStill, kIn + kSpearTicks + 2);
    CHECK(keg.movers()[0].rest > 0);

    // Worked, it stays in; and each colour's comes out after the one before.
    World switched(levelOf({"#####", "#ks@#", "#...#", "#####"}));
    walk(switched, kLeft);
    hold(switched, kStill, 2 * kSpearCycleTicks);
    CHECK(switched.status() == Status::kPlaying && switched.spears()[0].out == 0);
    Level blue = levelOf(setRow("#k.....#"));
    blue.setGround(1, 1, Ground::kSpearRight, 1);
    World later(blue);
    hold(later, kStill, kIn + kSpearApartTicks - 1 + 2 * kSpearCycleTicks);
    CHECK(later.spears()[0].out == 0);
    later.tick(kStill);
    CHECK(later.spears()[0].out == 1);

    // When it comes out next is part of where a game stands, and a copy goes on as the original.
    World other = later;
    other.tick(kStill);
    CHECK(other.hash() != later.hash());
    later.tick(kStill);
    CHECK(other.hash() == later.hash());
}

void testGolem() {
    Level level = levelOf({"########", "#s@....#", "####M..#", "########"});
    World world(level);
    const Mover &golem = world.movers()[0];
    hold(world, Direction::kNone, 50);
    CHECK(golem.x == 4);
    walk(world, kLeft);
    CHECK(world.worked(0));
    hold(world, Direction::kNone, kGolemTicks);
    CHECK(golem.x == 5);
    hold(world, Direction::kNone, 2 * kGolemTicks);
    CHECK(golem.x == 5 && golem.facing == kLeft); // it has been to the wall, and turned back
    walk(world, kRight);                          // off the switch, which does nothing
    walk(world, kLeft);
    CHECK(!world.worked(0));
    hold(world, Direction::kNone, 2 * kGolemTicks);
    const int stopped = golem.x;
    hold(world, Direction::kNone, 3 * kGolemTicks);
    CHECK(golem.x == stopped && golem.left == 0);

    // One at rest is a wall; one of another colour stays one.
    level = levelOf({"######", "#s@M.#", "######"});
    level.setThing(3, 1, {ThingKind::kGolem, kRight, 2});
    World wall(level);
    walk(wall, kRight, 2);
    CHECK(playerAt(wall, 2, 1) && wall.status() == Status::kPlaying);
    walk(wall, kLeft);
    walk(wall, kRight, 2);
    CHECK(playerAt(wall, 2, 1) && wall.status() == Status::kPlaying);

    // Awake, it catches as any creature does. Asleep, it holds a plate down.
    World awake(levelOf({"######", "#s@.M#", "######"}));
    walk(awake, kLeft);
    hold(awake, Direction::kNone, 4 * kGolemTicks);
    CHECK(awake.death() == Death::kCaught);
    level = levelOf({"######", "#@|..#", "#..p.#", "######"});
    level.setThing(3, 2, {ThingKind::kGolem, kRight, 1});
    CHECK(World(level).gateOpen(2, 1));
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

// Only the player goes into a level's door, and what's behind it is for others to say.
void testLevelDoor() {
    Level level = levelOf({"#######", "#@L|..#", "#######"});
    level.setGround(3, 1, Ground::kGateShut, 2);
    World world(level);
    CHECK(world.levelDoor(2, 1).open && !world.levelDoor(2, 1).beaten);
    world.setLevelDoor(2, 1, {false, true, Medal::kGold});
    world.setLevelDoor(2, 1, {true, true, Medal::kSilver});
    CHECK(world.levelDoor(2, 1).open && world.levelDoor(2, 1).medal == Medal::kSilver);
    CHECK(!world.gateOpen(3, 1));
    world.setOpened(1 << 2);
    CHECK(world.gateOpen(3, 1));
    for (int i = 0; i < 60; ++i)
        world.tick(Direction::kRight);
    CHECK(world.player().x == 5 && world.status() == Status::kPlaying);
    world.setOpened(0);
    CHECK(!world.gateOpen(3, 1));

    World pushed(levelOf({"######", "#@OL.#", "######"}));
    for (int i = 0; i < 60; ++i)
        pushed.tick(Direction::kRight);
    CHECK(pushed.player().x == 1);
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
    CHECK((world.happened() & happening::kSpit) != 0 && world.shots().size() == 1);
    hold(world, kStill, 4 * kVenomTicks);
    CHECK(world.death() == Death::kVenom);

    std::vector<std::string> rows = open;
    rows[1] = "#N.O..@#";
    World hidden(levelOf(rows));
    hold(hidden, kStill, 200);
    CHECK(hidden.status() == Status::kPlaying && hidden.shots().empty());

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
    CHECK(far.shots().empty());
    World near(levelOf({"#####", "##@##", "#N..#", "##.##", "#####"}));
    walk(near, kDown, 2);
    CHECK(near.death() == Death::kVenom);
}

void testStatue() {
    // It looks its way only, and a snake as well, whichever that is.
    for (const ThingKind kind : {ThingKind::kSnake, ThingKind::kStatue})
        for (const Direction d : kDirections) {
            Level level(9, 9);
            level.setThing(4, 4, {kind, d});
            level.setThing(4 + 3 * stepX(d), 4 + 3 * stepY(d), {ThingKind::kPlayer});
            World seen(level);
            hold(seen, kStill, 4 * kVenomTicks);
            CHECK(seen.death() == (kind == ThingKind::kSnake ? Death::kVenom : Death::kDart));
            level.setThing(4, 4, {kind, turned(d, 1)});
            World unseen(level);
            hold(unseen, kStill, kSnakeRestTicks);
            CHECK(unseen.status() == Status::kPlaying && unseen.shots().empty());
        }

    // Its line can't be walked across within ten cells, or slid across within five; a snake's can, from four.
    const auto crosses = [](char shooter, char over, int cells) {
        std::vector<std::string> rows(6, std::string(size_t(cells + 3), '#'));
        for (size_t y = 1; y < 5; ++y)
            rows[y][size_t(cells + 1)] = y == 1 ? '@' : over;
        rows[3].replace(1, size_t(cells), shooter + std::string(size_t(cells - 1), '.'));
        World world(levelOf(rows));
        hold(world, kDown, 3 * kWalkTicks);
        return world.status() == Status::kPlaying;
    };
    CHECK(!crosses('Z', '.', 1) && !crosses('Z', '.', 10) && crosses('Z', '.', 11));
    CHECK(!crosses('Z', '=', 5) && crosses('Z', '=', 6));
    CHECK(!crosses('N', '.', 3) && crosses('N', '.', 4));

    // Stone: it stops the player, who can touch it, and hides behind what it can't see through.
    World touched(levelOf({"#####", "#.@.#", "#.Z.#", "#...#", "#####"}));
    CHECK((touched.happened() & happening::kDart) == 0);
    hold(touched, kDown, 3 * kWalkTicks);
    CHECK(touched.status() == Status::kPlaying && playerAt(touched, 2, 1));
    World hidden(levelOf({"#######", "#Z.O.@#", "#######"}));
    hold(hidden, kStill, 2 * kStatueRestTicks);
    CHECK(hidden.status() == Status::kPlaying && hidden.shots().empty());

    // Its darts light kegs, as venom does.
    World keg(
        levelOf({"################", "#############@##", "#Z............K#", "#############.##", "################"}));
    hold(keg, kDown, 2 * kWalkTicks);
    CHECK((keg.happened() & happening::kDied) == 0 && keg.movers()[1].rest > 0);
}

void testGoals() {
    // The exit wants its gems and a boulder on every goal square; a keg won't do.
    World world(levelOf({"#########", "#@O0..*X#", "#.K0....#", "#########"}));
    CHECK(world.goalsLeft() == 2 && !world.exitOpen());
    walk(world, kRight);
    CHECK(world.goalsLeft() == 1 && !world.exitOpen());
    World both(levelOf({"#########", "#@O0.*X.#", "#########"}));
    hold(both, kRight, kWalkTicks - 1);
    CHECK(both.goalsLeft() == 1);
    both.tick(kRight);
    CHECK(both.goalsLeft() == 0 && (both.happened() & happening::kPlaced) != 0 && !both.exitOpen());
    // Pushed on, it leaves the square empty.
    walk(both, kRight);
    CHECK(both.goalsLeft() == 1 && playerAt(both, 3, 1));

    World gemFirst(levelOf({"#######", "#*@O0X#", "#.....#", "#######"}));
    walk(gemFirst, kLeft);
    CHECK(gemFirst.gemsLeft() == 0 && !gemFirst.exitOpen());
    CHECK((gemFirst.happened() & happening::kExitOpened) == 0);
    walk(gemFirst, kRight);
    hold(gemFirst, kRight, kWalkTicks);
    CHECK(gemFirst.exitOpen() && (gemFirst.happened() & happening::kExitOpened) != 0);

    World keg(levelOf({"######", "#@K0X#", "######"}));
    walk(keg, kRight);
    CHECK(keg.goalsLeft() == 1 && !keg.exitOpen());
}

void testThief() {
    World world(levelOf({"#######", "#@IFq~#", "#######"}));
    walk(world, kRight, 2);
    CHECK(world.wears(ThingKind::kSpikedBoots) && world.wears(ThingKind::kFlippers));
    walk(world, kRight);
    CHECK(playerAt(world, 4, 1) && (world.happened() & happening::kRobbed) != 0);
    CHECK(!world.wears(ThingKind::kSpikedBoots) && !world.wears(ThingKind::kFlippers));
    walk(world, kRight);
    CHECK(world.death() == Death::kDrowned);
    // Nothing worn, nothing taken; keys and gems he leaves.
    World poor(levelOf({"#######", "#@R*q.#", "#######"}));
    walk(poor, kRight, 3);
    CHECK((poor.happened() & happening::kRobbed) == 0 && poor.keys(0) == 1 && poor.gemsLeft() == 0);
    // Boulders, creatures and venom stop at him.
    World boulder(levelOf({"######", "#@Oq.#", "######"}));
    walk(boulder, kRight);
    CHECK(playerAt(boulder, 1, 1));
    World beetle(levelOf({"######", "#Eq.@#", "######"}));
    hold(beetle, kStill, 10 * kBeetleTicks);
    CHECK(beetle.status() == Status::kPlaying);
    World snake(levelOf({"######", "#Nq.@#", "######"}));
    hold(snake, kStill, kSnakeRestTicks);
    CHECK(snake.shots().empty());
}

void testLevers() {
    Level level = levelOf({"#eee#", "#.@.#", "#|..#", "#####"});
    level.setLeverTurn(1, 0, 2);
    level.setLeverTurn(3, 0, 3);
    World world(level);
    const auto pull = [&world](int x) {
        while (world.player().x != x)
            walk(world, world.player().x < x ? kRight : kLeft);
        world.tick(kUp);
        return world.happened();
    };
    // In turn: then the colour is worked, for good. A pull is no move.
    CHECK(pull(2) == happening::kLever && world.pulled(2, 0) && world.moves() == 0 && !world.worked(0));
    CHECK(pull(1) == happening::kLever && !world.gateOpen(1, 2));
    CHECK(pull(3) == (happening::kLever | happening::kGates) && world.gateOpen(1, 2));
    CHECK(pull(1) == 0 && world.gateOpen(1, 2));

    // Out of turn, and all of the colour spring back. Held on, it's one pull.
    World wrong(level);
    wrong.tick(kUp);
    walk(wrong, kRight);
    wrong.tick(kUp);
    CHECK(wrong.happened() == happening::kSprungBack && !wrong.pulled(2, 0) && !wrong.pulled(3, 0));
    wrong.tick(kUp);
    CHECK(wrong.happened() == 0);
    wrong.tick(kStill);
    wrong.tick(kUp);
    CHECK(wrong.happened() == happening::kSprungBack);

    // Those with the same turn go in any order, and other colours don't matter.
    Level any = levelOf({"#eee#", "#.@.#", "#####"});
    any.setGround(1, 0, Ground::kLever, 1);
    any.setLeverTurn(1, 0, 5);
    World same(any);
    walk(same, kRight);
    same.tick(kUp);
    walk(same, kLeft, 2);
    same.tick(kUp);
    CHECK(same.worked(1) && !same.worked(0));
    walk(same, kRight);
    same.tick(kUp);
    CHECK(same.worked(0) && same.worked(1));
}

void testPipes() {
    // Water runs over what's flat as far as it can, and drowns who stops in it, but for a swimmer.
    World world(levelOf({"########", "#6..*..#", "#..@...#", "########"}));
    CHECK(world.flow(2, 1) == kRight && world.flow(6, 1) == kRight && world.flow(1, 1) == kStill);
    hold(world, kUp, kWalkTicks - 1);
    CHECK(world.status() == Status::kPlaying);
    world.tick(kUp);
    CHECK(world.death() == Death::kDrowned && (world.happened() & happening::kSplash) != 0);
    World swimmer(levelOf({"#######", "#@F.###", "###.###", "#6...##", "#######"}));
    walk(swimmer, kRight, 2);
    walk(swimmer, kDown, 2);
    CHECK(swimmer.status() == Status::kPlaying && playerAt(swimmer, 3, 3));

    // Walked into, it breaks, and the floor is dry at once.
    World broken(levelOf({"######", "#6...#", "#@...#", "######"}));
    broken.tick(kUp);
    CHECK(broken.happened() == happening::kPipe && broken.ground(1, 1) == Ground::kPipeBroken && broken.moves() == 0);
    CHECK(broken.flow(2, 1) == kStill);
    walk(broken, kUp);
    CHECK(playerAt(broken, 1, 2));

    // A boulder stops it, and lets it on once it's gone; so does a shut gate. A pit takes it in.
    World boulder(levelOf({"#######", "#6....#", "#..O..#", "#..@..#", "#######"}));
    walk(boulder, kUp);
    CHECK(boulder.flow(2, 1) == kRight && boulder.flow(3, 1) == kStill && boulder.flow(4, 1) == kStill);
    CHECK(World(levelOf({"#####", "#6|.#", "#@..#", "#####"})).flow(3, 1) == kStill);
    CHECK(World(levelOf({"#####", "#6/.#", "#@..#", "#####"})).flow(3, 1) == kRight);
    CHECK(World(levelOf({"#####", "#6_.#", "#@..#", "#####"})).flow(3, 1) == kStill);

    // It puts out fire for good, and jets while it runs over them.
    World fire(levelOf({"######", "#6Jf.#", "#@...#", "######"}));
    CHECK(fire.ground(3, 1) == Ground::kFloor && !fire.burning(2, 1) && fire.flow(4, 1) == kRight);
    fire.tick(kUp);
    CHECK(fire.burning(2, 1) && !fire.burning(3, 1));

    // Creatures stay out of it, and are washed away by it, but for those of stone.
    World beetle(levelOf({"######", "#E..8#", "######", "#@...#", "######"}));
    hold(beetle, kStill, kBeetleTicks);
    CHECK(!beetle.movers()[0].gone);
    World dry(levelOf({"#######", "#E.6..#", "#@....#", "#######"}));
    hold(dry, kStill, 10 * kBeetleTicks);
    CHECK(!dry.movers()[0].gone);
    World stops(levelOf({"#######", "#6.Z..#", "#...@.#", "#######"}));
    CHECK(stops.flow(2, 1) == kRight && stops.flow(4, 1) == kStill);
    World washed(levelOf({"######", "#6s..#", "#.O.E#", "#.@..#", "######"}));
    CHECK(washed.flow(3, 1) == kRight);
    World caught(levelOf({"#####", "#6.E#", "#@..#", "#####"}));
    caught.tick(kStill);
    CHECK(caught.movers()[0].gone);

    // A blast breaks it, too.
    World keg(levelOf({"########", "#6.....#", "##K@...#", "########"}));
    keg.tick(kLeft);
    walk(keg, kRight, 3);
    hold(keg, kStill, kFuseTicks);
    CHECK(keg.ground(1, 1) == Ground::kPipeBroken && keg.status() == Status::kPlaying);
}

void testBeams() {
    // A beam goes on to what stops it; a mirror turns it, and a crystal it reaches works its colour.
    World world(levelOf({"#######", "#]...\\#", "#.@...#", "#.|..c#", "#######"}));
    CHECK(world.beams(2, 1) == (1 << 1 | 1 << 3) && world.beams(5, 1) == (1 << 2 | 1 << 3));
    CHECK(world.lit(5, 3) && world.worked(0) && world.gateOpen(2, 3));
    // The player stands in its way, from the moment they set off.
    world.tick(kUp);
    CHECK(!world.lit(5, 3) && !world.worked(0) && (world.happened() & happening::kGates) != 0);
    hold(world, kUp, kWalkTicks - 1);
    walk(world, kDown);
    CHECK(world.lit(5, 3) && world.status() == Status::kPlaying);

    // Pushed into its place, a mirror turns it once it's at rest. Boulders and creatures stop it.
    World pushed(levelOf({"######", "#]...#", "#@...#", "##.Q.#", "##.@.#", "##.c.#", "######"}));
    CHECK(pushed.beams(4, 1) != 0);
    World mirror(levelOf({"#####", "#.c.#", "#...#", "#]..#", "#.Q.#", "#.@.#", "#####"}));
    hold(mirror, kUp, kWalkTicks - 1);
    CHECK(mirror.beams(3, 3) == 0 && !mirror.lit(2, 1));
    mirror.tick(kUp);
    CHECK(mirror.lit(2, 1) && mirror.movers()[0].kind == ThingKind::kMirrorRising);
    CHECK(World(levelOf({"#####", "#]Oc#", "#@..#", "#####"})).beams(3, 1) == 0);
    CHECK(World(levelOf({"#####", "#]Zc#", "#@..#", "#####"})).beams(3, 1) == 0);

    // All four ways a beam can come to each.
    for (const Direction d : kDirections) {
        CHECK(reflected(ThingKind::kMirrorRising, d) == turned(d, stepX(d) != 0 ? 3 : 1));
        CHECK(reflected(ThingKind::kMirrorFalling, d) == turned(d, stepX(d) != 0 ? 1 : 3));
    }

    // The bars of a gate let it through: one that shuts doesn't cut it off.
    World gate(levelOf({"######", "#]/.c#", "#@...#", "######"}));
    hold(gate, kStill, 3);
    CHECK(gate.lit(4, 1) && !gate.gateOpen(2, 1) && gate.happened() == 0);
    // A wall, a door and an ice corner's wall don't.
    CHECK(!World(levelOf({"#####", "#]rc#", "#@..#", "#####"})).lit(3, 1));
    CHECK(!World(levelOf({"#####", "#]7c#", "#@..#", "#####"})).lit(3, 1));
    // Its light harms nobody, and mirrors round a square don't hold it for ever.
    World square(levelOf({"#######", "#.Q.\\.#", "#]....#", "#.\\.Q@#", "#######"}));
    hold(square, kUp, kWalkTicks);
    CHECK(square.status() == Status::kPlaying);

    // A mirror is no boulder: it sinks, and doesn't count on a goal square.
    World sinks(levelOf({"######", "#@Q~.#", "######"}));
    walk(sinks, kRight);
    CHECK(sinks.movers()[0].gone && sinks.ground(3, 1) == Ground::kWater);
    World goal(levelOf({"######", "#@Q0X#", "######"}));
    walk(goal, kRight);
    CHECK(goal.goalsLeft() == 1);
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
                                            {"teleporters", [](const auto &) { testTeleporters(); }},
                                            {"worn", [](const auto &) { testWorn(); }},
                                            {"crumbling", [](const auto &) { testCrumbling(); }},
                                            {"one way", [](const auto &) { testOneWay(); }},
                                            {"kegs", [](const auto &) { testKegs(); }},
                                            {"fire", [](const auto &) { testFire(); }},
                                            {"jets", [](const auto &) { testJets(); }},
                                            {"mines", [](const auto &) { testMines(); }},
                                            {"traps", [](const auto &) { testTraps(); }},
                                            {"ice corners", [](const auto &) { testIceCorners(); }},
                                            {"the dark", [](const auto &) { testTheDark(); }},
                                            {"treasures", [](const auto &) { testTreasures(); }},
                                            {"gem gates", [](const auto &) { testGemGates(); }},
                                            {"dirt", [](const auto &) { testDirt(); }},
                                            {"hidden walls", [](const auto &) { testHiddenWalls(); }},
                                            {"burrows", [](const auto &) { testBurrows(); }},
                                            {"thin walls", [](const auto &) { testThinWalls(); }},
                                            {"boulder makers", [](const auto &) { testMakers(); }},
                                            {"spears", [](const auto &) { testSpears(); }},
                                            {"golem", [](const auto &) { testGolem(); }},
                                            {"link colours", [](const auto &) { testLinkColors(); }},
                                            {"sign", [](const auto &) { testSign(); }},
                                            {"time limit", [](const auto &) { testTimeLimit(); }},
                                            {"creatures", [](const auto &) { testCreatures(); }},
                                            {"caught", [](const auto &) { testCaught(); }},
                                            {"snake", [](const auto &) { testSnake(); }},
                                            {"statue", [](const auto &) { testStatue(); }},
                                            {"goals", [](const auto &) { testGoals(); }},
                                            {"thief", [](const auto &) { testThief(); }},
                                            {"levers", [](const auto &) { testLevers(); }},
                                            {"pipes", [](const auto &) { testPipes(); }},
                                            {"beams", [](const auto &) { testBeams(); }},
                                            {"no player", [](const auto &) { testNoPlayer(); }},
                                            {"level door", [](const auto &) { testLevelDoor(); }},
                                        });
