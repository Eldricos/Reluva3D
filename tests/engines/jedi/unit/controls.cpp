// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the player's hands do in a mission and in the menus: by the game's
// own settings, by the launcher's, and with a controller; and the two kept in step.

#include "engines/jedi/game/control_list.h"
#include "engines/jedi/game/control_sync.h"
#include "engines/jedi/game/joystick.h"
#include "engines/jedi/game/mission_controls.h"
#include "engines/jedi/menus/menu_pad.h"
#include "engines/registry.h"
#include "tests/engines/jedi/fixtures.h"
#include "tests/support/native_binding_contract.h"
#include "tests/support/test.h"

#include <map>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::jedi;

namespace {

// Where the settings' file has the keys, the joystick's inputs and the mouse's.
constexpr size_t kKeysAt = 201;
constexpr size_t kJoystickAt = 226;
constexpr size_t kMouseAt = 242;

Event keyEvent(EventType type, uint32_t key, uint16_t mods = 0) {
    Event event;
    event.type = type;
    event.key = key;
    event.mods = mods;
    return event;
}
Event mouseEvent(EventType type, MouseButton button, float x = 0, float y = 0) {
    Event event;
    event.type = type;
    event.button = button;
    event.moveX = x;
    event.moveY = y;
    return event;
}
GamepadState padWith(std::initializer_list<GamepadButton> buttons, float x = 0, float y = 0) {
    GamepadState pad;
    for (const GamepadButton button : buttons)
        pad.buttons |= 1U << button;
    pad.axes[0] = x;
    pad.axes[1] = y;
    return pad;
}

void testOwnControls(const std::filesystem::path &) {
    GameSettings settings;
    MissionControls controls;
    controls.set(settings);
    const auto press = [&controls](uint32_t key) { controls.handle(keyEvent(EventType::kKeyDown, key)); };
    const auto letGo = [&controls](uint32_t key) { controls.handle(keyEvent(EventType::kKeyUp, key)); };
    press(key::kUp);
    press(key::kLeft);
    press('x');
    PlayerControls hands = controls.take();
    CHECK(hands.forward && hands.turnLeft && hands.jump && !hands.stepLeft && !hands.back && !hands.use);
    // With Alt, the arrows step aside.
    press(key::kLAlt);
    letGo('x');
    hands = controls.take();
    CHECK(hands.forward && !hands.turnLeft && hands.stepLeft && !hands.jump);
    // A pause ends with no more than the focus coming back.
    for (const EventType focus : {EventType::kFocusLost, EventType::kFocusGained}) {
        press(key::kUp);
        controls.handle(Event{.type = focus});
        hands = controls.take();
        CHECK(!hands.forward && !hands.stepLeft);
    }

    // The mouse turns and walks; what's less than a step is kept.
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 100, -100));
    hands = controls.take();
    CHECK(hands.mouseTurn == 280 && hands.mouseForward == 60 << 6 && hands.mouseStep == 0);
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 0.5F, 0));
    CHECK(controls.take().mouseTurn == 0);
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 0.5F, 0));
    CHECK(controls.take().mouseTurn == 2 && controls.take().mouseTurn == 0);
    // The right button walks, and the middle one has the mouse step aside.
    controls.handle(mouseEvent(EventType::kMouseDown, MouseButton::kRight));
    controls.handle(mouseEvent(EventType::kMouseDown, MouseButton::kMiddle));
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 100, 0));
    hands = controls.take();
    CHECK(hands.forward && hands.mouseTurn == 0 && hands.mouseStep == 140 << 7);
    controls.handle(mouseEvent(EventType::kMouseUp, MouseButton::kRight));
    CHECK(!controls.take().forward);

    // Without the mouse it does nothing; and other keys can be chosen.
    settings.mouseSensitivity = 0;
    settings.file[kKeysAt + 2] = 0x11; // W
    controls.release();
    controls.set(settings);
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 100, 100));
    controls.handle(mouseEvent(EventType::kMouseDown, MouseButton::kRight));
    press(key::kUp);
    hands = controls.take();
    CHECK(!hands.forward && hands.mouseTurn == 0 && hands.mouseForward == 0);
    press('w');
    CHECK(controls.take().forward);
}

