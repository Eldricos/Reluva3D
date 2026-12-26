// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Every control of the five games with every kind of input the launcher
// can bind it to (src/engines/keen/keyboard.cpp).
//
//   reluva-tests keen.unit.controls

#include "common/headless_system.h"
#include "engines/engine.h"
#include "engines/keen/galaxy/console.h"
#include "engines/keen/keyboard.h"
#include "engines/keen/vorticons/console.h"
#include "engines/registry.h"
#include "tests/support/test.h"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::keen;

namespace {

/** What a player has to hand, as a test uses it. */
class Inputs : public HeadlessSystem {
public:
    bool pollEvent(Event &event) override {
        if (events.empty())
            return false;
        event = events.front();
        events.pop_front();
        return true;
    }
    bool readGamepad(int player, GamepadState &state) override {
        if (player != 0)
            return false;
        state = pad;
        return true;
    }

    std::deque<Event> events;
    GamepadState pad;
};

/** An input as the launcher names it, and how a player uses it: pressed, then let go. */
struct Input {
    std::string token;
    std::function<void(Inputs &, bool down)> use;
};

Event keyEvent(uint32_t code, bool down) {
    Event event;
    event.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    event.key = code;
    return event;
}

std::vector<Input> kinds() {
    return {
        {"key:J", [](Inputs &inputs, bool down) { inputs.events.push_back(keyEvent('j', down)); }},
        {"mouse:right",
         [](Inputs &inputs, bool down) {
             Event event;
             event.type = down ? EventType::kMouseDown : EventType::kMouseUp;
             event.button = MouseButton::kRight;
             inputs.events.push_back(event);
         }},
        {"wheel:up",
         [](Inputs &inputs, bool down) {
             Event event;
             event.type = EventType::kMouseWheel;
             event.wheelY = 1;
             if (down)
                 inputs.events.push_back(event);
         }},
        {"motion:x+",
         [](Inputs &inputs, bool down) {
             Event event;
             event.type = EventType::kMouseMove;
             event.moveX = 5;
             if (down)
                 inputs.events.push_back(event);
         }},
        {"pad:GamepadL1",
         [](Inputs &inputs, bool down) { inputs.pad.buttons = down ? 1U << uint32_t(kPadLeftShoulder) : 0; }},
        {"axis:3-", [](Inputs &inputs, bool down) { inputs.pad.axes[3] = down ? -1.0F : 0.0F; }},
        {"axis:5+", [](Inputs &inputs, bool down) { inputs.pad.axes[5] = down ? 1.0F : 0.0F; }},
        {"joybutton:9",
         [](Inputs &inputs, bool down) {
             Event event;
             event.type = down ? EventType::kJoyButtonDown : EventType::kJoyButtonUp;
             event.joyButton = 9;
             inputs.events.push_back(event);
         }},
    };
}

// Longer than a step of either engine, and than anything stays down by itself.
constexpr uint32_t kStep = 70;
constexpr uint32_t kLong = 200;

void pass(Inputs &inputs, Keyboard &keyboard, uint32_t ms) {
    constexpr uint32_t kLook = 10;
    for (uint32_t gone = 0; gone < ms; gone += kLook) {
        inputs.delayMillis(kLook);
        keyboard.poll();
    }
}

void testEveryInput(const std::vector<ControlKey> &controls) {
    for (const Input &input : kinds())
        for (const auto &[action, scanCode] : controls) {
            Inputs inputs;
            Keyboard keyboard(inputs, controls, {{"binding." + action.context + "." + action.id, input.token}},
                              [](bool) { return true; });
            const auto isOn = [&] { return keyboard.acting(action.id) && (scanCode == 0 || keyboard.held(scanCode)); };
            pass(inputs, keyboard, 20);
            CHECK(!isOn());
            input.use(inputs, true);
            // However late in it the game looks at what's held.
            pass(inputs, keyboard, kStep);
            if (!isOn())
                reluva::test::fail(action.id + " with " + input.token);
            for (const ControlKey &other : controls)
                CHECK(other.action.id == action.id || !keyboard.acting(other.action.id));
            input.use(inputs, false);
            pass(inputs, keyboard, kLong);
            CHECK(!keyboard.acting(action.id) && (scanCode == 0 || !keyboard.held(scanCode)));
        }
}

// Bound to something else, its old key is nobody's; and the window losing the focus lets go of everything.
void testGivenUp(const std::vector<ControlKey> &controls) {
    Inputs inputs;
    Keyboard keyboard(inputs, controls, {{"binding.game.status", "wheel:up"}, {"binding.game.menu", "key:J"}},
                      [](bool) { return true; });
    inputs.events.push_back(keyEvent(key::kEscape, true));
    keyboard.poll();
    CHECK(!keyboard.held(scan::kEscape) && !keyboard.acting("menu"));
    inputs.events.push_back(keyEvent('j', true));
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = 1;
    inputs.events.push_back(wheel);
    keyboard.poll();
    CHECK(keyboard.held(scan::kEscape) && keyboard.acting("status"));
    Event lost;
    lost.type = EventType::kFocusLost;
    inputs.events.push_back(lost);
    keyboard.poll();
    CHECK(!keyboard.held(scan::kEscape) && !keyboard.acting("menu") && !keyboard.acting("status"));
}

// What the launcher is told is what the games have.
void testDeclared() {
    const MetaEngine *engine = findEngine("keen");
    CHECK(engine != nullptr);
    if (!engine)
        return;
    for (const std::string id : {"keen1", "keen2", "keen3", "keen4", "keen5"}) {
        const std::vector<ControlKey> controls = id < "keen4" ? vorticons::controlKeys() : galaxy::controlKeys();
        const auto actions = engine->inputActions(id);
        CHECK(actions.size() == controls.size());
        for (size_t i = 0; i < actions.size() && i < controls.size(); ++i)
            CHECK(actions[i].id == controls[i].action.id && !actions[i].defaultBindings.empty());
        const GameplayCapabilities caps = engine->gameplayCapabilities(id);
        CHECK(caps.actionBindings && caps.resume && caps.manualPause);
        CHECK(caps.joystickEventMode == JoystickEventMode::kRaw);
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("keen.unit.controls",
           {
               {"episodes 1 to 3", [](const std::filesystem::path &) { testEveryInput(vorticons::controlKeys()); }},
               {"episodes 4 and 5", [](const std::filesystem::path &) { testEveryInput(galaxy::controlKeys()); }},
               {"given up",
                [](const std::filesystem::path &) {
                    testGivenUp(vorticons::controlKeys());
                    testGivenUp(galaxy::controlKeys());
                }},
               {"declared", [](const std::filesystem::path &) { testDeclared(); }},
           });
