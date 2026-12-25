// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive's driving, on roads and with a car made here. That it gives
// the original's numbers is checked with the original's program
// (tools/testdrive-re/).

#include "engines/testdrive/game/driving.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <utility>

using namespace reluva;
using namespace reluva::testdrive;

namespace {

constexpr Controls kNothing;
constexpr Controls kThrottle{.direction = 1};
constexpr Controls kBrake{.direction = 5};
constexpr Controls kGearUp{.direction = 1, .button = true};
constexpr Controls kGearDown{.direction = 5, .button = true};
constexpr size_t kLength = 1000;
constexpr int kOurLane = -117;

/** A straight road of `kLength` stretches, but for what's put on it. */
struct Road {
    Program program;
    uint8_t kinds = 1;

    Road() {
        for (auto &road : program.roads)
            road.assign(kLength, 0);
        // Numbers of 128 and more, so that whatever may be there is.
        program.randoms.fill(0xff);
    }
    void put(size_t place, RoadKind kind, size_t count = 1) {
        program.roadKinds[kinds] = kind;
        std::fill_n(program.roads[0].begin() + std::ptrdiff_t(place), count, kinds);
        ++kinds;
    }
};

CarFigures makeCar() {
    CarFigures car;
    car.gears = 3;
    car.redLine = 8000;
    car.grip = 5000;
    car.slide = 20;
    car.ratios = {0, 40000, 20000, 12000};
    car.leverInGear = {Point{100, 50}, {88, 38}, {88, 62}, {112, 38}};
    car.leverAt = {Point{88, 38}, {100, 50}, {112, 38}};
    car.gearAt = {1, 0, 3};
    car.leverMoves[3] = {1, 2, 2};
    car.torque.fill(100);
    return car;
}

/** A drive on `road`, from its start. */
struct Drive {
    CarFigures car = makeCar();
    Driving driving;

