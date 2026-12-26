// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive's controls, as Game Controls has them: bound to other keys, to
// a pad, a wheel and a shifter, on the screens and in a stage.

#include "common/headless_system.h"
#include "common/input_actions.h"
#include "common/settings.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/game.h"
#include "engines/testdrive/game/player_driver.h"
#include "engines/testdrive/game/player_input.h"
#include "engines/testdrive/game_data.h"
#include "tests/engines/testdrive/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::testdrive;

namespace {

using Settings = std::map<std::string, std::string>;
using Change = Input::Change;
using Place = PlayerInput::Place;

Event keyEvent(EventType type, uint32_t key, uint16_t mods = 0) {
    Event event{type};
    event.key = key;
    event.mods = mods;
    return event;
}

std::vector<std::pair<Act, Change>> all(PlayerInput &input) {
    std::vector<std::pair<Act, Change>> out;
    Input next;
    while (input.next(next))
        out.emplace_back(next.act, next.change);
    return out;
}

/** The one thing a key does as it goes down. */
Act actOf(PlayerInput &input, uint32_t key, uint16_t mods = 0) {
    input.take(keyEvent(EventType::kKeyDown, key, mods));
    const auto acts = all(input);
    input.take(keyEvent(EventType::kKeyUp, key, mods));
    all(input);
    return acts.size() == 1 && acts[0].second == Change::kPressed ? acts[0].first : Act::kNone;
}

constexpr uint32_t button(int number) {
    return 1u << number;
}
constexpr uint32_t kFaceDown = button(0);
constexpr uint32_t kFaceUp = button(3);
constexpr uint32_t kStart = button(6);
constexpr uint32_t kRightShoulder = button(10);
constexpr int kTrigger = 5;

void testDeclared() {
    std::set<std::string> keys;
    for (const input::Action &action : PlayerInput::actions()) {
        CHECK(keys.insert(input::bindingKey(action)).second && !action.defaultBindings.empty());
        CHECK(input::validBindingList(action.defaultBindings));
        // By default no two at once share an input, but the directions.
        for (const input::Action &other : PlayerInput::actions())
            if (&other != &action && input::actionsConflict(action, other))
                for (const std::string &token : action.defaultBindings)
                    for (const std::string &its : other.defaultBindings)
                        CHECK(!input::bindingsConflict(token, its));
    }
}

// Which controls Game Controls lets have the same input.
void testShared() {
    const auto conflict = [](const char *a, const char *b) {
        const auto find = [](const std::string &key) {
            const auto &actions = PlayerInput::actions();
            return *std::ranges::find(actions, "binding." + key, input::bindingKey);
        };
        return input::actionsConflict(find(a), find(b));
    };
    CHECK(conflict("driving.accelerate", "driving.brake") && conflict("driving.steer_left", "driving.steer_right"));
    CHECK(conflict("driving.steer", "driving.steer_left") && conflict("driving.brake", "driving.gear_up"));
    CHECK(!conflict("driving.accelerate", "driving.steer_left") && !conflict("driving.steer_right", "driving.brake"));
    CHECK(!conflict("driving.accelerate", "screens.down"));
    CHECK(conflict("sound.off", "driving.pause") && conflict("screens.yes", "sound.on"));
    // Where the settings have it all the same, the first has it.
    PlayerInput input(Settings{{"binding.driving.accelerate", "key:W"}, {"binding.driving.brake", "key:W"}});
    input.setPlace(Place::kDriving);
    CHECK(actOf(input, 'w') == Act::kAccelerate);
}

void testRemapping() {
    PlayerInput input(Settings{{"binding.driving.accelerate", "key:W;mouse:left;wheel:up"},
                               {"binding.driving.gear_up", "key:Shift+Q"},
                               {"binding.driving.gear_lever", "key:LeftShift"},
                               {"binding.sound.off", ""}});
    input.setPlace(Place::kDriving);
    CHECK(actOf(input, 'w') == Act::kAccelerate && actOf(input, key::kDown) == Act::kBrake);
    // What's been moved from is any key; what never was one is itself.
    CHECK(actOf(input, key::kUp) == Act::kOther && actOf(input, 'a') == Act::kOther);
    CHECK(actOf(input, 'q', keymod::kCtrl) == Act::kOther);
    CHECK(actOf(input, 'q') == Act::kNone && actOf(input, 'q', keymod::kShift) == Act::kGearUp);
    CHECK(actOf(input, 's', keymod::kCtrl) == Act::kSoundOn);
    // Shift doesn't matter to a key that isn't bound with it, nor does one that has an act.
    CHECK(actOf(input, 'z', keymod::kShift) == Act::kGearDown);
    input.take(keyEvent(EventType::kKeyDown, key::kLShift, keymod::kShift));
    CHECK(all(input) == std::vector(1, std::pair(Act::kGearLever, Change::kPressed)));
    input.take(keyEvent(EventType::kKeyDown, 'w', keymod::kShift));
    input.take(keyEvent(EventType::kKeyUp, key::kLShift));
    input.take(keyEvent(EventType::kKeyUp, 'w'));
    CHECK(all(input) == (std::vector{std::pair(Act::kAccelerate, Change::kPressed),
                                     {Act::kGearLever, Change::kReleased},
                                     {Act::kAccelerate, Change::kReleased}}));
    Event mouse{EventType::kMouseDown};
    mouse.button = MouseButton::kLeft;
    input.take(mouse);
    CHECK(all(input) == std::vector(1, std::pair(Act::kAccelerate, Change::kPressed)));
    mouse.type = EventType::kMouseUp;
    input.take(mouse);
    CHECK(all(input) == std::vector(1, std::pair(Act::kAccelerate, Change::kReleased)));
    Event wheel{EventType::kMouseWheel};
    wheel.wheelY = 1;
    input.take(wheel);
    CHECK(all(input).size() == 2);
    // The other screens have their own.
    input.setPlace(Place::kScreens);
    CHECK(actOf(input, key::kUp) == Act::kUp && actOf(input, 'w') == Act::kNone && actOf(input, 'y') == Act::kYes);
    CHECK(actOf(input, 'p', keymod::kCtrl) == Act::kPause && actOf(input, 'p') == Act::kNone);
    // In a name a letter's a letter.
    input.setTyping(true);
    CHECK(actOf(input, 'y') == Act::kNone && actOf(input, 'p', keymod::kCtrl) == Act::kPause);
}

void testPad() {
    PlayerInput input;
    input.setPlace(Place::kDriving);
    GamepadState pad;
    pad.axes[kTrigger] = 1;
    pad.buttons = kRightShoulder;
    // Held since before, a pedal counts, and a button doesn't.
    input.poll(&pad);
    CHECK(all(input) == std::vector(1, std::pair(Act::kAccelerate, Change::kPressed)) && input.hasController());
    pad.buttons = 0;
    pad.axes[0] = -1;
    input.poll(&pad);
    all(input);
    pad.buttons = kRightShoulder;
    pad.axes[0] = 0;
    input.poll(&pad);
    CHECK(all(input) == (std::vector{std::pair(Act::kGearUp, Change::kPressed), {Act::kSteerLeft, Change::kReleased}}));
    // A key for the same keeps it on; without the pad it all ends.
    input.take(keyEvent(EventType::kKeyDown, key::kUp));
    all(input);
    input.poll(nullptr);
    CHECK(all(input) == std::vector(1, std::pair(Act::kGearUp, Change::kReleased)) && !input.hasController());
    input.take(keyEvent(EventType::kKeyUp, key::kUp));
    CHECK(all(input) == std::vector(1, std::pair(Act::kAccelerate, Change::kReleased)));
    // A pad that's just been connected waits for the backend.
    pad.inputReady = false;
    input.poll(&pad);
    CHECK(all(input).empty() && !input.hasController());
    // A joystick by its events, as Choose Input can bind one.
    PlayerInput byEvent(Settings{{"binding.driving.brake", "joybutton:4"}});
    byEvent.setPlace(Place::kDriving);
    Event joystick{EventType::kJoyButtonDown};
    joystick.joyButton = 4;
    byEvent.take(joystick);
    byEvent.poll(nullptr);
    CHECK(all(byEvent) == std::vector(1, std::pair(Act::kBrake, Change::kPressed)));
    byEvent.poll(nullptr);
    CHECK(all(byEvent).empty());
}

void testWheel() {
    PlayerInput input;
    input.setPlace(Place::kDriving);
    GamepadState wheel;
    wheel.wheel = true;
    input.poll(&wheel);
    CHECK(!input.wheel());
    wheel.axes[0] = 0.3f;
    input.poll(&wheel);
    CHECK(input.wheel() == 0.3f && all(input).empty());
    // Let go, it's still what steers, until a key does.
    wheel.axes[0] = 0;
    input.poll(&wheel);
    CHECK(input.wheel() == 0.0f);
    input.take(keyEvent(EventType::kKeyDown, key::kLeft));
    CHECK(!input.wheel());
    input.poll(&wheel);
    CHECK(!input.wheel());
}

void testShifter() {
    PlayerInput input(Settings{{"transmission_mode", "hpattern"},
                               {"clutch_required", "1"},
                               {"clutch_threshold", "0.5"},
                               {settings::gearButtonKey(0, 1), "0"},
                               {settings::gearButtonKey(0, 2), "1"},
                               {settings::gearButtonKey(0, 5), "4"}});
    GamepadState pad;
    pad.shifter.connected = true;
    pad.shifter.deviceInstance = 1;
    pad.shifter.buttons = button(1);
    pad.clutch = 1;
    input.poll(&pad);
    CHECK(!input.gear(5, 0)); // not been in neutral yet
    pad.shifter.buttons = 0;
    input.poll(&pad);
    CHECK(input.gear(5, 0) == 0);
    pad.shifter.buttons = button(1);
    input.poll(&pad);
    CHECK(input.gear(5, 0) == 2);
    // It takes the clutch to get into a gear, but not to stay in it.
    pad.clutch = 0;
    input.poll(&pad);
    CHECK(input.gear(5, 2) == 2 && input.gear(5, 1) == 0);
    pad.shifter.buttons = button(4);
    input.poll(&pad);
    CHECK(!input.gear(4, 2)); // a gear the car hasn't got
    input.resetGear();
    CHECK(!input.gear(5, 2));
}

/** Has a controller, and asks what to do with it each time a picture is shown. */
class PadSystem : public HeadlessSystem {
public:
    explicit PadSystem(std::function<void(PadSystem &)> player) : _player(std::move(player)) {}