void testCommands(const std::filesystem::path &) {
    MissionControls controls;
    controls.set({});
    for (const uint32_t key : {uint32_t('1'), uint32_t('0'), uint32_t(key::kTab), uint32_t(key::kF1 + 7)})
        controls.handle(keyEvent(EventType::kKeyDown, key));
    CHECK(controls.takeCommands() ==
          std::vector({Control::kWeapon1, Control::kWeapon10, Control::kMap, Control::kStowWeapon}));
    CHECK(controls.takeCommands().empty());
    // Alt has others.
    for (const uint32_t key : {uint32_t('-'), uint32_t('='), uint32_t(key::kF1 + 7)})
        controls.handle(keyEvent(EventType::kKeyDown, key, keymod::kAlt));
    CHECK(controls.takeCommands() ==
          std::vector({Control::kSmallerScreen, Control::kLargerScreen, Control::kMountWeapons}));
}

// The original's own code gave these places and times (0x2c2d4).
void testJoystick(const std::filesystem::path &) {
    CHECK(Joystick::curve(0) == 0 && Joystick::curve(0.3F) == 0 && Joystick::curve(0.5F) == 19660);
    CHECK(Joystick::curve(1) == kOne && Joystick::curve(-1) == -kOne && Joystick::curve(2) == kOne);

    Joystick stick;
    stick.read(padWith({kPadSouth, kPadUp}, 1, -1), 1000);
    CHECK(stick.value(Joystick::kAcross) == kOne && stick.value(Joystick::kDownwards) == -kOne);
    CHECK(stick.value(Joystick::kHatDownwards) == -kOne && stick.value(Joystick::kHatAcross) == 0);
    CHECK(stick.value(Joystick::kButton) == kOne && stick.value(Joystick::kButton + 1) == 0);
    CHECK(stick.value(Joystick::kClick) == kOne && stick.value(Joystick::kDouble) == 0);
    // Pressed again soon enough, it's the second of two for as long as it's held.
    stick.read(padWith({}), 1010);
    CHECK(stick.value(Joystick::kClick) == 0);
    for (const uint32_t clock : {1020U, 1040U, 1100U}) {
        stick.read(padWith({kPadSouth}), clock);
        CHECK(stick.value(Joystick::kDouble) == kOne && stick.value(Joystick::kClick) == 0);
    }
    stick.read(padWith({}), 1110);
    stick.read(padWith({kPadSouth}), 1200);
    CHECK(stick.value(Joystick::kDouble) == 0 && stick.value(Joystick::kClick) == kOne);
}

// A controller does nothing by the game's settings till they have a joystick.
void testController(const std::filesystem::path &) {
    GameSettings settings;
    settings.file[kJoystickAt + 0] = Joystick::kAcross;
    settings.file[kJoystickAt + 1] = Joystick::kDownwards;
    settings.file[kJoystickAt + 10] = Joystick::kButton;
    MissionControls controls;
    controls.set(settings);
    const GamepadState pad = padWith({kPadSouth}, 1, -1);
    controls.read(&pad, 1000);
    PlayerControls hands = controls.take();
    CHECK(hands.stickTurn == 0 && hands.stickForward == 0 && !hands.fire);
    settings.joystick = true;
    controls.set(settings);
    controls.read(&pad, 1000);
    hands = controls.take();
    CHECK(hands.stickTurn == kOne && hands.stickForward == kOne && hands.fire);
    controls.read(nullptr, 1010);
    hands = controls.take();
    CHECK(hands.stickTurn == 0 && !hands.fire);
}