    explicit Drive(const Road &road, bool demonstration = false) : driving(road.program) {
        driving.startStage(car, 0, demonstration);
    }
    const DrivingState &state() const { return driving.state(); }
    void step(const Controls &controls, int count = 1) {
        for (int i = 0; i < count; ++i)
            while (!driving.tick(controls) && state().outcome != Outcome::kWrecked) {}
    }
    template<class Change>
    void change(Change change) {
        DrivingState state = driving.state();
        change(state);
        driving.setState(state);
    }
    /** At `mph` in its highest gear. */
    void cruise(int mph) {
        change([&](DrivingState &s) {
            s.gear = 3;
            s.ratio = 12000;
            s.speed = uint16_t(mph * 256);
            s.revs = 3000;
        });
    }
};

void testClock() {
    const Road road;
    Drive drive(road);
    CHECK(drive.state().place == 45 && drive.state().across == kOurLane && drive.state().revs == 800);
    int steps = 0;
    for (int i = 0; i < 100; ++i)
        steps += drive.driving.tick(kNothing) ? 1 : 0;
    CHECK(steps == 12 && drive.state().ticks == 100);
    // The time runs from the first change of gear.
    CHECK(drive.state().time == 0);
    drive.step(kGearUp, 5);
    CHECK(drive.state().time == 4);
}

void testGears() {
    const Road road;
    Drive drive(road);
    // The lever goes 6 pixels a step: 12 across and 12 up.
    drive.step(kGearUp, 3);
    CHECK(drive.state().leverMoving && drive.state().lever.x == 88 && drive.state().lever.y == 44);
    drive.step(kGearUp);
    CHECK(!drive.state().leverMoving && drive.state().gear == 1 && drive.state().ratio == 40000);
    // Held on to, the button doesn't change up again; let go, it can.
    drive.step(kGearUp, 10);
    CHECK(drive.state().gear == 1 && drive.state().clutchDown);
    drive.step(kThrottle);
    CHECK(!drive.state().clutchDown);
    drive.step(kThrottle, 10);
    const int slow = drive.state().speed;
    CHECK(slow > 0 && drive.state().revs == std::max(800, slow * 40000 >> 16));
    drive.step(kGearUp);
    drive.step(kNothing, 10);
    CHECK(drive.state().gear == 2 && !drive.state().leverMoving);
    // In gear it neither speeds up nor slows by itself.
    const int steady = drive.state().speed;
    drive.step(kNothing, 20);
    CHECK(drive.state().speed == steady);
    drive.step(kBrake);
    CHECK(drive.state().speed == std::max(0, steady - 772));
    drive.step(kGearDown);
    drive.step(kNothing, 10);
    CHECK(drive.state().gear == 1);
    // There's no gear above the last, nor below neutral.
    drive.cruise(60);
    drive.step(kGearUp);
    CHECK(drive.state().gear == 3 && !drive.state().leverHeld);
    Drive other(road);
    other.step(kGearDown);
    CHECK(other.state().gear == 0 && !other.state().leverMoving);
}

void testEngine() {
    const Road road;
    Drive neutral(road);
    // It falls by 300 of the 800 again.
    neutral.step(kThrottle, 13);
    CHECK(neutral.state().outcome == Outcome::kDriving && neutral.state().revs == 7600);
    neutral.step(kThrottle);
    CHECK(neutral.state().outcome == Outcome::kWrecked);
    CHECK(!neutral.driving.tick(kThrottle));
    // Down a gear too soon.
    Drive fast(road);
    fast.cruise(120);
    fast.step(kGearDown, 10);
    CHECK(fast.state().gear == 2 && fast.state().outcome == Outcome::kWrecked);
    // The clutch let up with a key typed in neutral, as the original has it.
    Drive standing(road);
    standing.step(kGearDown);
    standing.step({.strayKey = 0x1071});
    CHECK(standing.state().speed >> 8 == 250 && standing.state().gear == 0);
    standing.step(kNothing);
    CHECK(standing.state().place > 45);
}

void testLeverByPlace() {
    const Road road;
    Drive drive(road);
    drive.step({.switchLever = true});
    CHECK(drive.state().leverByPlace && drive.state().leverPlace == 1);
    // Only for a joystick: to the right, by its own list of places.
    drive.step({.direction = 3, .button = true});
    CHECK(!drive.state().leverMoving);
    drive.step({.direction = 3, .button = true, .joystick = true});
    CHECK(drive.state().leverMoving && drive.state().leverPlace == 2 && drive.state().gear == 3);
    drive.step(kNothing, 10);
    CHECK(!drive.state().leverMoving && drive.state().lever.x == 112 && drive.state().lever.y == 38);
    drive.step({.switchLever = true});
    CHECK(!drive.state().leverByPlace);
    drive.step({.switchLever = true});
    CHECK(drive.state().leverPlace == 2);
}

void testCurve() {
    Road road;
    road.put(60, {.curve = 8}, 200);
    Drive drive(road);
    drive.cruise(60);
    drive.step(kNothing, 200);
    CHECK(drive.state().outcome == Outcome::kWrecked && drive.state().across > 612);
    // Steering against it keeps the car on the road: it holds at 2 degrees.
    Drive steered(road);
    steered.cruise(30);
    while (steered.state().place < 150)
        steered.step(steered.state().curve != 0 && steered.state().steering > -512 ? Controls{.direction = 3}
                                                                                   : kNothing);
    CHECK(steered.state().outcome == Outcome::kDriving && steered.state().steering == -512);
    CHECK(steered.state().heading == 0);
    // Too fast for the tyres, it skids, and slows.
    Drive skidding(road);
    skidding.cruise(140);
    skidding.change([](DrivingState &s) { s.steering = 2000; });
    skidding.step(kNothing);
    CHECK(skidding.state().skidding && skidding.state().noise == TyreNoise::kSkidding);
    CHECK(skidding.state().view > skidding.state().heading);
    const int before = skidding.state().speed;
    skidding.step(kThrottle);
    CHECK(skidding.state().speed == before - 48);
}

void testRoadEnd() {
    const Road road;
    Drive drive(road);
    drive.cruise(60);
    drive.change([](DrivingState &s) { s.place = int(kLength) - 45; });
    drive.step(kThrottle, 10);
    CHECK(drive.state().outcome == Outcome::kRoadEnd);
    // It pulls over and stops by itself, whatever the keys say.
    drive.step(kThrottle, 100);
    CHECK(drive.state().speed == 0 && drive.state().gear == 1 && drive.state().place < int(kLength));
    CHECK(drive.state().across < kOurLane + 40);
    // Wrecked within sight of the end, the next car still finds it.
    drive.change([](DrivingState &s) { s.outcome = Outcome::kWrecked; });
    CHECK(drive.driving.nextCar());
    CHECK(drive.state().outcome == Outcome::kDriving && drive.state().carsLeft == 4);
    drive.cruise(30);
    drive.step(kNothing, 5);
    CHECK(drive.state().outcome == Outcome::kRoadEnd);
}

void testNextCar() {
    const Road road;
    Drive drive(road);
    drive.cruise(60);
    drive.step(kThrottle, 50);
    const int place = drive.state().place;
    const int time = drive.state().time;
    CHECK(drive.driving.nextCar());
    CHECK(drive.state().place == place && drive.state().speed == 0 && drive.state().gear == 0);
    CHECK(drive.state().time == time + 240);
    for (int left = 3; left > 0; --left)
        CHECK(drive.driving.nextCar() && drive.state().carsLeft == left);
    CHECK(!drive.driving.nextCar());
}

void testOncoming() {
    Road road;
    road.put(100, {.object = 0x12});
    // Into the car, in its lane; and past it in ours.
    for (const auto &[across, met] : {std::pair{200, true}, {kOurLane, false}}) {
        Drive drive(road);
        drive.cruise(50);
        drive.change([&](DrivingState &s) { s.across = across; });
        while (drive.state().oncomingCars == 0)
            drive.step(kNothing);
        // 55 stretches ahead, and it has come 25 units nearer already.
        CHECK(drive.state().things[0].place == 114 && drive.state().things[0].into == 65);
        CHECK(drive.state().things[0].kind == 2);
        drive.step(kNothing);
        CHECK(drive.state().things[0].place == 114 && drive.state().things[0].into == 40);
        drive.step(kNothing, 300);
        CHECK((drive.state().outcome == Outcome::kWrecked) == met);
        CHECK(met || drive.state().oncomingCars == 0);
    }
}

void testSameWay() {
    Road road;
    road.put(100, {.object = 0x18});
    Drive behind(road);
    behind.cruise(60);
    behind.step(kNothing, 300);
    CHECK(behind.state().outcome == Outcome::kWrecked);
    CHECK(behind.state().things[5].kind == 5);
    // Passed in the other lane, it stays behind, and is forgotten.
    Drive passing(road);
    passing.cruise(60);
    passing.change([](DrivingState &s) { s.across = 150; });
    passing.step(kNothing, 300);
    CHECK(passing.state().outcome == Outcome::kDriving && passing.state().sameWayCars == 0);
    // None in a demonstration.
    Drive demonstration(road, true);
    demonstration.step(kNothing, 200);
    CHECK(demonstration.state().sameWayCars == 0 && demonstration.state().place > 100);
}

// Whether something is there is a draw, by the top two bits of what the road has.
void testChance() {
    Road road;
    road.put(100, {.object = int8_t(0x90)});
    road.program.randoms.fill(0x3f); // which gives 0x7f, below 0x80
    Drive drive(road);
    drive.cruise(60);
    drive.step(kNothing, 60);
    CHECK(drive.state().place > 70 && drive.state().oncomingCars == 0);
    CHECK(drive.state().randoms[255] == 0x7f);
}

void testRadar() {
    Road road;
    road.put(50, {.object = 6}); // 55 miles an hour
    road.put(100, {.object = 1});
    // Within the limit nobody minds.
    Drive slow(road);
    slow.cruise(64);
    slow.step(kNothing, 200);
    CHECK(slow.state().place > 145 && slow.state().police == Police::kNone && slow.state().limit == 1);

    Drive fast(road);
    fast.cruise(66);
    const auto until = [&](Police what, const Controls &controls) {
        for (int i = 0; i < 1000 && fast.state().police != what; ++i)
            fast.step(controls);
        CHECK(fast.state().police == what);
    };
    until(Police::kAlerted, kNothing);
    CHECK(fast.state().place >= 132 && fast.state().place <= 134);
    CHECK(!fast.state().policeSent);
    until(Police::kChasing, kNothing);
    CHECK(fast.state().policeSent);
    Driving next = fast.driving;
    CHECK(next.nextCar() && !next.state().policeSent && next.state().police == Police::kNone);
    CHECK(fast.state().policePlace == fast.state().place - 10 && fast.state().policeSpeed == 60);
    until(Police::kPassing, kBrake);
    // From here the throttle does nothing, and the car goes over to the edge.
    until(Police::kStopping, kThrottle);
    CHECK(fast.state().policePlace > fast.state().place);
    until(Police::kTicket, kThrottle);
    CHECK(fast.state().speed == 0 && fast.state().policeTimer == 60);
    until(Police::kNone, kThrottle);
    CHECK(fast.state().outcome == Outcome::kDriving && fast.state().carsLeft == 5);
}

void testRunningIntoPolice() {
    const Road road;
    Drive drive(road);
    drive.cruise(60);
    drive.change([](DrivingState &s) {
        s.police = Police::kStopping;
        s.policePlace = s.place + 1;
        s.policeSpeed = 10;
        s.policeTimer = 60;
    });
    drive.step(kNothing, 5);
    CHECK(drive.state().outcome == Outcome::kWrecked && drive.state().carsLeft == 1);
    CHECK(!drive.driving.nextCar());
}

// A car that gets away with four behind it takes the radar trap's place in the list along.
void testDroppedCar() {
    const Road road;
    Drive drive(road);
    drive.cruise(10);
    drive.change([](DrivingState &s) {
        s.sameWayCars = 5;
        for (int i = 0; i < 5; ++i)
            s.things[DrivingState::kSameWay + size_t(i)] = {s.place + 62 - i * 10, 0, 5 + i, 0};
        s.things[DrivingState::kRadar].place = s.place + 30;
        s.things[DrivingState::kObstacle] = {s.place + 20, 0, 1, 2};
    });
    drive.step(kNothing);
    CHECK(drive.state().sameWayCars == 4 && drive.state().things[DrivingState::kSameWay].kind == 6);
    CHECK(drive.state().things[DrivingState::kUnused].place == 75);
    CHECK(drive.state().things[DrivingState::kRadar].place == 65);
    CHECK(drive.state().things[DrivingState::kObstacle].place == 0);
}

void testDemonstration() {
    Road road;
    road.put(100, {.curve = 12}, 60);
    Drive drive(road, true);
    for (int i = 0; i < 2000 && drive.state().outcome == Outcome::kDriving; ++i)
        drive.step(kNothing);
    CHECK(drive.state().outcome == Outcome::kRoadEnd && drive.state().gear == 3);
    Drive left(road, true);
    left.step(kNothing, 20);
    CHECK(left.state().leverInSightFor == 10);
    left.step(kThrottle);
    CHECK(left.state().outcome == Outcome::kLeft);
}

// What only the drawing takes from a step.
void testForDrawing() {
    const Road road;
    Drive drive(road);
    CHECK(!drive.state().leverShown && drive.state().leverInSightFor == 13);
    drive.step(kNothing);
    CHECK(drive.state().leverInSightFor == 0 && drive.state().instrumentsMoved && !drive.state().leverMoved);
    drive.step({.showLever = true});
    CHECK(drive.state().leverShown);
    drive.step(kGearUp);
    CHECK(drive.state().leverShown && drive.state().leverMoved && drive.state().leverInSightFor == 13);
    drive.step({.showLever = true});
    CHECK(!drive.state().leverShown && drive.state().leverInSightFor == 0);
}

} // namespace

