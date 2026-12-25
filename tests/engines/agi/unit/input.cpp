// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: what the player does, from the inputs bound to it to
// the queue the game takes it from.

#include "engines/agi/controls.h"
#include "engines/agi/game/input.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

constexpr uint16_t kF1 = 0x3b00;

/** What is in a queue: a direction as itself, a controller from 1000 on, a key from 2000 on. */
std::vector<int> taken(InputQueue &queue) {
    std::vector<int> out;
    while (const std::optional<InputEvent> event = queue.take()) {
        const int base = event->kind == InputEvent::Kind::kKey          ? 2000
                         : event->kind == InputEvent::Kind::kController ? 1000
                                                                        : 0;
        out.push_back(base + event->value);
    }
    return out;
}

using Numbers = std::vector<int>;

void testQueue() {
    InputQueue queue;
    queue.addDirection(3);
    queue.addDirection(0); // letting go says nothing until keys are held
    queue.addController(7);
    queue.addKey('a');
    queue.holdKeys();
    queue.addDirection(0);
    CHECK(taken(queue) == Numbers({3, 1007, 2097, 0}));

    queue.addDirection(3);
    queue.addKey('b');
    queue.addKey('c');
    CHECK(queue.takeKey() == 'b' && queue.takeKey() == 'c' && !queue.takeKey());
    for (int i = 0; i < 30; ++i)
        queue.addKey('d');
    CHECK(taken(queue).size() == 19);
    queue.addKey('e');
    queue.clear();
    CHECK(!queue.take());
}

void testKeyMap() {
    KeyMap keys;
    keys.add(kF1, 2);
    keys.add('+', 19);
    keys.add(kF1, 5); // the first counts
    CHECK(keys.find(kF1) == 2 && keys.find('+') == 19 && !keys.find('1'));
}

Event keyEvent(EventType type, uint32_t key, uint16_t mods = 0) {
    Event event;
    event.type = type;
    event.key = key;
    event.mods = mods;
    return event;
}

/** A key pressed and let go, with the text it types. */
void press(Controls &controls, InputQueue &queue, uint32_t key, uint16_t mods = 0) {
    controls.event(keyEvent(EventType::kKeyDown, key, mods), queue);
    if (key >= ' ' && key < 0x7f && mods == 0) {
        Event text;
        text.type = EventType::kTextInput;
        text.text[0] = char(key);
        controls.event(text, queue);
    }
    controls.event(keyEvent(EventType::kKeyUp, key, mods), queue);
}

void testKeys() {
    Controls controls({});
    InputQueue queue;
    press(controls, queue, key::kReturn);
    press(controls, queue, key::kEscape);
    press(controls, queue, key::kF1);
    press(controls, queue, 's', keymod::kCtrl);
    press(controls, queue, 'y');
    press(controls, queue, '=');
    press(controls, queue, key::kBackspace);
    CHECK(taken(queue) == Numbers({2013, 2027, 2000 + kF1, 2000 + 0x3c00, 2000 + 'y', 2000 + '=', 2008}));
}

void testWalking() {
    Controls controls({});
    InputQueue queue;
    queue.holdKeys();
    // Two arrows go between them; each change is told once.
    controls.event(keyEvent(EventType::kKeyDown, key::kRight), queue);
    controls.event(keyEvent(EventType::kKeyDown, key::kRight), queue);
    controls.event(keyEvent(EventType::kKeyDown, key::kDown), queue);
    controls.event(keyEvent(EventType::kKeyUp, key::kRight), queue);
    CHECK(taken(queue) == Numbers({3, 4, 5}));
    controls.event(keyEvent(EventType::kKeyUp, key::kDown), queue);
    CHECK(taken(queue) == Numbers({0}));

    // A tap is let go once the game has had it.
    press(controls, queue, key::kHome);
    controls.step({nullptr, nullptr}, queue);
    CHECK(taken(queue) == Numbers({8}));
    controls.step({nullptr, nullptr}, queue);
    controls.step({nullptr, nullptr}, queue);
    CHECK(taken(queue) == Numbers({0}));

    GamepadState pad;
    pad.axes[0] = -0.9f;
    pad.axes[1] = -0.3f;
    controls.step({&pad, nullptr}, queue);
    controls.step({&pad, nullptr}, queue);
    CHECK(taken(queue) == Numbers({7}));
    controls.step({nullptr, nullptr}, queue);
    CHECK(taken(queue) == Numbers({0}));
}

