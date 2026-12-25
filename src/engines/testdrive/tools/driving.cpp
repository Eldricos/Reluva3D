// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Test Drive commands for the driving, without a picture:
// every car over every stage with made-up drivers, and one drive as a
// script says, number by number, to compare with the original's own
// (tools/testdrive-re/).

#include "common/random.h"
#include "devtools/tool.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game_data.h"
#include "engines/testdrive/tools/checksum.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <span>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::testdrive;

/** A number of the driving's by name, to print and to set. */
struct Field {
    const char *name;
    int (*get)(const DrivingState &);
    void (*set)(DrivingState &, int);
};

#define RELUVA_FIELD(member)                                                                                           \
    Field {                                                                                                            \
        #member, [](const DrivingState &s) { return int(s.member); },                                                  \
            [](DrivingState &s, int value) { s.member = decltype(s.member)(value); }                                   \
    }

constexpr std::array kFields = {
    RELUVA_FIELD(outcome),     RELUVA_FIELD(carsLeft),     RELUVA_FIELD(time),           RELUVA_FIELD(started),
    RELUVA_FIELD(speed),       RELUVA_FIELD(speedChange),  RELUVA_FIELD(revs),           RELUVA_FIELD(noteRevs),
    RELUVA_FIELD(gear),        RELUVA_FIELD(ratio),        RELUVA_FIELD(clutchDown),     RELUVA_FIELD(leverHeld),
    RELUVA_FIELD(leverMoving), RELUVA_FIELD(lever.x),      RELUVA_FIELD(lever.y),        RELUVA_FIELD(leverTo.x),
    RELUVA_FIELD(leverTo.y),   RELUVA_FIELD(leverByPlace), RELUVA_FIELD(leverPlace),     RELUVA_FIELD(place),
    RELUVA_FIELD(into),        RELUVA_FIELD(across),       RELUVA_FIELD(steering),       RELUVA_FIELD(curve),
    RELUVA_FIELD(heading),     RELUVA_FIELD(view),         RELUVA_FIELD(skidding),       RELUVA_FIELD(wheelspin),
    RELUVA_FIELD(noise),       RELUVA_FIELD(limit),        RELUVA_FIELD(stretchCount),   RELUVA_FIELD(oncomingCars),
    RELUVA_FIELD(sameWayCars), RELUVA_FIELD(police),       RELUVA_FIELD(policeSpeed),    RELUVA_FIELD(policePlace),
    RELUVA_FIELD(policeInto),  RELUVA_FIELD(policeTimer),  RELUVA_FIELD(policePatience), RELUVA_FIELD(policeAcross),
    RELUVA_FIELD(carsBetween), RELUVA_FIELD(randomPlace),
};
#undef RELUVA_FIELD

std::vector<int> numbers(const DrivingState &state) {
    std::vector<int> out;
    for (const Field &field : kFields)
        out.push_back(field.get(state));
    for (const RoadThing &thing : state.things)
        for (const int number : {thing.place, thing.into, thing.kind, thing.across})
            out.push_back(number);
    return out;
}

// "revs", or "things.3.place"; false if there's none of that name.
bool setNumber(DrivingState &state, const std::string &name, int value) {
    for (const Field &field : kFields)
        if (name == field.name) {
            field.set(state, value);
            return true;
        }
    for (size_t i = 0; i < state.things.size(); ++i) {
        RoadThing &thing = state.things[i];
        const std::string start = "things." + std::to_string(i) + ".";
        for (const auto &[part, number] : {std::pair{"place", &thing.place},
                                           {"into", &thing.into},
                                           {"kind", &thing.kind},
                                           {"across", &thing.across}})
            if (name == start + part) {
                *number = value;
                return true;
            }
    }
    return false;
}

void printNames() {
    for (const Field &field : kFields)
        std::printf("%s ", field.name);
    for (size_t i = 0; i < DrivingState::kThings; ++i)
        std::printf("things.%zu.place things.%zu.into things.%zu.kind things.%zu.across ", i, i, i, i);
    std::printf("\n");
}

