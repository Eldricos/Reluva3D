// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid's keys and joystick, on the inputs a player has them.

#include "engines/noid/game/controls.h"

#include "common/system.h"
#include "engines/noid/game/session.h"
#include "tests/engines/noid/play.h"
#include "tests/support/test.h"

#include <set>

using namespace reluva;
using namespace reluva::noid;

namespace {

constexpr uint32_t bit(GamepadButton button) {
    return 1u << unsigned(button);
}

GamepadState pad(uint32_t buttons, float x = 0, float y = 0) {
    GamepadState state;
    state.buttons = buttons;
    state.axes[0] = x;
    state.axes[1] = y;
    return state;
}

Event event(EventType type, uint32_t key = key::kUnknown, uint16_t mods = 0) {
    Event e;
    e.type = type;
    e.key = key;
    e.mods = mods;
    return e;
}

std::vector<Command> commands(const std::vector<KeyPress> &presses) {
    std::vector<Command> all;
    for (const KeyPress &press : presses)
        all.push_back(press.command);
    return all;
}

using Commands = std::vector<Command>;

// What a key does by itself; it's let go again.
Commands press(Controls &controls, uint32_t key, uint16_t mods = 0) {
    const std::vector<KeyPress> presses = controls.event(event(EventType::kKeyDown, key, mods));
    for (const KeyPress &p : presses)
        CHECK(p.key == key);
    CHECK(controls.event(event(EventType::kKeyUp, key)).empty() && !controls.held());
    return commands(presses);
}

void testDeclared(const std::filesystem::path &) {
    const std::vector<input::Action> actions = controlActions();
    std::set<std::string> ids;
    for (const input::Action &a : actions) {
        CHECK(ids.insert(a.context + "." + a.id).second && !a.defaultBindings.empty());
        for (const std::string &token : a.defaultBindings) {
            CHECK(input::validBinding(token));
            for (const input::Action &b : actions)
                for (const std::string &other : b.defaultBindings)
                    CHECK(&a == &b || !input::bindingsConflict(token, other));
        }
    }
    CHECK(actions.size() == 26);
}

void testKeys(const std::filesystem::path &) {
    Controls controls;
    CHECK(press(controls, key::kLeft) == Commands{Command::kLeft});
    CHECK(press(controls, key::kKp0 + 7) == Commands{Command::kJumpLeft});
    CHECK(press(controls, 'x', keymod::kAlt) == Commands{Command::kQuit});
    CHECK(press(controls, 'x') == Commands{Command::kOther});
    CHECK(press(controls, 'r') == Commands{Command::kAvoider});
    CHECK(press(controls, key::kKpMinus) == Commands{Command::kAvoider});
    CHECK(press(controls, '=', keymod::kShift) == Commands{Command::kAvoider});
    CHECK(press(controls, 's') == Commands{Command::kAllSound});
    CHECK(press(controls, 's', keymod::kCtrl) == Commands{Command::kAllSound});
    CHECK(press(controls, key::kLShift).empty());
    // Those of a cheat are any others without one.
    CHECK(press(controls, 'k', keymod::kAlt) == Commands{Command::kOther});
    Controls cheating({}, true);
    CHECK(press(cheating, 'k', keymod::kAlt) == Commands{Command::kMoreKeys});
    CHECK(press(cheating, 'n', keymod::kAlt) == Commands{Command::kMoreAvoiders});
    CHECK(press(cheating, 'm', keymod::kAlt) == Commands{Command::kMorePizzas});
    CHECK(press(cheating, 'm') == Commands{Command::kOther});
}

void testHeld(const std::filesystem::path &) {
    Controls controls;
    const auto held = [&] { return controls.held() ? int(controls.held()->command) : -1; };
    controls.event(event(EventType::kKeyDown, key::kRight));
    CHECK(held() == int(Command::kRight));
    // The PC's own repeats aren't pressed again, nor is a key by letting go of Shift.
    Event repeat = event(EventType::kKeyDown, key::kRight);
    repeat.repeat = true;
    CHECK(controls.event(repeat).empty() && held() == int(Command::kRight));
    CHECK(controls.event(event(EventType::kKeyDown, key::kLShift, keymod::kShift)).empty() && held() == -1);
    CHECK(controls.event(event(EventType::kKeyUp, key::kLShift)).empty() && held() == -1);
    // The last one counts, and only it.
    controls.event(event(EventType::kKeyDown, '7'));
    CHECK(held() == int(Command::kOther));
    controls.event(event(EventType::kKeyUp, key::kRight));
    CHECK(held() == int(Command::kOther));
    controls.event(event(EventType::kKeyUp, '7'));
    CHECK(held() == -1);
    controls.event(event(EventType::kKeyDown, key::kRight));
    controls.event(event(EventType::kFocusLost));
    CHECK(held() == -1);
}

void testRebound(const std::filesystem::path &) {
    Controls controls({{"binding.keys.jump", "key:Z;mouse:left;wheel:up;pad:GamepadR1"},
                       {"binding.keys.use", ""},
                       {"binding.joystick.button_1", "key:LeftShift"},
                       {"binding.joystick.stick_left", "key:Q;mouse:right"}});
    CHECK(press(controls, 'z') == Commands{Command::kJump});
    // What it was on is any other key by now, and still types what it did.
    CHECK(press(controls, key::kSpace) == Commands{Command::kOther});
    CHECK(press(controls, 'a') == Commands{Command::kOther});

    Event click = event(EventType::kMouseDown);
    click.button = MouseButton::kLeft;
    const std::vector<KeyPress> clicked = controls.event(click);
    CHECK(commands(clicked) == Commands{Command::kJump} && clicked[0].key == key::kUnknown && controls.held());
    click.type = EventType::kMouseUp;
    CHECK(controls.event(click).empty() && !controls.held());
    Event wheel = event(EventType::kMouseWheel);
    wheel.wheelY = 1;
    for (int i = 0; i < 2; ++i)
        CHECK(commands(controls.event(wheel)) == Commands{Command::kJump} && !controls.held());
    wheel.wheelY = -1;
    CHECK(controls.event(wheel).empty());

    CHECK(controls.controllers({}).empty());
    const GamepadState shoulder = pad(bit(GamepadButton::kPadLeftShoulder) | bit(GamepadButton::kPadRightShoulder));
    CHECK(commands(controls.controllers({&shoulder})) == Commands{Command::kJump} && controls.held());
    CHECK(controls.controllers({&shoulder}).empty() && controls.held());
    CHECK(controls.controllers({}).empty() && !controls.held());

    // The joystick, on keys and the mouse.
    CHECK(controls.stick().x == 0);
    CHECK(press(controls, key::kLShift) == Commands{Command::kOther});
    CHECK(controls.stick().button1 && !controls.stick().button1);
    controls.event(event(EventType::kKeyDown, 'q'));
    CHECK(controls.stick().x == -1 && controls.stick().x == -1);
    controls.event(event(EventType::kKeyUp, 'q'));
    CHECK(controls.stick().x == 0);
    click.type = EventType::kMouseDown;
    click.button = MouseButton::kRight;
    controls.event(click);
    CHECK(controls.stick().x == -1);
}

void testJoystick(const std::filesystem::path &) {
    Controls controls;
    const GamepadState a = pad(bit(GamepadButton::kPadSouth), 0.5f, -1);
    // Held since before the game, it isn't pressed.
    CHECK(controls.controllers({&a}).empty());
    Stick stick = controls.stick();
    CHECK(stick.x == 0.5f && stick.y == -1 && stick.button1 && !stick.button2);
    // Pressed and let go between two frames, it counts once; and as a key, where one is waited for.
    const GamepadState b = pad(bit(GamepadButton::kPadEast) | bit(GamepadButton::kPadDown));
    CHECK(commands(controls.controllers({&b})) == Commands{Command::kOther} && !controls.held());
    CHECK(controls.controllers({nullptr, nullptr}).empty());
    stick = controls.stick();
    CHECK(stick.y == 0 && stick.button2 && !stick.button1 && !controls.stick().button2);
    controls.controllers({&b});
    controls.controllers({});
    controls.dropButtons();
    CHECK(!controls.stick().button2);
    // The other keys a controller has.
    const GamepadState start = pad(bit(GamepadButton::kPadStart));
    CHECK(commands(controls.controllers({&start})) == Commands{Command::kPause} && controls.held());
}

// A whole start by controller: past the title, a run, a jump and a pause.
void testPlay(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    test::NoidPlayer system;
    const uint32_t south = bit(GamepadButton::kPadSouth);
    const uint32_t start = bit(GamepadButton::kPadStart);
    system.pads = {{0, pad(0)},     {5000, pad(south)},  {5100, pad(0)},  {6000, pad(south)},
                   {6100, pad(0)},  {14000, pad(0, 1)},  {14500, pad(0)}, {16000, pad(south)},
                   {16050, pad(0)}, {18000, pad(start)}, {18100, pad(0)}, {19000, pad(0, -1)},
                   {25000, pad(0)}, {26000, pad(south)}, {26050, pad(0)}, {27500, pad(0, -1)},
                   {28000, pad(0)}};
    system.add(29000, EventType::kQuit);
    Console console(system);
    CHECK(!console.open());
    Session session(console, data, 1);
    std::vector<int> xs;
    system.watch = [&] {
        if (session.playing() && (xs.empty() || xs.back() != session.game().player().x))
            xs.push_back(session.game().player().x);
    };
    session.run();
    // Half a second's run right, and a jump from where it stopped. While it's
    // paused the stick does nothing, and the button that ends that doesn't jump.
    const int ran = *std::ranges::max_element(xs) - 150 - 14 * 6;
    CHECK(ran >= 32 && ran <= 40 && ran % 8 == 0);
    const Figure &p = session.game().player();
    const int back = 150 + ran + 14 * 6 - p.x;
    CHECK(p.animation == kStanding + 1 && back >= 32 && back <= 40 && back % 8 == 0);
}

} // namespace

static const test::Suite kSuite("noid.unit.controls", {{"declared", testDeclared},
                                                       {"keys", testKeys},
                                                       {"held", testHeld},
                                                       {"rebound", testRebound},
                                                       {"joystick", testJoystick},
                                                       {"play", testPlay}});