static const test::Suite kSuite("testdrive.unit.driving",
                                {{"clock", [](const std::filesystem::path &) { testClock(); }},
                                 {"for drawing", [](const std::filesystem::path &) { testForDrawing(); }},
                                 {"gears", [](const std::filesystem::path &) { testGears(); }},
                                 {"engine", [](const std::filesystem::path &) { testEngine(); }},
                                 {"lever by place", [](const std::filesystem::path &) { testLeverByPlace(); }},
                                 {"curve", [](const std::filesystem::path &) { testCurve(); }},
                                 {"road end", [](const std::filesystem::path &) { testRoadEnd(); }},
                                 {"next car", [](const std::filesystem::path &) { testNextCar(); }},
                                 {"oncoming", [](const std::filesystem::path &) { testOncoming(); }},
                                 {"same way", [](const std::filesystem::path &) { testSameWay(); }},
                                 {"chance", [](const std::filesystem::path &) { testChance(); }},
                                 {"radar", [](const std::filesystem::path &) { testRadar(); }},
                                 {"into the police", [](const std::filesystem::path &) { testRunningIntoPolice(); }},
                                 {"dropped car", [](const std::filesystem::path &) { testDroppedCar(); }},
                                 {"demonstration", [](const std::filesystem::path &) { testDemonstration(); }}});