void printNumbers(const DrivingState &state) {
    for (const int number : numbers(state))
        std::printf("%d ", number);
    std::printf("\n");
}

void stepOnce(Driving &driving, const Controls &controls) {
    while (driving.state().outcome != Outcome::kWrecked && !driving.tick(controls)) {}
}

bool openGame(const char *dir, GameData &data) {
    const Error err = data.open(dir);
    if (err)
        std::fprintf(stderr, "%s: %s\n", dir, err.message.c_str());
    return !err;
}

// A step's controls, as a script has them: the direction, then words.
bool readControls(std::istringstream &words, Controls &out) {
    out = {};
    if (!(words >> out.direction) || out.direction < 0 || out.direction > 8)
        return false;
    std::string word;
    int key = 0;
    while (words >> word) {
        if (word == "button")
            out.button = true;
        else if (word == "joystick")
            out.joystick = true;
        else if (word == "lever")
            out.switchLever = true;
        else if (word == "leave")
            out.leave = true;
        else if (word == "key" && words >> key)
            out.strayKey = uint16_t(key);
        else
            return false;
    }
    return true;
}

std::string controlsText(const Controls &controls) {
    std::string out = "step " + std::to_string(controls.direction);
    if (controls.button)
        out += " button";
    if (controls.joystick)
        out += " joystick";
    if (controls.switchLever)
        out += " lever";
    if (controls.leave)
        out += " leave";
    if (controls.strayKey != 0)
        out += " key " + std::to_string(controls.strayKey);
    return out;
}

// One line of a script; false if it can't be done. A script's lines are:
//   stage <car> <stage> [demonstration]    both from 1
//   car                                    the next one, after a wreck
//   set <number> <value>...                by the names that drive prints first
//   step <direction> [button] [joystick] [lever] [leave] [key <as DOS gives it>]
bool follow(const std::string &line, const GameData &data, Driving &driving) {
    std::istringstream words(line);
    std::string what;
    words >> what;
    if (what == "stage") {
        size_t car = 0;
        size_t stage = 0;
        std::string demonstration;
        if (!(words >> car >> stage) || car < 1 || car > data.cars.size() || stage < 1 || stage > Program::kStages)
            return false;
        words >> demonstration;
        driving.startStage(data.cars[car - 1].figures, stage - 1, demonstration == "demonstration");
    } else if (what == "car") {
        driving.nextCar();
    } else if (what == "set") {
        DrivingState state = driving.state();
        std::string name;
        int value = 0;
        while (words >> name >> value)
            if (!setNumber(state, name, value))
                return false;
        driving.setState(state);
    } else if (what == "step") {
        Controls controls;
        if (!readControls(words, controls))
            return false;
        stepOnce(driving, controls);
    } else {
        return false;
    }
    return true;
}

int cmdDrive(int argc, char **argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool testdrive drive <game folder> <script>\n");
        return 2;
    }
    GameData data;
    if (!openGame(argv[2], data))
        return 1;
    std::ifstream script(argv[3]);
    if (!script) {
        std::fprintf(stderr, "can't read %s\n", argv[3]);
        return 1;
    }
    Driving driving(data.program);
    printNames();
    std::string line;
    bool started = false;
    for (int number = 1; std::getline(script, line); ++number) {
        started = started || line.starts_with("stage");
        if (!started || !follow(line, data, driving)) {
            std::fprintf(stderr, "%s: line %d isn't one of a script's: %s\n", argv[3], number, line.c_str());
            return 1;
        }
        printNumbers(driving.state());
    }
    return 0;
}

/** How a made-up driver drives. */
struct Driver {
    const char *name;
    int overLimit;     // miles an hour
    int changesUpAt;   // of a hundred, how near the red line
    int muddle;        // of a hundred steps, how many go wrong
    bool stopsForLaws; // brakes when the police are behind
};

