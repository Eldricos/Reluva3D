// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Test Drive commands for the driving, without a picture:
// every car over every stage with made-up drivers, and one drive as a
// script says, number by number and picture by picture, to compare with
// the original's own (tools/testdrive-re/).

#include "audio/pc_speaker.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/dashboard.h"
#include "engines/testdrive/game/driving_screen.h"
#include "engines/testdrive/game/sound.h"
#include "engines/testdrive/game_data.h"
#include "engines/testdrive/tools/checksum.h"
#include "engines/testdrive/tools/made_up_driver.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <optional>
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

void printNames(bool drawn, bool heard) {
    for (const Field &field : kFields)
        std::printf("%s ", field.name);
    for (size_t i = 0; i < DrivingState::kThings; ++i)
        std::printf("things.%zu.place things.%zu.into things.%zu.kind things.%zu.across ", i, i, i, i);
    std::printf("%s%s\n", heard ? "sound " : "", drawn ? "picture" : "");
}

void printNumbers(const DrivingState &state) {
    for (const int number : numbers(state))
        std::printf("%d ", number);
}

void stepOnce(Driving &driving, const Controls &controls) {
    while (driving.state().outcome != Outcome::kWrecked && !driving.tick(controls)) {}
}

/** A drive's sound, by the notes the speaker is given at each tick. */
class Heard {
public:
    explicit Heard(const GameData &data) : _sound(data) {}

    Sound &sound() { return _sound; }
    void tick() {
        const audio::SpeakerTone tone = _sound.tick();
        const int note = tone.isOn ? tone.divisor : 0;
        _notes.push_back(uint8_t(note));
        _notes.push_back(uint8_t(note >> 8));
    }
    /** A step's time without the driving. */
    void rest() {
        for (int i = 0; i < Driving::kTicksPerStep; ++i)
            tick();
    }
    /** A CRC-32 of those since the last time, a word each. */
    uint32_t takeSum() {
        const uint32_t sum = crc32(_notes.data(), _notes.size());
        _notes.clear();
        return sum;
    }

private:
    Sound _sound;
    std::vector<uint8_t> _notes;
};

bool openGame(const char *dir, GameData &data) {
    const Error err = data.open(dir);
    if (err)
        std::fprintf(stderr, "%s: %s\n", dir, err.message.c_str());
    return !err;
}

// A step's controls, as a script has them: the direction, then words.
// `sound` is whether the sound's turned on or off, if it is.
bool readControls(std::istringstream &words, Controls &out, std::optional<bool> &sound) {
    constexpr uint16_t kSoundOn = 0x1f13; // as DOS gives Ctrl-S and Ctrl-Q
    constexpr uint16_t kSoundOff = 0x1011;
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
        else if (word == "show")
            out.showLever = true;
        else if (word == "leave")
            out.leave = true;
        else if (word == "key" && words >> key)
            out.strayKey = uint16_t(key);
        else if (word == "sound-on" || word == "sound-off")
            sound = word == "sound-on";
        else
            return false;
    }
    if (sound)
        out.strayKey = *sound ? kSoundOn : kSoundOff;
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
    if (controls.showLever)
        out += " show";
    if (controls.leave)
        out += " leave";
    if (controls.strayKey != 0)
        out += " key " + std::to_string(controls.strayKey);
    return out;
}

/** A drive, and the screen it's drawn on if it is. */
class Drive {
public:
    Drive(const GameData &data, bool drawn) : _data(data), _driving(data.program), _heard(data) {
        if (drawn)
            _screen.emplace(data);
    }

    bool follow(const std::string &line);
    const DrivingState &state() const { return _driving.state(); }
    /** The screen, after what the last line showed before it, as a CRC-32 of their pixels. */
    uint32_t picture() const { return crc32(pixels().data(), pixels().size(), _before); }
    /** What was heard since the last time. */
    uint32_t sound() { return _heard.takeSum(); }
    const std::vector<uint8_t> &pixels() const { return _screen->canvas().pixels(); }

private:
    bool start(std::istringstream &words);
    bool step(std::istringstream &words);
    void changeCar();
    void drawArrival();
    void keepPicture() { _before = picture(); }

    const GameData &_data;
    Driving _driving;
    Heard _heard;
    std::optional<DrivingScreen> _screen;
    uint32_t _before = 0;
};

bool Drive::start(std::istringstream &words) {
    size_t car = 0;
    size_t stage = 0;
    std::string demonstration;
    if (!(words >> car >> stage) || car < 1 || car > _data.cars.size() || stage < 1 || stage > Program::kStages)
        return false;
    words >> demonstration;
    _driving.startStage(_data.cars[car - 1].figures, stage - 1, demonstration == "demonstration");
    _heard.sound().cut();
    _heard.sound().startDriving(state());
    if (!_screen)
        return true;
    const Error err = _screen->start(car - 1, state());
    if (err)
        std::fprintf(stderr, "%s\n", err.message.c_str());
    return !err;
}

void Drive::changeCar() {
    _heard.sound().stopDriving();
    _heard.rest();
    if (_screen)
        for (size_t moment = 0; moment < Program::kCracks; ++moment) {
            _screen->drawCracks(state(), moment);
            keepPicture();
        }
    const bool another = _driving.nextCar();
    if (another)
        _heard.sound().startDriving(state());
    if (_screen && another)
        _screen->startCar(state());
    else if (_screen)
        _screen->drawGameOver();
}