void testBoundByPlayer() {
    Controls controls({{"binding.play.help", "key:H"}, {"binding.play.left", "key:A"}, {"binding.play.accept", ""}});
    InputQueue queue;
    queue.holdKeys();
    press(controls, queue, 'h');
    press(controls, queue, 'a');
    press(controls, queue, key::kReturn);
    press(controls, queue, key::kF1);
    CHECK(taken(queue) == Numbers({2000 + kF1, 7}));
    controls.step({nullptr, nullptr}, queue);
    CHECK(taken(queue) == Numbers({0}));

    // But in a name they are letters, and Enter ends it whatever is bound.
    controls.setTyping(true);
    press(controls, queue, 'h');
    press(controls, queue, key::kBackspace);
    press(controls, queue, 'x', keymod::kCtrl);
    press(controls, queue, '=');
    press(controls, queue, key::kReturn);
    std::vector<int> keys;
    while (const std::optional<uint16_t> key = queue.takeKey())
        keys.push_back(*key);
    CHECK(keys == Numbers({kF1, 'h', 8, 24, '=', 13}));
}

void testWheel() {
    Controls controls({{"binding.play.louder", "wheel:up"}});
    InputQueue queue;
    Event turn;
    turn.type = EventType::kMouseWheel;
    turn.wheelY = 1;
    for (int i = 0; i < 3; ++i) {
        controls.event(turn, queue);
        controls.step({nullptr, nullptr}, queue);
    }
    CHECK(taken(queue) == Numbers({2000 + '=', 2000 + '=', 2000 + '='}));
}

// Each action does the same from any kind of input as from a key.
void testAnyInput() {
    Event click;
    click.button = MouseButton::kMiddle;
    Event turn;
    turn.type = EventType::kMouseWheel;
    turn.wheelY = -1;
    GamepadState button;
    button.buttons = 1U << kPadNorth;
    GamepadState stick;
    stick.axes[3] = 0.9f;
    for (const input::Action &action : playActions()) {
        const auto from = [&](const std::string &token) {
            Controls controls({{input::bindingKey(action), token}});
            InputQueue queue;
            queue.holdKeys();
            if (token == "key:J")
                controls.event(keyEvent(EventType::kKeyDown, 'j'), queue);
            click.type = EventType::kMouseDown;
            if (token == "mouse:middle")
                controls.event(click, queue);
            if (token == "wheel:down")
                controls.event(turn, queue);
            const GamepadState *const pad = token.starts_with("pad")    ? &button
                                            : token.starts_with("axis") ? &stick
                                                                        : nullptr;
            controls.step({pad, nullptr}, queue);
            Numbers done = taken(queue);
            controls.event(keyEvent(EventType::kKeyUp, 'j'), queue);
            click.type = EventType::kMouseUp;
            controls.event(click, queue);
            controls.step({nullptr, nullptr}, queue);
            controls.step({nullptr, nullptr}, queue);
            const Numbers after = taken(queue);
            done.insert(done.end(), after.begin(), after.end());
            return done;
        };
        const Numbers byKey = from("key:J");
        CHECK(!byKey.empty() && byKey.size() <= 2);
        for (const char *const token : {"mouse:middle", "wheel:down", "pad:GamepadFaceUp", "axis:3+"})
            CHECK(from(token) == byKey);
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("agi.unit.input", {
                                 {"queue", [](const std::filesystem::path &) { testQueue(); }},
                                 {"key map", [](const std::filesystem::path &) { testKeyMap(); }},
                                 {"keys", [](const std::filesystem::path &) { testKeys(); }},
                                 {"walking", [](const std::filesystem::path &) { testWalking(); }},
                                 {"bound by the player", [](const std::filesystem::path &) { testBoundByPlayer(); }},
                                 {"wheel", [](const std::filesystem::path &) { testWheel(); }},
                                 {"any input", [](const std::filesystem::path &) { testAnyInput(); }},
                             });