constexpr std::array kDrivers = {
    Driver{"careful", 0, 70, 0, true},
    Driver{"fast", 200, 93, 0, false},
    Driver{"caught", 25, 85, 0, true},
    Driver{"muddled", 40, 90, 4, false},
};

/** Works the car by what's on the road, not well, but far enough to bring everything into play. */
class MadeUpDriver {
public:
    MadeUpDriver(const Driver &driver, const CarFigures &car, uint32_t seed)
        : _driver(driver), _car(car), _random(seed) {}

    Controls controls(const DrivingState &state) {
        if (_driver.muddle != 0 && int(random::below(_random, 100)) < _driver.muddle)
            return muddled();
        Controls out;
        const int revs = state.revs * 100 / _car.redLine;
        if (!state.leverMoving && !state.leverHeld) {
            constexpr int kLowRevs = 22;
            if (state.gear < _car.gears && (state.gear == 0 || revs >= _driver.changesUpAt))
                return {.direction = 1, .button = true};
            if (state.gear > 1 && revs < kLowRevs)
                return {.direction = 5, .button = true};
        }
        const int pedal = pedalFor(state);
        const int wheel = wheelFor(state);
        // By the wheel, then by the pedal: brake, nothing, throttle.
        constexpr std::array<std::array<int, 3>, 3> kDirections = {{{4, 3, 2}, {5, 0, 1}, {6, 7, 8}}};
        out.direction = kDirections[size_t(wheel + 1)][size_t(pedal + 1)];
        return out;
    }

private:
    int pedalFor(const DrivingState &state) const {
        constexpr std::array kLimits = {30, 50, 60};
        constexpr int kNear = 10;
        const int mph = state.speed >> 8;
        int wanted = kLimits[state.limit] + _driver.overLimit;
        if (_driver.stopsForLaws && state.police == Police::kChasing)
            wanted = 0;
        const RoadThing *ahead = carAhead(state);
        if (ahead != nullptr && !mayPass(state) && ahead->place - state.place < kNear)
            wanted = std::min(wanted, kLimits[state.limit] - kNear);
        if (mph < wanted)
            return 1;
        return mph > wanted + kNear || wanted == 0 ? -1 : 0;
    }

    int wheelFor(const DrivingState &state) const {
        constexpr int kOurLane = -117;
        constexpr int kOtherLane = 150;
        constexpr int kMost = 1200;
        constexpr int kNearEnough = 120;
        const int lane = carAhead(state) != nullptr && mayPass(state) ? kOtherLane : kOurLane;
        const int wanted = std::clamp((lane - state.across) * 8, -kMost, kMost) - state.curve;
        if (std::abs(wanted - state.steering) < kNearEnough)
            return 0;
        return wanted > state.steering ? 1 : -1;
    }

    static const RoadThing *carAhead(const DrivingState &state) {
        constexpr int kSees = 14;
        for (int i = state.sameWayCars - 1; i >= 0; --i) {
            const RoadThing &car = state.things[DrivingState::kSameWay + size_t(i)];
            if (car.place + 2 >= state.place)
                return car.place - state.place < kSees ? &car : nullptr;
        }
        return nullptr;
    }

    static bool mayPass(const DrivingState &state) {
        constexpr int kClear = 45;
        return std::ranges::none_of(std::span(state.things).first(size_t(state.oncomingCars)), [&](const auto &car) {
            return car.place >= state.place - 1 && car.place - state.place < kClear;
        });
    }

    Controls muddled() {
        constexpr std::array<uint16_t, 3> kStray = {0x1071, 0x1c0d, 0x3920}; // Q, Enter and the space bar
        Controls out;
        out.joystick = random::below(_random, 2) == 0;
        switch (random::below(_random, 8)) {
        case 0:
            out.strayKey = random::pick(_random, kStray);
            break;
        case 1:
            out.switchLever = true;
            out.strayKey = 0x186f; // O
            break;
        case 2:
        case 3:
            out.button = true;
            [[fallthrough]];
        default:
            out.direction = int(random::below(_random, CarFigures::kDirections));
        }
        return out;
    }

