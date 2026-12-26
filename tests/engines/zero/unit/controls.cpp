// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: Star Wars Battlefront's controls, by its own keys and by
// what the player sets in Game Controls.

#include "engines/zero/swbf/player_controls.h"
#include "engines/zero/swbf/shell.h"
#include "engines/zero/swbf/shell_state.h"

#include "tests/support/test.h"

#include <cmath>
#include <set>

using namespace reluva;
using namespace reluva::zero::swbf;

namespace {

using Action = PlayerControls::Action;
using Mode = PlayerControls::Mode;

Event keyEvent(uint32_t key, bool down = true, uint16_t mods = 0) {
    Event out;
    out.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    out.key = key;
    out.mods = mods;
    return out;
}

Event buttonEvent(MouseButton button, bool down = true) {
    Event out;
    out.type = down ? EventType::kMouseDown : EventType::kMouseUp;
    out.button = button;
    return out;
}

Event wheelEvent(int way) {
    Event out;
    out.type = EventType::kMouseWheel;
    out.wheelY = way;
    return out;
}

Event moveEvent(float x, float y) {
    Event out;
    out.type = EventType::kMouseMove;
    out.moveX = x;
    out.moveY = y;
    return out;
}

void testOwnKeys(const std::filesystem::path &) {
    Profile profile;
    PlayerControls held;
    held.take(buttonEvent(MouseButton::kLeft));
    CHECK(held.holds(profile, Action::kFire) && held.pressed(profile, Action::kFire));
    CHECK(!held.holds(profile, Action::kJump));
    // Either key does it, until both are let go.
    held.take(keyEvent('w'));
    held.take(keyEvent(key::kUp));
    held.take(keyEvent('w', false));
    CHECK(held.holds(profile, Action::kForward));
    held.take(keyEvent(key::kUp, false));
    CHECK(!held.holds(profile, Action::kForward) && held.pressed(profile, Action::kForward));
    held.forget();
    CHECK(!held.pressed(profile, Action::kForward) && held.holds(profile, Action::kFire));
    // One that's nothing isn't the empty place of another.
    held.take(keyEvent(key::kUnknown));
    CHECK(!held.holds(profile, Action::kJump));
    held.take(wheelEvent(-1));
    CHECK(held.pressed(profile, Action::kLast) && !held.holds(profile, Action::kLast));
    held.take(moveEvent(3, -2));
    held.take(moveEvent(1, 0));
    CHECK(held.motion() == std::pair(4.0f, -2.0f));
    held.clear();
    CHECK(!held.holds(profile, Action::kFire) && !held.pressed(profile, Action::kLast) && held.motion().first == 0);
    // In a flyer other keys count.
    held.take(keyEvent('a'));
    CHECK(held.holds(profile, Action::kLeft) && held.turning(profile).first == 0);
    held.setMode(Mode::kFlyer);
    CHECK(!held.holds(profile, Action::kLeft) && held.turning(profile).first == -1);
}

// What Game Controls shows at first is what the game's own keys do.
void testDefaults(const std::filesystem::path &) {
    BindingSettings all;
    std::set<std::string> names;
    for (const input::Action &action : inputActions()) {
        CHECK(input::validBindingList(action.defaultBindings) && !action.label.empty());
        CHECK(names.insert(input::bindingKey(action)).second);
        all[input::bindingKey(action)] = input::encodeBindings(action.defaultBindings);
    }
    const Profile profile;
    constexpr Action kAll[] = {Action::kFire,      Action::kFireOther, Action::kJump,      Action::kPosture,
                               Action::kZoom,      Action::kView,      Action::kReload,    Action::kUse,
                               Action::kNext,      Action::kLast,      Action::kNextOther, Action::kLastOther,
                               Action::kPlayers,   Action::kChat,      Action::kTeamChat,  Action::kMap,
                               Action::kRight,     Action::kLeft,      Action::kForward,   Action::kBack,
                               Action::kTurnRight, Action::kTurnLeft,  Action::kLookUp,    Action::kLookDown};
    std::vector<Event> events = {buttonEvent(MouseButton::kLeft), buttonEvent(MouseButton::kRight),
                                 buttonEvent(MouseButton::kMiddle), wheelEvent(1), wheelEvent(-1)};
    for (uint32_t key = 1; key <= key::kRAlt; ++key)
        if (controlOfKey(key) != kNoControl)
            events.push_back(keyEvent(key));
    for (const Mode mode : {Mode::kFoot, Mode::kVehicle, Mode::kFlyer})
        for (const Event &event : events) {
            PlayerControls own;
            PlayerControls bound(all);
            for (PlayerControls *each : {&own, &bound}) {
                each->setMode(mode);
                each->take(event);
            }
            for (const Action action : kAll) {
                // Vehicles have no crouching to set.
                if (mode != Mode::kFoot && action == Action::kPosture)
                    continue;
                CHECK(own.pressed(profile, action) == bound.pressed(profile, action));
            }
        }
    PlayerControls bound(all);
    bound.take(moveEvent(5, -7));
    CHECK(bound.motion() == std::pair(5.0f, -7.0f));
}

void testBound(const std::filesystem::path &) {
    const Profile profile;
    PlayerControls held({{"binding.soldier.forward", "axis:1-"},
                         {"binding.soldier.fire", "axis:5+;key:E"},
                         {"binding.soldier.jump", ""},
                         {"binding.soldier.reload", "key:Ctrl+R"},
                         {"binding.soldier.turn", "axis:2"},
                         {"binding.battle.chat", "pad:GamepadBack"},
                         {"binding.flyer.look", "axis:3"}});
    GamepadState pad;
    pad.axes[1] = -0.6f;
    pad.axes[2] = 0.25f;
    pad.axes[3] = 0.5f;
    held.take(&pad);
    CHECK(std::abs(held.amount(profile, Action::kForward) - 0.6f) < 0.01f);
    CHECK(held.turning(profile) == std::pair(0.25f, 0.0f));
    // Its own keys do nothing any more, nor the mouse; the others go on.
    held.take(keyEvent('w'));
    held.take(keyEvent(key::kSpace));
    held.take(moveEvent(4, 4));
    CHECK(held.amount(profile, Action::kForward) < 0.7f && !held.holds(profile, Action::kJump));
    CHECK(held.motion() == std::pair(0.0f, 4.0f));
    held.take(keyEvent('s'));
    CHECK(held.holds(profile, Action::kBack));
    // A key given to one is no other's, and counts with Shift held; one with Ctrl needs it.
    held.take(keyEvent('e', true, keymod::kShift));
    CHECK(held.holds(profile, Action::kFire) && !held.holds(profile, Action::kUse));
    held.take(keyEvent('r'));
    CHECK(!held.holds(profile, Action::kReload));
    held.take(keyEvent('r', false));
    held.take(keyEvent('r', true, keymod::kCtrl));
    CHECK(held.holds(profile, Action::kReload));
    pad.buttons = 1u << uint32_t(kPadBack);
    held.take(&pad);
    CHECK(held.pressed(profile, Action::kChat));
    held.forget();
    held.take(&pad);
    CHECK(!held.pressed(profile, Action::kChat) && held.holds(profile, Action::kChat));

    // What's held when everything's let go of counts again once it's pressed again.
    pad.axes[5] = 1;
    held.take(&pad);
    held.clear();
    held.take(&pad);
    CHECK(!held.holds(profile, Action::kFire) && !held.pressed(profile, Action::kChat));
    held.take(static_cast<const GamepadState *>(nullptr));
    held.take(&pad);
    CHECK(held.holds(profile, Action::kFire) && held.pressed(profile, Action::kFire));
    // A flyer's nose goes the other way, as the player has it at first.
    held.setMode(Mode::kFlyer);
    CHECK(held.turning(profile).second == -0.5f);
    Event away;
    away.type = EventType::kFocusLost;
    held.take(away);
    CHECK(!held.holds(profile, Action::kChat));
}

void testMenus(const std::filesystem::path &) {
    MenuControls plain;
    for (const Event &event : {keyEvent(key::kReturn), buttonEvent(MouseButton::kLeft), wheelEvent(1)}) {
        const std::vector<Event> out = plain.take(event, true, false);
        CHECK(out.size() == 1 && out[0].type == event.type && out[0].key == event.key);
    }

    MenuControls menus({{"binding.menus.select", "pad:GamepadFaceDown"},
                        {"binding.menus.back", "key:B"},
                        {"binding.menus.pointer_x", "axis:0"},
                        {"binding.menus.scroll_down", "pad:GamepadDpadDown"},
                        {"binding.battle.pause", "pad:GamepadStart"}});
    CHECK(menus.take(buttonEvent(MouseButton::kLeft), true, false).empty());
    CHECK(menus.take(keyEvent(key::kEscape), true, false).empty());
    std::vector<Event> out = menus.take(keyEvent('b'), true, false);
    CHECK(out.size() == 1 && out[0].type == EventType::kKeyDown && out[0].key == key::kEscape);
    out = menus.take(keyEvent('b', false), true, false);
    CHECK(out.size() == 1 && out[0].type == EventType::kKeyUp && out[0].key == key::kEscape);
    // A name being written has a b in it.
    out = menus.take(keyEvent('b'), true, true);
    CHECK(out.size() == 1 && out[0].key == 'b');
    Event moved = moveEvent(30, 40);
    moved.mouseX = 30;
    moved.mouseY = 40;
    out = menus.take(moved, true, false);
    CHECK(out.size() == 1 && out[0].mouseX == 0 && out[0].mouseY == 40);
    GamepadState pad;
    pad.axes[0] = 1;
    pad.buttons = 1u << uint32_t(kPadSouth) | 1u << uint32_t(kPadDown);
    out = menus.take(&pad, 0.5f, true);
    CHECK(out.size() == 3 && out[0].type == EventType::kMouseMove && out[0].mouseX > 100 && out[0].mouseY == 40);
    CHECK(out[1].type == EventType::kMouseDown && out[1].mouseX == out[0].mouseX && out[2].wheelY == -1);
    pad.axes[0] = -1;
    pad.buttons = 0;
    out = menus.take(&pad, 10, true);
    CHECK(out.size() == 2 && out[0].mouseX == 0 && out[1].type == EventType::kMouseUp);

    // In a battle only the pause menu's is there.
    pad = {};
    pad.buttons = 1u << uint32_t(kPadSouth);
    CHECK(menus.take(&pad, 0.1f, false).empty());
    CHECK(menus.take(keyEvent(key::kEscape), false, false).empty());
    CHECK(menus.take(keyEvent('w'), false, false).size() == 1);
    pad.buttons = 1u << uint32_t(kPadStart);
    out = menus.take(&pad, 0.1f, false);
    CHECK(out.size() == 1 && out[0].key == key::kEscape && out[0].type == EventType::kKeyDown);
    // The menu that opened knows it's let go of.
    out = menus.take(&pad, 0.1f, true);
    CHECK(out.size() == 1 && out[0].type == EventType::kKeyUp);
}

const test::Suite kSuite("zero.unit.controls", {
                                                   {"own keys", testOwnKeys},
                                                   {"defaults", testDefaults},
                                                   {"game controls", testBound},
                                                   {"menus", testMenus},
                                               });

} // namespace
