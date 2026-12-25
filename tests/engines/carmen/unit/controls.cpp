// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's controls: what each input gives the game, as bound by
// default and by the player.

#include "engines/carmen/tools/player.h"
#include "engines/carmen/ui/controls.h"
#include "tests/support/test.h"

#include <map>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

using Settings = std::map<std::string, std::string>;
using Inputs = std::vector<Input>;

// A player who has a controller too.
class PadPlayer : public Player {
public:
    GamepadState pad;
    bool connected = true;
    bool readGamepad(int player, GamepadState &state) override {
        state = pad;
        return connected && player == 0;
    }
};

Inputs taken(Controls &controls) {
    Inputs all;
    while (true) {
        const Input input = controls.take();
        if (input == Input::kNone)
            return all;
        all.push_back(input);
    }
}

// What comes of what's planned, looked at every ten milliseconds.
Inputs played(Player &player, Controls &controls, uint64_t millis) {
    Inputs all;
    for (const uint64_t end = player.getMillis() + millis; player.getMillis() < end; player.delayMillis(10)) {
        controls.gather(player);
        for (const Input input : taken(controls))
            all.push_back(input);
    }
    return all;
}

void testActions() {
    std::set<std::string> ids;
    std::set<std::string> inputs; // each for one thing only
    for (const input::Action &action : playActions()) {
        CHECK(ids.insert(action.id).second && !action.defaultBindings.empty());
        for (const std::string &binding : action.defaultBindings) {
            CHECK(input::validBinding(binding));
            CHECK(inputs.insert(binding).second);
        }
    }
}

void testKeys() {
    const auto pressed = [](const Settings &settings, uint32_t key, uint16_t mods = 0) {
        Player player;
        Controls controls(settings);
        player.press(0, key, mods);
        return played(player, controls, 100);
    };
    CHECK(pressed({}, key::kReturn) == Inputs({Input::kChoose}));
    CHECK(pressed({}, key::kEscape) == Inputs({Input::kCancel}));
    CHECK(pressed({}, key::kLeft) == Inputs({Input::kLeft}) && pressed({}, key::kDown) == Inputs({Input::kDown}));
    CHECK(pressed({}, key::kSpace) == Inputs({Input::kNext}) && pressed({}, key::kTab) == Inputs({Input::kMode}));
    CHECK(pressed({}, 'v', keymod::kCtrl) == Inputs({Input::kVersion}));
    CHECK(pressed({}, 'q', keymod::kCtrl) == Inputs({Input::kQuit}));
    CHECK(pressed({}, key::kPageUp) == Inputs({Input::kPageUp}));
    CHECK(pressed({}, key::kPageDown) == Inputs({Input::kPageDown}));
    CHECK(pressed({}, key::kDelete) == Inputs({Input::kDelete}));
    // One bound to nothing is still a key.
    CHECK(pressed({}, 'x') == Inputs({Input::kOther}) && pressed({}, key::kLShift).empty());
    CHECK(pressed({}, 'v') == Inputs({Input::kOther}));

    const Settings changed = {{"binding.play.choose", "key:X"}, {"binding.play.button_up", "key:Enter"}};
    CHECK(pressed(changed, 'x') == Inputs({Input::kChoose}));
    CHECK(pressed(changed, key::kReturn) == Inputs({Input::kUp}));
}

void testTyping() {
    Player player;
    Controls controls({});
    controls.type(true);
    player.type(0, "Hi x!");
    player.press(600, key::kBackspace);
    player.press(700, key::kReturn);
    player.press(800, key::kEscape);
    player.press(900, 'q', keymod::kCtrl);
    // None of them is an input; Ctrl+Q is still the way out.
    CHECK(played(player, controls, 1000) == Inputs({Input::kQuit}) && controls.typed() == "Hi x!\b\r\x1b");
    CHECK(controls.typed().empty());
    player.click(1000, 1, 1);
    CHECK(played(player, controls, 100) == Inputs({Input::kChoose}));
    player.type(1200, "x");
    played(player, controls, 200);
    controls.type(false);
    CHECK(controls.typed().empty());
    player.press(1400, 'x');
    CHECK(played(player, controls, 200) == Inputs({Input::kOther}) && controls.typed().empty());
}

