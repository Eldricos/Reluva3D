// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The keys the game gets for what the player presses.

#include "engines/wof/controls.h"

#include "engines/wof/game/keys.h"
#include "tests/support/test.h"

#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <utility>

using namespace reluva;
using namespace reluva::wof;

namespace {

// What it gets for a key that isn't one of its own.
constexpr uint32_t kAnother = key::kEscape;
constexpr uint32_t kNothing = 0;

struct Player {
    explicit Player(const std::map<std::string, std::string> &settings = {}) : controls(settings) {}

    uint32_t give(const Event &event) { return controls.event(event, asked).value_or(kNothing); }
    uint32_t press(uint32_t key, uint16_t mods = 0, bool repeat = false) {
        return give({.type = EventType::kKeyDown, .key = key, .mods = mods, .repeat = repeat});
    }
    uint32_t click(MouseButton button) { return give({.type = EventType::kMouseDown, .button = button}); }
    uint32_t look() { return controls.look({&pad, nullptr}, asked).value_or(kNothing); }

    Controls controls;
    Question asked = Question::kNone;
    GamepadState pad;
};

constexpr uint32_t bit(GamepadButton button) {
    return 1u << unsigned(button);
}

void testDefaults(const std::filesystem::path &) {
    // As they are, every key the game has, whatever is asked.
    for (int question = 0; question <= int(Question::kLeave); ++question) {
        Player player;
        player.asked = Question(question);
        for (const uint32_t key :
             {kF1, kF3, kF5, uint32_t('a'), uint32_t('e'), uint32_t('n'), uint32_t('y'), uint32_t('z'), key::kSpace,
              key::kUp, key::kDown, key::kLeft, key::kDelete, key::kBackspace, key::kReturn, key::kKpEnter, key::kEnd})
            CHECK(player.press(key) == key && player.press(key, 0, true) == key);
        CHECK(!player.give({.type = EventType::kKeyUp, .key = kF1}) && !player.click(MouseButton::kLeft));
        CHECK(!player.look());
    }
}

void testAsDos(const std::filesystem::path &) {
    Player player;
    for (const Question asked : {Question::kStart, Question::kMove, Question::kName}) {
        player.asked = asked;
        // Nothing for Shift and the like, nor for a key a PC of 1987 didn't have.
        CHECK(!player.press(key::kLShift, keymod::kShift) && !player.press(key::kRCtrl, keymod::kCtrl));
        CHECK(!player.press(key::kLAlt, keymod::kAlt) && !player.press(key::kUnknown) && !player.press(key::kF1 + 11));
        // With Shift, most are as without it; with the others, none is.
        CHECK(player.press('q', keymod::kShift) == 'q' && player.press(key::kSpace, keymod::kShift) == key::kSpace);
        CHECK(player.press(key::kBackspace, keymod::kShift) == key::kBackspace);
        CHECK(player.press(kF5, keymod::kShift) == kAnother && player.press('q', keymod::kCtrl) == kAnother);
        CHECK(player.press('q', keymod::kAlt) == kAnother);
    }
}

void testBound(const std::filesystem::path &) {
    Player player({{"binding.turn.spin", "key:S;mouse:left;wheel:up"},
                   {"binding.turn.solve", ""},
                   {"binding.typing.finish", "key:Tab"},
                   {"binding.typing.take_back", "key:Ctrl+Z;key:Backspace"},
                   {"binding.lists.up", "key:LeftShift"},
                   {"binding.general.leave", "key:Escape"}});
    player.asked = Question::kMove;
    CHECK(player.press('s') == kF1 && player.press('s', keymod::kShift) == kF1);
    CHECK(player.click(MouseButton::kLeft) == kF1 && !player.click(MouseButton::kRight));
    CHECK(player.give({.type = EventType::kMouseWheel, .wheelY = 1}) == kF1);
    CHECK(!player.give({.type = EventType::kMouseWheel, .wheelY = -1}));
    // Taken from their controls, those are any other key; what wasn't changed is as it was.
    CHECK(player.press(kF1) == kAnother && player.press(kF5) == kAnother && player.press(kF3) == kF3);
    // For other questions they're themselves.
    player.asked = Question::kPeople;
    CHECK(player.press(kF1) == kF1 && player.press(kF5) == kF5 && !player.click(MouseButton::kLeft));
    player.asked = Question::kConsonant;
    CHECK(player.press('s') == 's');
    player.asked = Question::kAnswer;
    CHECK(player.press('s') == 's' && player.press(key::kTab) == key::kReturn);
    CHECK(player.press(key::kReturn) == kAnother && player.press(key::kLeft) == kAnother);
    CHECK(player.press('z', keymod::kCtrl) == key::kBackspace && player.press('z') == 'z');
    player.asked = Question::kPrize;
    CHECK(player.press(key::kLShift, keymod::kShift) == key::kUp && player.press(key::kReturn) == key::kReturn);
    player.asked = Question::kNone;
    CHECK(player.press(key::kEscape) == key::kEnd && player.press(key::kEnd) == kAnother);
}

void testControllers(const std::filesystem::path &) {
    Player player({{"binding.general.continue", "pad:GamepadFaceDown"},
                   {"binding.turn.spin", "pad:GamepadFaceDown;joybutton:3"},
                   {"binding.turn.buy_vowel", "axis:0+"},
                   {"binding.lists.down", "axis:1+"}});
    player.asked = Question::kStart;
    CHECK(!player.look());
    // Once, however long it's held, and not again for what's asked next.
    player.pad.buttons = bit(kPadSouth);
    CHECK(player.look() == key::kSpace && !player.look());
    player.asked = Question::kMove;
    CHECK(!player.look() && !player.look());
    player.pad.buttons = 0;
    CHECK(!player.look());
    player.pad.buttons = bit(kPadSouth);
    CHECK(player.look() == kF1 && !player.look());
    player.pad = {};
    CHECK(!player.look());
    player.pad.axes[0] = 0.9f;
    CHECK(player.look() == kF3 && !player.look());
    player.pad = {};
    CHECK(!player.look());
    // As a joystick's own events too.
    CHECK(!player.give({.type = EventType::kJoyButtonDown, .joyButton = 3}) && player.look() == kF1);
    CHECK(!player.give({.type = EventType::kJoyButtonUp, .joyButton = 3}) && !player.look());

    // What's held as the window loses focus has to be let go of first.
    player.pad.buttons = bit(kPadSouth);
    player.give({.type = EventType::kFocusLost});
    CHECK(!player.look() && !player.look());
    player.pad = {};
    CHECK(!player.look());
    player.pad.buttons = bit(kPadSouth);
    CHECK(player.look() == kF1);
}

void testEveryControl(const std::filesystem::path &) {
    // Each can be bound to anything, and pressed by it.
    const std::map<std::string, Question> asked = {
        {"turn", Question::kMove},      {"free_spin", Question::kFreeSpin}, {"typing", Question::kAnswer},
        {"lists", Question::kChampion}, {"players", Question::kPeople},     {"champions", Question::kReturning},
        {"general", Question::kStart},  {"game_over", Question::kAgain},
    };
    std::set<std::string> contexts;
    std::set<std::string> ids;
    for (const input::Action &action : actions()) {
        contexts.insert(action.context);
        CHECK(ids.insert(action.id).second && !action.defaultBindings.empty());
        for (const std::string &token : action.defaultBindings)
            CHECK(input::validBinding(token));
        Player player({{input::bindingKey(action), "key:F9;mouse:middle;pad:GamepadStart"}});
        player.asked = asked.at(action.context);
        const uint32_t key = player.press(key::kF1 + 8);
        CHECK(key && key != key::kF1 + 8 && key != kAnother);
        CHECK(player.click(MouseButton::kMiddle) == key && !player.look());
        player.pad.buttons = bit(kPadStart);
        CHECK(player.look() == key);
    }
    CHECK(contexts.size() == asked.size());
}

} // namespace

static const test::Suite kSuite("wof.unit.controls", {{"the game's own keys", testDefaults},
                                                      {"keys as DOS gives them", testAsDos},
                                                      {"bound to others", testBound},
                                                      {"controllers", testControllers},
                                                      {"every control", testEveryControl}});