// What the launcher has for a control is all of it, and does nothing else.
void testLaunchersControls(const std::filesystem::path &) {
    const std::map<std::string, std::string> bindings = {{"binding.mission.forward", "key:W;pad:GamepadL2"},
                                                         {"binding.mission.jump", ""},
                                                         {"binding.mission.turn", "axis:2"},
                                                         {"binding.mission.look", "motion:y"},
                                                         {"binding.mission.map", "key:M;pad:GamepadBack"},
                                                         {"binding.mission.next_weapon", "wheel:up"},
                                                         {"binding.mission.crouch", "mouse:left"},
                                                         {"binding.mission.data_pad", "key:Alt+P"},
                                                         {"binding.mission.speed_mode", "pad:GamepadFaceDown"}};
    MissionControls controls(bindings);
    controls.set({});
    controls.handle(keyEvent(EventType::kKeyDown, key::kUp));
    controls.handle(keyEvent(EventType::kKeyDown, 'x'));
    PlayerControls hands = controls.take();
    CHECK(!hands.forward && !hands.jump);
    controls.handle(keyEvent(EventType::kKeyDown, 'w', keymod::kShift));
    controls.handle(mouseEvent(EventType::kMouseDown, MouseButton::kLeft));
    hands = controls.take();
    CHECK(hands.forward && hands.crouch && !hands.fire);

    // Up and down of the mouse now looks, and across does nothing.
    controls.handle(mouseEvent(EventType::kMouseMove, MouseButton::kNone, 100, -100));
    hands = controls.take();
    CHECK(hands.mouseForward == 0 && hands.mouseTurn == 0 && hands.mouseLook > 0);

    controls.takeCommands();
    controls.handle(keyEvent(EventType::kKeyDown, 'p'));
    controls.read(nullptr, 1000);
    CHECK(controls.takeCommands().empty());
    controls.handle(keyEvent(EventType::kKeyUp, 'p'));
    controls.handle(keyEvent(EventType::kKeyDown, 'p', keymod::kAlt));
    controls.read(nullptr, 1000);
    CHECK(controls.takeCommands() == std::vector({Control::kDataPad}));
    controls.handle(keyEvent(EventType::kKeyUp, 'p'));
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = 1;
    controls.handle(wheel);
    CHECK(controls.takeCommands() == std::vector({Control::kNextWeapon}));

    // The controller works without the game's joystick; a command counts once however long it's held.
    GamepadState pad = padWith({kPadBack, kPadSouth});
    pad.axes[2] = -1;
    for (int frame = 0; frame < 3; ++frame) {
        controls.read(&pad, 1010);
        CHECK(controls.takeCommands() == (frame == 0 ? std::vector({Control::kMap}) : std::vector<Control>()));
        hands = controls.take();
        CHECK(hands.stickTurn == -kOne && hands.run);
    }
}

// The launcher tells the inputs of the two apart, and shows what each does at first.
void testList(const std::filesystem::path &) {
    std::set<std::string> ids;
    for (const input::Action &action : findEngine("jedi")->inputActions("darkforces")) {
        CHECK(ids.insert(action.context + "." + action.id).second && !action.label.empty());
        CHECK(input::validBindingList(action.defaultBindings));
    }
    CHECK(ids.size() == kControls + menuActions().size());
    CHECK(findEngine("jedi")->inputActions("another").empty());
    // What the list says a control starts with is what the game starts with.
    const GameSettings settings;
    for (const ControlInfo &info : controlList()) {
        std::vector<std::string> names;
        if (info.key >= 0)
            names = keyNames(settings.file[kKeysAt + size_t(info.key)]);
        else
            continue;
        std::vector<std::string> listed = input::bindings(info.defaults);
        std::erase_if(listed, [](const std::string &name) { return name.starts_with("mouse:"); });
        // Caps Lock isn't among the launcher's keys.
        CHECK(names == listed || info.control == Control::kSlowMode);
    }
}

void testMenuPad(const std::filesystem::path &) {
    MenuPad pad;
    Event event;
    // What's held as it starts, left from a mission, has to be let go of first.
    GamepadState state = padWith({kPadSouth});
    pad.read(&state, 1000);
    pad.read(&state, 1010);
    CHECK(!pad.poll(event));
    state = {};
    pad.read(&state, 1020);
    state = padWith({}, 1, 0);
    pad.read(&state, 1040);
    CHECK(pad.poll(event) && event.type == EventType::kMouseMove && event.mouseX == 164 && event.mouseY == 100);
    state = padWith({kPadSouth, kPadEast});
    pad.read(&state, 1060);
    CHECK(pad.poll(event) && event.type == EventType::kMouseDown && event.mouseX == 164);
    CHECK(pad.poll(event) && event.type == EventType::kKeyDown && event.key == key::kEscape);
    pad.read(nullptr, 1080);
    CHECK(pad.poll(event) && event.type == EventType::kMouseUp);
    CHECK(pad.poll(event) && event.type == EventType::kKeyUp && !pad.poll(event));
    // It goes no further than the screen.
    state = padWith({}, 1, 1);
    for (int i = 0; i < 100; ++i)
        pad.read(&state, 1100 + uint64_t(i) * 50);
    while (pad.poll(event)) {}
    CHECK(event.mouseX == 319 && event.mouseY == 199);
}

