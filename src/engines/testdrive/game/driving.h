// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The driving: the car, the road under it, the traffic and the police, with
// the original's whole numbers. See docs/engines/testdrive/systems/driving.md.

#include "common/types.h"
#include "engines/testdrive/formats/car.h"
#include "engines/testdrive/formats/program.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace reluva::testdrive {

/** What the player does at a step of the driving. */
struct Controls {
    /** As a joystick's: 0 for none, 1 forwards, and on clockwise to 8. Forwards is the throttle, back the brake. */
    int direction = 0;
    bool button = false;      ///< Held, the direction moves the gear lever instead of the car.
    bool leave = false;       ///< Ends the drive.
    bool joystick = false;    ///< One is in use.
    bool switchLever = false; ///< Has a joystick move the lever from place to place, or stops that.
    bool showLever = false;   ///< Has the gear lever stay in sight, or stops that.
    /** A key typed that does nothing here, as DOS gives it. In neutral it can still matter: see letClutchUp. */
    uint16_t strayKey = 0;
    /** The gear a shifter is in, 0 for neutral, which the lever goes straight to. The original knew of none. */
    std::optional<int> gear = {};
};

/** How a drive stands. */
enum class Outcome : uint8_t { kDriving, kLeft, kRoadEnd, kWrecked };

/** What the police car is doing, numbered as the original does; nothing there sets 4. */
enum class Police : uint8_t {
    kNone,
    kChasing,
    kOvertaking,   ///< Going round a car that's between us.
    kPassing,      ///< Going round us, to stop in front.
    kStopping = 5, ///< In front, slowing down.
    kTicket,       ///< Stopped, then driving off.
    kAlerted       ///< The radar has us, and the car is still to come.
};

/** What the tyres are to be heard doing. */
enum class TyreNoise : uint8_t { kNone, kSpinning, kSkidding };

/** A car, or something else on the road. */
struct RoadThing {
    int place = 0;  ///< Its stretch of the road, or 0 if it isn't there.
    int into = 0;   ///< How far into that, below Driving::kStretch.
    int kind = 0;   ///< Oncoming cars are 0 to 4, those going our way 5 to 9, and obstacles 0 to 3.
    int across = 0; ///< An obstacle's place across the road, 0 to 3.
};

/** Everything that changes in a drive. */
struct DrivingState {
    /**
     * Where each kind of thing is in `things`. They're one list because the
     * original's are: it copies too much when a car leaves (dropFirstCar).
     */
    static constexpr size_t kOncoming = 0;
    static constexpr size_t kSameWay = 5;
    static constexpr size_t kUnused = 10;
    static constexpr size_t kRadar = 11;
    static constexpr size_t kObstacle = 12;
    static constexpr size_t kThings = 13;
    static constexpr int kMostSameWay = 5;

    size_t stage = 0;
    bool demonstration = false;
    Outcome outcome = Outcome::kDriving;
    int carsLeft = 5;
    int time = 0;         ///< In steps, from the first change of gear.
    bool started = false; ///< The gear has been changed.
    unsigned ticks = 0;

    uint16_t speed = 0;      ///< In 1/256ths of a mile an hour.
    int speedChange = 0;     ///< By how much it changed at this step, either way.
    int revs = 0;            ///< A minute.
    int noteRevs = 0;        ///< The revs the engine is heard at.
    int gear = 0;            ///< 0 for neutral.
    uint16_t ratio = 0;      ///< The gear's.
    bool clutchDown = false; ///< The pedal's: the engine turns by itself.
    bool leverHeld = false;  ///< The button has moved the lever, and is to be let go before it does again.
    bool leverMoving = false;
    Point lever; ///< Where the gear lever is on the screen.
    Point leverTo;
    bool leverByPlace = false; ///< A joystick moves the lever from place to place (CarFigures::leverMoves).
    uint8_t leverPlace = 1;

    int place = 0;  ///< The stretch of the road the car is on.
    int into = 0;   ///< How far into it.
    int across = 0; ///< 0 in the middle of the road, below it in our lane, above it in the other.
    int steering = 0;
    int curve = 0;   ///< The stretch's, in the steering's 1/256ths of a degree.
    int heading = 0; ///< Where the car is going, against the road, in 1/256ths of a degree.
    int view = 0;    ///< Where it points, the same but in a skid.
    bool skidding = false;
    int wheelspin = 0; ///< For how many steps yet the tyres are heard spinning.
    TyreNoise noise = TyreNoise::kNone;
    size_t limit = 0;         ///< Which of the three speed limits holds here.
    uint8_t stretchCount = 0; ///< Stretches passed since the program started, for the road's moving lines.

