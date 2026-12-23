// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Loco's unit tests: the game's controls, as the player binds them,
// turned into the input the game takes.
//
//   reluva-tests legoloco.unit.controls

#include "engines/legoloco/host/controls.h"

#include "common/headless_system.h"
#include "tests/support/test.h"

#include <filesystem>
#include <optional>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::legoloco;

namespace {

// A window with one controller, in the state the test gives, and a
// record of where the pointer was put.
class Pads : public HeadlessSystem {
public:
    std::optional<GamepadState> pad;
    std::vector<std::pair<int, int>> warps;
    bool readGamepad(int index, GamepadState &out) override {
        if (index != 0 || !pad)
            return false;
        out = *pad;
        return true;
    }
    void warpMouse(int x, int y) override { warps.emplace_back(x, y); }
};

struct Game {
    std::vector<Event> events;
    void input(const Event &ev) { events.push_back(ev); }
    bool has(EventType type, uint32_t key = key::kUnknown) const {
        for (const Event &ev : events)
            if (ev.type == type && (key == key::kUnknown || ev.key == key))
                return true;
        return false;
    }
};

using Controls = input::PointerInput<Game>;

Event mouse(EventType type, int x, int y, MouseButton button = MouseButton::kLeft) {
    Event ev;
    ev.type = type;
    ev.button = button;
    ev.mouseX = x;
    ev.mouseY = y;
    return ev;
}

Event keyEvent(EventType type, uint32_t key) {
    Event ev;
    ev.type = type;
    ev.key = key;
    return ev;
}

// Every action named and labelled, in one context, each with the game's
// own input and a controller's as defaults; the wheel and the middle
// button aren't, as the game reads neither.
void testDeclared() {
    const std::vector<input::Action> actions = controlActions();
    CHECK(actions.size() == 9);
    for (const input::Action &action : actions) {
        CHECK(action.context == "game" && !action.label.empty() && action.defaultBindings.size() == 2);
        for (const std::string &token : action.defaultBindings)
            CHECK(input::validBinding(token));
        CHECK(action.id.rfind("wheel", 0) != 0 && action.id != "middle_click");
    }
    for (const auto &[id, key] : controlLayout().keys) {
        bool declared = false;
        for (const input::Action &action : actions)
            declared |= action.id == id;
        CHECK(declared);
    }
}

// As the game has them: the buttons click where the mouse is, Escape,
// Enter and W are themselves, and a typed letter is the letter.
void testDefaults() {
    Pads sys;
    Game game;
    Controls controls(controlLayout(), {});
    controls.setBounds(1024, 768);
    controls.update(sys, game, 1);
    controls.event(game, mouse(EventType::kMouseMove, 100, 50));
    controls.event(game, mouse(EventType::kMouseDown, 100, 50));
    controls.event(game, mouse(EventType::kMouseUp, 100, 50));
    controls.event(game, mouse(EventType::kMouseDown, 100, 50, MouseButton::kRight));
    controls.event(game, mouse(EventType::kMouseUp, 100, 50, MouseButton::kRight));
    for (const uint32_t key : {key::kEscape, key::kReturn, uint32_t('w'), uint32_t('f')}) {
        controls.event(game, keyEvent(EventType::kKeyDown, key));
        controls.event(game, keyEvent(EventType::kKeyUp, key));
    }
    CHECK(game.events.size() == 13);
    if (game.events.size() != 13)
        return;
    CHECK(game.events[1].type == EventType::kMouseDown && game.events[1].button == MouseButton::kLeft &&
          game.events[1].mouseX == 100 && game.events[1].mouseY == 50);
    CHECK(game.events[2].type == EventType::kMouseUp);
    CHECK(game.events[3].type == EventType::kMouseDown && game.events[3].button == MouseButton::kRight);
    CHECK(game.events[5].type == EventType::kKeyDown && game.events[5].key == key::kEscape);
    CHECK(game.events[7].type == EventType::kKeyDown && game.events[7].key == key::kReturn);
    CHECK(game.events[9].type == EventType::kKeyDown && game.events[9].key == 'w');
    CHECK(game.events[11].type == EventType::kKeyDown && game.events[11].key == 'f');
}

// Bound to other inputs, the actions press the game's own: a key clicks,
// another leaves; the keys taken go to the game no more.
void testRebound() {
    Pads sys;
    Game game;
    Controls controls(controlLayout(), {{"binding.game.left_click", "key:Space"}, {"binding.game.escape", "key:X"}});
    controls.update(sys, game, 1);
    controls.event(game, mouse(EventType::kMouseMove, 30, 40));
    controls.event(game, keyEvent(EventType::kKeyDown, key::kSpace));
    CHECK(game.has(EventType::kMouseDown) && !game.has(EventType::kKeyDown, key::kSpace));
    CHECK(game.events.back().mouseX == 30 && game.events.back().mouseY == 40);
    controls.event(game, keyEvent(EventType::kKeyUp, key::kSpace));
    CHECK(game.has(EventType::kMouseUp));
    controls.event(game, keyEvent(EventType::kKeyDown, 'x'));
    CHECK(game.has(EventType::kKeyDown, key::kEscape) && !game.has(EventType::kKeyDown, 'x'));
}

// A stick moves the pointer where the game reads it, 24 pixels a tick of
// 50 ms at full tilt, no further than the screen's edge, and the system's
// pointer with it; its button clicks where the pointer has got to.
void testController() {
    Pads sys;
    Game game;
    Controls controls(controlLayout(), {});
    controls.setBounds(800, 600);
    controls.update(sys, game, 1);
    controls.event(game, mouse(EventType::kMouseMove, 300, 200));
    sys.pad = GamepadState{};
    sys.pad->axes[0] = 1;
    controls.update(sys, game, 51);
    CHECK(game.events.back().type == EventType::kMouseMove && game.events.back().mouseX == 324 &&
          game.events.back().mouseY == 200);
    CHECK(!sys.warps.empty() && sys.warps.back() == std::make_pair(324, 200));
    for (uint64_t t = 101; t < 3000; t += 50)
        controls.update(sys, game, t);
    CHECK(game.events.back().mouseX == 799);
    sys.pad->axes[0] = 0;
    sys.pad->buttons = 1u << kPadSouth;
    controls.update(sys, game, 3001);
    CHECK(game.events.back().type == EventType::kMouseDown && game.events.back().mouseX == 799 &&
          game.events.back().mouseY == 200);
    controls.release(game);
    CHECK(game.events.back().type == EventType::kMouseUp);
}

// A stick held as the game starts moves nothing until it's let go.
void testArming() {
    Pads sys;
    Game game;
    Controls controls(controlLayout(), {});
    sys.pad = GamepadState{};
    sys.pad->axes[0] = 1;
    controls.update(sys, game, 1);
    controls.update(sys, game, 51);
    CHECK(game.events.empty());
}

// Keys held as the window loses focus are let go.
void testFocus() {
    Pads sys;
    Game game;
    Controls controls(controlLayout(), {});
    controls.update(sys, game, 1);
    controls.event(game, keyEvent(EventType::kKeyDown, 'a'));
    Event lost;
    lost.type = EventType::kFocusLost;
    controls.event(game, lost);
    CHECK(game.events.size() == 2 && game.events.back().type == EventType::kKeyUp && game.events.back().key == 'a');
}

} // namespace

static const reluva::test::Suite kSuite("legoloco.unit.controls",
                                        {
                                            {"declared", [](const std::filesystem::path &) { testDeclared(); }},
                                            {"defaults", [](const std::filesystem::path &) { testDefaults(); }},
                                            {"rebound", [](const std::filesystem::path &) { testRebound(); }},
                                            {"controller", [](const std::filesystem::path &) { testController(); }},
                                            {"arming", [](const std::filesystem::path &) { testArming(); }},
                                            {"focus", [](const std::filesystem::path &) { testFocus(); }},
                                        });