    void updateScreen(const Surface &screen) override {
        constexpr int kMost = 3000;
        HeadlessSystem::updateScreen(screen);
        if (frames() > kMost)
            _events.push_back(Event{EventType::kQuit});
        _player(*this);
    }
    bool pollEvent(Event &event) override {
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }
    bool readGamepad(GamepadState &out) override {
        out = pad;
        return true;
    }

    GamepadState pad;

private:
    std::function<void(PadSystem &)> _player;
    std::deque<Event> _events;
};

GameData makeStraight(const std::filesystem::path &dir) {
    GameData data;
    test::makeTestDrive(dir);
    CHECK(!data.open(dir));
    data.program.roadKinds[0] = {};
    for (auto &road : data.program.roads)
        road.assign(3000, 0);
    return data;
}

// A stage by the pad alone: off in first by the lever, a pause, and out.
void testStageByPad(const std::filesystem::path &tmp) {
    const GameData data = makeStraight(tmp);
    const DrivingState *state = nullptr;
    unsigned ticksAt = 0;
    PadSystem system([&](PadSystem &player) {
        constexpr uint32_t kUp = button(11);
        constexpr uint32_t kBack = button(4);
        switch (player.frames()) {
        case 5:
            player.pad.buttons = kFaceDown | kUp;
            break;
        case 8:
            CHECK(state->gear == 1);
            player.pad.buttons = 0;
            player.pad.axes[kTrigger] = 1;
            break;
        case 12:
            CHECK(state->speed > 0);
            player.pad = {};
            player.pad.buttons = kStart;
            break;
        case 14:
            ticksAt = state->ticks;
            player.pad.buttons = 0;
            break;
        case 19:
            CHECK(state->ticks == ticksAt);
            player.pad.buttons = kFaceUp;
            break;
        case 27:
            CHECK(state->ticks > ticksAt);
            player.pad.buttons = kBack;
            break;
        default:
            break;
        }
    });
    Display display(system, data);
    PlayerDriver driver(display, data);
    state = &driver.state();
    CHECK(!display.open());
    StageEnd end;
    CHECK(!driver.drive({}, end));
    CHECK(end.way == StageEnd::Way::kLeft && system.frames() < 50);
}

// The car's wheel goes to where the player's is, and stays there.
void testStageByWheel(const std::filesystem::path &tmp) {
    const GameData data = makeStraight(tmp);
    const DrivingState *state = nullptr;
    PadSystem system([&](PadSystem &player) {
        player.pad.wheel = true;
        const int frame = player.frames();
        player.pad.axes[0] = frame < 60 ? 0.5f : frame < 120 ? -0.25f : 0;
        if (frame >= 50 && frame < 60)
            CHECK(std::abs(state->steering + 1888) <= 58);
        else if (frame >= 110 && frame < 120)
            CHECK(std::abs(state->steering - 944) <= 58);
        else if (frame >= 170)
            CHECK(std::abs(state->steering) <= 58);
        if (frame == 180)
            player.pad.buttons = button(4);
    });
    Display display(system, data);
    PlayerDriver driver(display, data);
    state = &driver.state();
    CHECK(!display.open());
    StageEnd end;
    CHECK(!driver.drive({}, end));
    CHECK(system.frames() < 200);
}

// From any gear to any other, and turned back on the way at any step.
void testShifting(const std::filesystem::path &tmp) {
    const GameData data = makeStraight(tmp);
    for (const auto &car : data.cars) {
        const int gears = car.figures.gears;
        for (int from = 0; from <= gears; ++from)
            for (int to = 0; to <= gears; ++to)
                for (int stepsToward = 0; stepsToward < 12; ++stepsToward) {
                    Driving driving(data.program);
                    driving.startStage(car.figures, 0);
                    const auto steps = [&](int gear, int count) {
                        for (int i = 0; i < count * Driving::kTicksPerStep; ++i)
                            driving.tick({.gear = gear});
                    };
                    constexpr int kEnough = 40;
                    steps(from, kEnough);
                    steps(0, stepsToward);
                    steps(to, kEnough);
                    const DrivingState &state = driving.state();
                    const Point place = car.figures.leverInGear[size_t(to)];
                    CHECK(state.gear == to && !state.leverMoving && !state.clutchDown);
                    CHECK(state.lever.x == place.x && state.lever.y == place.y);
                }
        // One it hasn't got does nothing, and nor does any in the demonstration.
        Driving driving(data.program);
        driving.startStage(car.figures, 0);
        for (int i = 0; i < Driving::kTicksPerStep; ++i)
            driving.tick({.gear = gears + 1});
        CHECK(driving.state().gear == 0 && !driving.state().leverMoving);
    }
}

// Another choice, and yes, by the pad.
void testScreensByPad(const std::filesystem::path &tmp) {
    const GameData data = makeStraight(tmp);
    PadSystem system([](PadSystem &) {});
    Display display(system, data);
    CHECK(!display.open());
    const auto keyFor = [&](uint32_t buttons, float down = 0) {
        system.pad.buttons = 0;
        system.pad.axes[1] = 0;
        display.pause(2);
        system.pad.buttons = buttons;
        system.pad.axes[1] = down;
        display.startWait(5);
        return display.waitForKey();
    };
    CHECK(keyFor(kFaceDown) == doskey::kEnter && keyFor(button(1)) == doskey::kEscape && keyFor(kFaceUp) == 'y');
    CHECK(keyFor(0, 1) == doskey::kDown && keyFor(button(11)) == doskey::kUp && keyFor(0) == doskey::kNone);
    // It's one press, however long it's held.
    system.pad.buttons = kFaceDown;
    display.startWait(5);
    CHECK(display.waitForKey() == doskey::kEnter);
    display.startWait(5);
    CHECK(display.waitForKey() == doskey::kNone);
    display.setTyping(true);
    CHECK(keyFor(kFaceUp) == doskey::kNone && keyFor(kFaceDown) == doskey::kEnter);
}

} // namespace

static const test::Suite kSuite("testdrive.unit.input",
                                {{"declared", [](const std::filesystem::path &) { testDeclared(); }},
                                 {"shared inputs", [](const std::filesystem::path &) { testShared(); }},
                                 {"remapping", [](const std::filesystem::path &) { testRemapping(); }},
                                 {"pad", [](const std::filesystem::path &) { testPad(); }},
                                 {"wheel", [](const std::filesystem::path &) { testWheel(); }},
                                 {"shifter", [](const std::filesystem::path &) { testShifter(); }},
                                 {"a stage by the pad", testStageByPad},
                                 {"a stage by a wheel", testStageByWheel},
                                 {"shifting", testShifting},
                                 {"the screens by the pad", testScreensByPad}});