test::NativeBindingFixture makeFixture(const std::filesystem::path &tmp) {
    const std::filesystem::path install = tmp / "install";
    const std::filesystem::path saves = tmp / "saves";
    std::filesystem::create_directories(install);
    std::filesystem::create_directories(saves);
    PlayerFiles files(install, saves);
    CHECK(!files.writeSettings());

    test::NativeBindingFixture fixture;
    fixture.name = "darkforces";
    fixture.actions = controlActions();
    fixture.open = [install, saves] { return std::make_unique<SettingsBindingAdapter>(install, saves); };
    fixture.stored = [install, saves] {
        PlayerFiles now(install, saves);
        now.read();
        const std::vector<uint8_t> bytes = now.settings.encode();
        return std::string(bytes.begin(), bytes.end());
    };
    fixture.setBehind = [install, saves](const std::vector<std::string> &keys) {
        PlayerFiles now(install, saves);
        now.read();
        now.settings.file[kKeysAt + size_t(infoOf(Control::kJump).key)] = scanCodeOf(keys);
        CHECK(!now.writeSettings());
    };
    fixture.action = "binding.mission.jump";
    fixture.freeKeys = {"key:Home", "key:Keypad7"};
    fixture.otherFreeKeys = {"key:Q"};
    fixture.takenKeys = {"key:Tab"};
    return fixture;
}

void testSync(const std::filesystem::path &tmp) {
    test::NativeBindingFixture fixture = makeFixture(tmp / "adapter");
    test::checkNativeAdapter(fixture);
    test::checkNativeSynchronization(tmp, makeFixture(tmp / "sync"));

    // What the file has no room for: two keys, a button where there's none, and another control's key.
    const auto adapter = fixture.open();
    const input::BindingSnapshot before = adapter->readBindings();
    for (const auto &[control, keys] : {std::pair<std::string, std::vector<std::string>>{"jump", {"key:Q", "key:W"}},
                                        {"view_up", {"mouse:left"}},
                                        {"jump", {"key:C"}},
                                        {"jump", {"pad:GamepadFaceDown"}},
                                        {"map", {"key:M"}}})
        CHECK(!adapter->canApplyBindings(before, {{"binding.mission." + control, keys}}));
    CHECK(!adapter->canApplyBindings(before, {{"binding.mission.jump", {"mouse:left"}}})); // it fires

    // Turning's key is also stepping aside's in strafe mode; a button has its own place.
    CHECK(adapter->applyBindings(before, {{"binding.mission.turn_left", {"key:A"}},
                                          {"binding.mission.fire_primary", {}},
                                          {"binding.mission.jump", {"key:X", "mouse:left"}}}));
    PlayerFiles now(tmp / "adapter" / "install", tmp / "adapter" / "saves");
    now.read();
    CHECK(now.settings.file[kKeysAt + 1] == 0x1e && now.settings.file[kKeysAt + 11] == 0x1e);
    CHECK(now.settings.file[kMouseAt + 7] == 5 && now.settings.file[kMouseAt + 11] == 0);
}

} // namespace

static const test::Suite kSuite("jedi.unit.controls", {{"the game's own", testOwnControls},
                                                       {"commands", testCommands},
                                                       {"joystick", testJoystick},
                                                       {"controller", testController},
                                                       {"the launcher's", testLaunchersControls},
                                                       {"list", testList},
                                                       {"menus", testMenuPad},
                                                       {"kept in step", testSync}});