    std::array<RoadThing, kThings> things;
    int oncomingCars = 0; ///< The nearest is last in the list.
    int sameWayCars = 0;  ///< The furthest ahead is first.

    Police police = Police::kNone;
    int policeSpeed = 0; ///< In miles an hour.
    int policePlace = 0;
    int policeInto = 0;
    int policeTimer = 0;
    uint8_t policePatience = 0; ///< For how many steps yet it stays behind us.
    int policeAcross = 0;       ///< How far it's over in the other lane, of 16.
    uint8_t carsBetween = 0;    ///< How many of the cars going our way are in front of it, by its own count.

    std::array<uint8_t, 256> randoms{}; ///< Each changes as it's used.
    uint8_t randomPlace = 0;

    // Only for drawing it.
    bool leverShown = false;       ///< It stays in sight.
    bool leverMoved = false;       ///< At this step, or tried to.
    int leverInSightFor = 0;       ///< For how many steps from this one the lever is, or 0 if that's as it was.
    bool instrumentsMoved = false; ///< At this step the speed or revs were worked out.
    bool policeSent = false;       ///< At this step the police car set off after us.
};

/**
 * The game's driving, 100 ticks a second, of which every eighth is a step.
 * With the same ticks and controls it's the same drive. It keeps its state
 * from one stage to the next, as the original does.
 */
class Driving {
public:
    static constexpr int kStretch = 90; ///< How long a stretch of road is: at 1 mile an hour, 90 steps.
    static constexpr int kStart = 45;   ///< The stretch a stage starts at.
    static constexpr int kTicksPerStep = 8;
    static constexpr int kAhead = 40; ///< How far ahead, in stretches, things on the road come into play.

    /** `program` has to outlive this. */
    explicit Driving(const Program &program);

    /** Puts a car (which has to outlive the stage) at the start of a stage, from 0. A demonstration drives itself. */
    void startStage(const CarFigures &car, size_t stage, bool demonstration = false);

    /** How many cars there are yet, with the one that's driven. */
    void setCarsLeft(int cars) { _s.carsLeft = cars; }
    /** After a wreck: another car where the last one was. False if there are none left. */
    bool nextCar();

    /** One tick. The controls count only at a step, for which it returns true. A wrecked car's do nothing. */
    bool tick(const Controls &controls);

    /** How many the car has, without neutral. */
    int gears() const { return _car->gears; }
    const DrivingState &state() const { return _s; }
    /** Goes on from `state`, whose stage and places on the road have to be the program's. */
    void setState(const DrivingState &state) { _s = state; }

private:
    void resetCar();
    void step(const Controls &controls);
    uint8_t nextRandom();

    // The controls, the lever and the engine (driving.cpp).
    void work(const Controls &controls);
    void switchLever();
    uint8_t leverPlaceInGear() const;
    bool shiftTo(int gear);
    void letClutchUp(uint16_t strayKey);
    void moveLeverFrom(int direction, bool joystick);
    void steer(int way);
    bool moveLever();
    bool jerk(int revsBefore, int revsNow);
    void runEngine(int pedal);
    void loseSpeed(int amount);
    void matchRevs();

    // The road (driving.cpp).
    void move();
    void testGrip();
    void pullOver();
    void enterStretch();
    bool lookAhead();
    int mph() const { return _s.speed >> 8; }
    const RoadKind &roadKind(int place) const;

    // The traffic and the police (traffic.cpp).
    bool isPulledOver() const;
    void bringIntoPlay(uint8_t object);
    void moveOncomingCars();
    void moveSameWayCars();
    void movePolice();
    void movePoliceAhead();
    void goRound(int place, int into, int step);
    RoadThing carBeforePolice() const;
    void dropCars();
    void dropFirstCar();
    void watchRadar();
    void sendPolice();
    RoadThing &sameWayCar(size_t i) { return _s.things[DrivingState::kSameWay + i]; }

    const Program &_program;
    const CarFigures *_car = nullptr;
    DrivingState _s;
    int _placeBefore = 0;     ///< Where the car was before this step.
    RoadThing _oncomingDrawn; ///< The first oncoming car as last drawn (dropFirstCar).
};

} // namespace reluva::testdrive