void Drive::drawArrival() {
    _heard.sound().stopDriving();
    _heard.rest();
    if (!_screen)
        return;
    _screen->drawDealership();
    keepPicture();
    _screen->drawNote();
}

// By 0x3b1f and 0x1e22, with the sound's tick before the driving's, which looks at the keys after it.
bool Drive::step(std::istringstream &words) {
    Controls controls;
    std::optional<bool> sound;
    if (!readControls(words, controls, sound))
        return false;
    if (state().outcome == Outcome::kWrecked)
        return true;
    for (bool isDone = false; !isDone;) {
        _heard.tick();
        isDone = _driving.tick(controls);
        _heard.sound().follow(state());
    }
    if (sound)
        _heard.sound().setOn(*sound);
    if (_screen)
        _screen->draw(state());
    if (Dashboard::isRadarNear(state()))
        _heard.sound().beep();
    return true;
}

// One line of a script; false if it can't be done. A script's lines are:
//   stage <car> <stage> [demonstration]    both from 1
//   car                                    the next one, after a wreck
//   set <number> <value>...                by the names that drive prints first
//   step <direction> [button] [joystick] [lever] [show] [leave] [key <as DOS gives it>] [sound-on] [sound-off]
//   arrive                                 what's shown where the last stage ends
bool Drive::follow(const std::string &line) {
    std::istringstream words(line);
    std::string what;
    words >> what;
    _before = 0;
    if (what == "stage")
        return start(words);
    if (what == "car") {
        changeCar();
    } else if (what == "arrive") {
        drawArrival();
    } else if (what == "set") {
        DrivingState state = _driving.state();
        std::string name;
        int value = 0;
        while (words >> name >> value)
            if (!setNumber(state, name, value))
                return false;
        _driving.setState(state);
    } else if (what == "step") {
        return step(words);
    } else {
        return false;
    }
    return true;
}

// Follows a script, and calls `after` with the number of each line done, from 1, until it returns false.
bool followScript(const char *path, Drive &drive, const std::function<bool(int)> &after) {
    std::ifstream script(path);
    if (!script) {
        std::fprintf(stderr, "can't read %s\n", path);
        return false;
    }
    std::string line;
    bool started = false;
    for (int number = 1; std::getline(script, line); ++number) {
        started = started || line.starts_with("stage");
        if (!started || !drive.follow(line)) {
            std::fprintf(stderr, "%s: line %d isn't one of a script's: %s\n", path, number, line.c_str());
            return false;
        }
        if (!after(number))
            break;
    }
    return true;
}

int cmdDrive(int argc, char **argv) {
    const bool drawn = argc == 5 && std::string(argv[4]) == "pictures";
    const bool heard = drawn || (argc == 5 && std::string(argv[4]) == "sound");
    if (argc != 4 && !heard) {
        std::fprintf(stderr, "usage: reluva-tool testdrive drive <game folder> <script> [sound or pictures]\n");
        return 2;
    }
    GameData data;
    if (!openGame(argv[2], data))
        return 1;
    Drive drive(data, drawn);
    printNames(drawn, heard);
    return followScript(argv[3], drive,
                        [&](int) {
                            printNumbers(drive.state());
                            if (heard)
                                std::printf("%u ", drive.sound());
                            if (drawn)
                                std::printf("%u", drive.picture());
                            std::printf("\n");
                            return true;
                        })
               ? 0
               : 1;
}

int cmdDrivePicture(int argc, char **argv) {
    if (argc != 6) {
        std::fprintf(stderr, "usage: reluva-tool testdrive drive-picture <game folder> <script> <line> <file.png>\n");
        return 2;
    }
    GameData data;
    if (!openGame(argv[2], data))
        return 1;
    Drive drive(data, true);
    const int wanted = std::atoi(argv[4]);
    bool found = false;
    if (!followScript(argv[3], drive, [&](int number) {
            found = number == wanted;
            return !found;
        }))
        return 1;
    if (!found) {
        std::fprintf(stderr, "%s has no line %s\n", argv[3], argv[4]);
        return 1;
    }
    image::Image picture{DrivingScreen::kWidth, DrivingScreen::kHeight, {}};
    for (const uint8_t pixel : drive.pixels()) {
        const Color color = data.color(pixel);
        picture.rgba.insert(picture.rgba.end(), {color.r, color.g, color.b, 0xff});
    }
    const std::vector<uint8_t> png = image::encodePng(picture);
    std::ofstream out(argv[5], std::ios::binary);
    if (!out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size())).flush()) {
        std::fprintf(stderr, "can't write %s\n", argv[5]);
        return 1;
    }
    return 0;
}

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
                             {"drive", "<game folder> <script> [sound or pictures]",
                              "drive as a script says, and print every number of the driving after each of its lines, "
                              "and checksums of the speaker's notes and, with pictures, of the screen",
                              cmdDrive},
                             {"drive-picture", "<game folder> <script> <line> <file.png>",
                              "drive as a script says, and write the screen after one of its lines", cmdDrivePicture},
                             {"drive-run", "<game folder> [new folder]",
                              "have made-up drivers drive every car over every stage, and say how each went, with a "
                              "checksum of it; with a folder, write their scripts there",
                              cmdDriveRun},
                         });

} // namespace