    const Driver &_driver;
    const CarFigures &_car;
    std::mt19937 _random;
};

// Drives a stage to its end, or until there are no cars left or no more
// time, and says how it went. Returns the script of it.
std::string driveStage(const GameData &data, const Driver &driver, size_t car, size_t stage) {
    constexpr int kMostSteps = 20000;
    const CarFigures &figures = data.cars[car].figures;
    Driving driving(data.program);
    MadeUpDriver hands(driver, figures, uint32_t(car * Program::kStages + stage));
    std::string script = "stage " + std::to_string(car + 1) + " " + std::to_string(stage + 1) + "\n";
    driving.startStage(figures, stage);
    Checksum sum;
    int steps = 0;
    int wrecks = 0;
    int fastest = 0;
    uint32_t seen = 0; // what the police did, a bit each
    for (; steps < kMostSteps; ++steps) {
        const DrivingState &state = driving.state();
        if (state.outcome == Outcome::kWrecked) {
            wrecks++;
            script += "car\n";
            if (!driving.nextCar())
                break;
        }
        if (state.outcome == Outcome::kRoadEnd && state.speed == 0)
            break;
        const Controls controls = hands.controls(state);
        script += controlsText(controls) + "\n";
        stepOnce(driving, controls);
        sum.addAll(numbers(state));
        fastest = std::max(fastest, state.speed >> 8);
        seen |= 1u << unsigned(state.police);
    }
    const auto did = [&](Police what) { return (seen >> unsigned(what) & 1) != 0; };
    const DrivingState &state = driving.state();
    std::printf("%s, %s, stage %zu: %s after %d steps, %d wrecked, up to %d mph%s%s, %016llx\n", driver.name,
                data.cars[car].name.c_str(), stage + 1, state.outcome == Outcome::kRoadEnd ? "arrived" : "gave up",
                steps, wrecks, fastest, did(Police::kChasing) ? ", chased" : "",
                did(Police::kTicket) ? ", given a ticket" : "", sum.value());
    return script;
}

// Used by the game-files test (tests/engines/testdrive/gamedata.cmake).
int cmdDriveRun(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool testdrive drive-run <game folder> [new folder]\n");
        return 2;
    }
    GameData data;
    if (!openGame(argv[2], data))
        return 1;
    const std::filesystem::path folder = argc == 4 ? argv[3] : "";
    std::error_code ec;
    if (argc == 4 && !std::filesystem::create_directory(folder, ec)) {
        std::fprintf(stderr, "can't make %s, or it's there already\n", argv[3]);
        return 1;
    }
    for (const Driver &driver : kDrivers)
        for (size_t car = 0; car < data.cars.size(); ++car)
            for (size_t stage = 0; stage < Program::kStages; ++stage) {
                const std::string script = driveStage(data, driver, car, stage);
                if (argc != 4)
                    continue;
                const std::string name =
                    std::string(driver.name) + "-" + data.cars[car].name + "-" + std::to_string(stage + 1) + ".txt";
                std::ofstream out(folder / name, std::ios::binary);
                out << script;
                if (!out.flush()) {
                    std::fprintf(stderr, "can't write %s\n", name.c_str());
                    return 1;
                }
            }
    std::printf("%zu stages driven\n", kDrivers.size() * data.cars.size() * Program::kStages);
    return 0;
}

const Commands kCommands("testdrive",
                         {
                             {"drive", "<game folder> <script>",
                              "drive as a script says, and print every number of the driving after each of its lines",
                              cmdDrive},
                             {"drive-run", "<game folder> [new folder]",
                              "have made-up drivers drive every car over every stage, and say how each went, with a "
                              "checksum of it; with a folder, write their scripts there",
                              cmdDriveRun},
                         });

} // namespace