void testRepeats() {
    const auto held = [](uint32_t key) {
        Player player;
        Controls controls({});
        Event down;
        down.type = EventType::kKeyDown;
        down.key = key;
        player.at(0, down);
        return played(player, controls, 1000).size();
    };
    CHECK(held(key::kRight) == 6); // at once, after 500 ms, then every 100: 92, by steps of 10
    CHECK(held(key::kReturn) == 1 && held(key::kEscape) == 1 && held(key::kTab) == 1);

    // A pause lets go of what's held, as its release then goes unseen.
    Player player;
    Controls controls({});
    Event event;
    event.type = EventType::kKeyDown;
    event.key = key::kRight;
    player.at(0, event);
    event = {};
    event.type = EventType::kFocusLost;
    player.at(100, event);
    event.type = EventType::kFocusGained;
    player.at(120, event);
    CHECK(played(player, controls, 1000).size() == 1);
}

void testPointer() {
    Player player;
    Controls controls({});
    CHECK(controls.pointer() == Point(160, 100));
    player.click(0, 12, 34);
    // A press let go of between two looks still counts.
    CHECK(played(player, controls, 100) == Inputs({Input::kChoose}) && controls.pointer() == Point(12, 34));
    Event down;
    down.type = EventType::kMouseDown;
    Event up;
    up.type = EventType::kMouseUp;
    down.button = up.button = MouseButton::kRight;
    player.at(200, down);
    player.at(200, up);
    CHECK(played(player, controls, 200) == Inputs({Input::kCancel}));
    controls.movePointer({-5, 500});
    CHECK(controls.pointer() == Point(0, 199));

    // The mouse can do something else instead.
    Player other;
    Controls bound({{"binding.play.button_right", "motion:x+"}});
    other.move(0, 12, 34);
    CHECK(played(other, bound, 50) == Inputs({Input::kRight}) && bound.pointer() == Point(160, 100));
}

void testController() {
    PadPlayer player;
    Controls controls({});
    played(player, controls, 50);
    player.pad.axes[0] = 1;
    player.pad.axes[1] = -0.1f; // within the dead zone
    CHECK(played(player, controls, 500).empty());
    CHECK(controls.pointer().x > 270 && controls.pointer().x < 290 && controls.pointer().y == 100);
    played(player, controls, 1000);
    CHECK(controls.pointer().x == 319);
    player.pad.axes[0] = 0;
    const auto pressed = [&](GamepadButton button) {
        player.pad.buttons = 1U << button;
        const Inputs all = played(player, controls, 100);
        player.pad.buttons = 0;
        played(player, controls, 50);
        return all;
    };
    CHECK(pressed(kPadSouth) == Inputs({Input::kChoose}) && pressed(kPadEast) == Inputs({Input::kCancel}));
    CHECK(pressed(kPadLeft) == Inputs({Input::kLeft}) && pressed(kPadUp) == Inputs({Input::kUp}));
    CHECK(pressed(kPadRightShoulder) == Inputs({Input::kNext}));
    // Pulled out with a button held, it's let go.
    player.pad.buttons = 1U << kPadRight;
    CHECK(played(player, controls, 100) == Inputs({Input::kRight}));
    player.connected = false;
    CHECK(played(player, controls, 1000).empty());
}

void testLeaving() {
    Player player;
    Controls controls({});
    played(player, controls, 50);
    CHECK(!controls.leaving());
    player.leave(60);
    played(player, controls, 50);
    CHECK(controls.leaving());
}

} // namespace

static const test::Suite kSuite("carmen.unit.controls",
                                {{"actions", [](const std::filesystem::path &) { testActions(); }},
                                 {"keys", [](const std::filesystem::path &) { testKeys(); }},
                                 {"typing", [](const std::filesystem::path &) { testTyping(); }},
                                 {"repeats", [](const std::filesystem::path &) { testRepeats(); }},
                                 {"pointer", [](const std::filesystem::path &) { testPointer(); }},
                                 {"controller", [](const std::filesystem::path &) { testController(); }},
                                 {"leaving", [](const std::filesystem::path &) { testLeaving(); }}});
