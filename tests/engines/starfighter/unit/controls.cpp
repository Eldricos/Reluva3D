// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's unit tests: the player's bindings made the
// game's keys, sticks and mouse, and telling flight from its menus.
//
//   reluva-tests starfighter.unit.controls

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "engines/starfighter/host/control_maps.h"
#include "engines/starfighter/host/controls.h"
#include "tests/support/test.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::starfighter;

namespace {

using Settings = std::map<std::string, std::string>;
using Sent = std::vector<std::pair<uint32_t, bool>>;

constexpr uint32_t kSpace = 57;

struct Flying {
    Controls controls;
    Sent sent;
    uint32_t now = 0;
    Controls::Send send = [this](uint32_t code, bool down) { sent.emplace_back(code, down); };

    explicit Flying(const Settings &settings, bool sticks = true) {
        controls.configure(settings, sticks);
        controls.setFlight(true, send);
    }
    bool give(Event event) { return controls.event(event, send); }
    bool key(uint32_t code, bool down) {
        Event event;
        event.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        event.key = code;
        return give(event);
    }
    bool mouse(MouseButton button, bool down) {
        Event event;
        event.type = down ? EventType::kMouseDown : EventType::kMouseUp;
        event.button = button;
        return give(event);
    }
    /** What was sent since last asked for, a while after the last. */
    Sent update() {
        now += 100;
        controls.update(now, send);
        return std::exchange(sent, {});
    }
};

// As installed, the game's keys are its own, and the mouse's buttons press them.
void testInstalled() {
    Flying flying({});
    CHECK(flying.controls.keys() == installedKeys());
    CHECK(flying.key(key::kSpace, true) && flying.update().empty()); // the game's own to read
    CHECK(flying.key(key::kSpace, false));
    CHECK(!flying.mouse(MouseButton::kLeft, true));
    CHECK(flying.update() == Sent({{kSpace, true}}));
    CHECK(flying.update().empty());
    CHECK(!flying.mouse(MouseButton::kLeft, false));
    CHECK(flying.update() == Sent({{kSpace, false}}));
}

// A key held by two inputs is let go of with the last.
void testHeldTwice() {
    Flying flying({});
    flying.mouse(MouseButton::kLeft, true);
    CHECK(flying.update() == Sent({{kSpace, true}}));
    CHECK(!flying.key(key::kSpace, true) && !flying.key(key::kSpace, false));
    CHECK(flying.key(key::kSpace, true) == false);
    flying.mouse(MouseButton::kLeft, false);
    CHECK(flying.update().empty()); // still held by the key
    CHECK(flying.key(key::kSpace, false));
}

void testBound() {
    Flying flying({{"binding.flight.fire", "key:F"},
                   {"binding.flight.boost", "wheel:up"},
                   {"binding.flight.zoom", ""},
                   {"binding.flight.brake", "key:B"},
                   {"binding.flight.view", "key:B"},
                   {"binding.flight.pause", "key:Ctrl+P"}});
    const ProgKeys &keys = flying.controls.keys();
    CHECK(keys[0] == 0x21); // F's code
    CHECK(keys[9] == kNoKey && keys[11] == kNoKey && keys[16] == kNoKey);
    // None has the key of another, whatever it was installed with.
    for (const int key : {4, 10, 12, 13, 14})
        CHECK(keys[size_t(key)] >= 0x59 && keys[size_t(key)] <= 0x6f);

    // A turn of the wheel is a press long enough to be seen.
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = 1;
    flying.give(wheel);
    CHECK(flying.update() == Sent({{keys[12], true}}));
    flying.controls.update(flying.now + 10, flying.send);
    CHECK(flying.sent.empty());
    CHECK(flying.update() == Sent({{keys[12], false}}));

    // One key for two actions presses both.
    flying.key('b', true);
    CHECK(flying.update().size() == 2);
    flying.key('b', false);
    CHECK(flying.update().size() == 2);

    // The left button is nothing's now, and the game doesn't get it.
    CHECK(!flying.mouse(MouseButton::kLeft, true) && flying.update().empty());
}

// In a menu everything is the game's, and what's held as flight starts
// does nothing until it's let go.
void testMenus() {
    Flying flying({});
    flying.mouse(MouseButton::kLeft, true);
    CHECK(flying.update().size() == 1);
    flying.controls.setFlight(false, flying.send);
    CHECK(std::exchange(flying.sent, {}) == Sent({{kSpace, false}}));
    CHECK(flying.mouse(MouseButton::kLeft, false) && flying.mouse(MouseButton::kLeft, true));
    GamepadState pad;
    pad.buttons = 1u << kPadSouth;
    pad.axes[0] = 0.5f;
    const GamepadState given = flying.controls.controller(&pad);
    CHECK(given.buttons == pad.buttons && given.axes[0] == 0.5f);
    CHECK(flying.update().empty());
    flying.controls.setFlight(true, flying.send);
    CHECK(flying.update().empty());
    flying.controls.controller(nullptr);
    flying.mouse(MouseButton::kLeft, false);
    CHECK(flying.update().empty());
    flying.mouse(MouseButton::kLeft, true);
    CHECK(flying.update() == Sent({{kSpace, true}}));

    Event lost;
    lost.type = EventType::kFocusLost;
    CHECK(flying.give(lost) && std::exchange(flying.sent, {}) == Sent({{kSpace, false}}));
}

void testSteering() {
    const auto move = [](Flying &flying, float x, float y) {
        Event event;
        event.type = EventType::kMouseMove;
        event.moveX = x;
        event.moveY = y;
        CHECK(flying.controls.event(event, flying.send));
        return std::pair(event.moveX, event.moveY);
    };
    GamepadState pad;
    pad.axes[0] = -0.25f;
    pad.axes[1] = 0.75f;
    pad.axes[2] = 1;
    pad.buttons = 1u << kPadSouth;
    {
        Flying flying({});
        CHECK(move(flying, 3, -4) == std::pair(3.0f, -4.0f));
        const GamepadState given = flying.controls.controller(&pad);
        CHECK(given.axes[0] == -0.25f && given.axes[1] == 0.75f && given.axes[2] == 0 && given.buttons == 0);
        CHECK(flying.update() == Sent({{kSpace, true}}));
    }
    {
        // Pitch turned over, turning by the right stick, and not by the mouse.
        Flying flying({{"binding.flight.nose_down", "motion:y+;axis:1+"},
                       {"binding.flight.nose_up", "motion:y-;axis:1-"},
                       {"binding.flight.turn_left", "axis:2-"},
                       {"binding.flight.turn_right", "axis:2+"}});
        CHECK(move(flying, 3, -4) == std::pair(0.0f, 4.0f));
        const GamepadState given = flying.controls.controller(&pad);
        CHECK(given.axes[0] == 1 && given.axes[1] == -0.75f);
    }
    // A game with no controller: the stick presses the keys.
    Flying flying({}, false);
    flying.controls.controller(&pad);
    CHECK(flying.update() == Sent({{kSpace, true}, {208, true}}));
}

// A library with the calls to CControllerMap::Apply where the game's are,
// and a mapper with two maps, one of them put in force by each call.
void testMaps() {
    x86::Cpu cpu(16 << 20);
    x86::Win32Process process(cpu, "test.exe");
    const uint32_t base = process.memory().alloc(0x90000);
    constexpr uint32_t kApply = 0x81909;
    const auto call = [&](uint32_t at) {
        cpu.write8(base + at, 0xe8);
        cpu.write32(base + at + 1, kApply - (at + 5));
        cpu.write8(base + at + 5, 0xc3);
    };
    ControlMaps maps;
    CHECK(!maps.watch(process, base) && !maps.flight());
    cpu.write8(base + kApply, 0xc3);
    for (const uint32_t at : {0x82deau, 0x82fe5u, 0x8306fu})
        call(at);
    CHECK(maps.watch(process, base) && maps.current().empty());

    const auto node = [&](const std::string &name, uint32_t map) {
        const uint32_t text = process.memory().alloc(32);
        for (size_t i = 0; i < name.size(); ++i)
            cpu.write8(text + uint32_t(i), uint8_t(name[i]));
        const uint32_t at = process.memory().alloc(32);
        cpu.write32(at + 16, text);
        cpu.write32(at + 20, text + uint32_t(name.size()));
        cpu.write32(at + 28, map);
        return at;
    };
    const uint32_t mapper = process.memory().alloc(64);
    const uint32_t head = process.memory().alloc(32);
    const uint32_t menu = node("Menu.ctrl", 0x1000);
    const uint32_t vana = node("vana.ctrl", 0x2000);
    cpu.write32(mapper + 8, head);
    cpu.write32(head + 4, menu);
    cpu.write32(menu + 12, vana);
    const auto run = [&](uint32_t at, uint32_t map) {
        cpu.reg[x86::Cpu::ECX] = map;
        cpu.reg[x86::Cpu::ESI] = mapper;
        uint32_t result = 0;
        CHECK(!cpu.call(base + at, {}, result));
        CHECK(cpu.reg[x86::Cpu::ECX] == map);
    };
    run(0x82fe5, 0x2000);
    CHECK(maps.current() == "vana" && maps.flight());
    run(0x8306f, 0x1000);
    CHECK(maps.current() == "menu" && !maps.flight());
    run(0x82dea, 0x3000);
    CHECK(maps.current().empty() && !maps.flight());
}

} // namespace

static const reluva::test::Suite kSuite("starfighter.unit.controls",
                                        {
                                            {"installed", [](const std::filesystem::path &) { testInstalled(); }},
                                            {"held twice", [](const std::filesystem::path &) { testHeldTwice(); }},
                                            {"bound", [](const std::filesystem::path &) { testBound(); }},
                                            {"menus", [](const std::filesystem::path &) { testMenus(); }},
                                            {"steering", [](const std::filesystem::path &) { testSteering(); }},
                                            {"maps", [](const std::filesystem::path &) { testMaps(); }},
                                        });
