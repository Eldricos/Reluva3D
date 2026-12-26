// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu's unit tests: what Part 1 is played by, its controls, its waits
// and its speaker, and the texts read from its program.

#include "common/headless_system.h"
#include "engines/paganitzu/audio/speaker.h"
#include "engines/paganitzu/formats/program.h"
#include "engines/paganitzu/game/part_rules.h"
#include "engines/paganitzu/ui/console.h"
#include "engines/paganitzu/ui/controls.h"

#include "tests/engines/paganitzu/files.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::paganitzu;

namespace {

constexpr int kPart = 1;

Event keyEvent(EventType type, uint32_t key, bool repeat = false) {
    Event event;
    event.type = type;
    event.key = key;
    event.repeat = repeat;
    return event;
}

Event down(uint32_t key, bool repeat = false) {
    return keyEvent(EventType::kKeyDown, key, repeat);
}

Event up(uint32_t key) {
    return keyEvent(EventType::kKeyUp, key);
}

void testSteps() {
    Controls controls(kPart, {});
    CHECK(controls.step() == 0);
    controls.event(down(key::kLeft));
    CHECK(controls.step() == kStepLeft);
    controls.event(down(key::kUp)); // of two held, up comes before left
    CHECK(controls.step() == kStepUp);
    controls.event(up(key::kUp));
    CHECK(controls.step() == kStepLeft);
    controls.event(up(key::kLeft));
    CHECK(controls.step() == 0);
}

void testJoystick() {
    Controls controls(kPart, {});
    GamepadState pad;
    pad.axes[0] = 1;
    pad.axes[1] = -1;
    controls.controller(&pad);
    CHECK(controls.step() == kStepRight); // sideways comes first, unlike on the keyboard
    pad.axes[0] = 0;
    controls.controller(&pad);
    CHECK(controls.step() == kStepUp);
    pad.axes[1] = -0.1F; // a worn stick at rest
    controls.controller(&pad);
    CHECK(controls.step() == 0);
    pad.buttons = 1U << kPadEast;
    controls.controller(&pad);
    CHECK(controls.step() == 0 && controls.take(Command::kMenu));
}

void testCommands() {
    Controls controls(kPart, {});
    controls.controller(nullptr);
    controls.event(down(key::kF1));
    CHECK(controls.isHeld(Command::kMenu) && controls.take(Command::kMenu) && !controls.take(Command::kMenu));
    controls.event(up(key::kF1));
    CHECK(!controls.isHeld(Command::kMenu));

    // In the menu the same keys do other things, and what was pressed before it doesn't count.
    controls.event(down('p'));
    controls.setInBox(true);
    CHECK(!controls.take(Command::kPause));
    controls.event(up('p'));
    controls.event(down(key::kDown));
    CHECK(controls.step() == 0 && controls.take(Command::kDown));
    controls.event(up(key::kDown));
    // A key held as the box closes isn't pressed again by its repeats.
    controls.event(down(key::kEscape));
    CHECK(controls.take(Command::kBack));
    controls.setInBox(false);
    controls.event(down(key::kEscape, true));
    CHECK(!controls.take(Command::kMenu));
    controls.event(up(key::kEscape));
    controls.event(down(key::kEscape));
    CHECK(controls.take(Command::kMenu));
}

void testCodeKeys() {
    Controls controls(kPart, {});
    for (const uint32_t key : {uint32_t(key::kLCtrl), uint32_t('a')})
        controls.event(down(key));
    CHECK(!controls.codeKeysHeld());
    controls.event(down('l'));
    CHECK(controls.codeKeysHeld());
    controls.event(up('a'));
    CHECK(!controls.codeKeysHeld() && !controls.takeDigit());
    controls.event(down('7'));
    controls.event(down('7', true));
    controls.event(down(key::kKp0 + 4));
    CHECK(controls.takeDigit() == 7 && controls.takeDigit() == 4 && !controls.takeDigit());
}

void testSpeaker() {
    Speaker speaker(kPart);
    // Till the first tune a beep waits for the one before it.
    CHECK(speaker.play(SoundEffect::kStop, 0) > 0);
    speaker = Speaker(kPart);
    const uint64_t later = 1'000'000'000;
    CHECK(speaker.play(SoundEffect::kFanfare, 0) == 0);
    CHECK(speaker.play(SoundEffect::kStop, later) == later);
    CHECK(speaker.play(SoundEffect::kStep, later) == later);
    // Then only one that finds too many waiting.
    int played = 0;
    while (speaker.play(SoundEffect::kStep, later) == later && played < 100)
        ++played;
    CHECK(played > 30 && played < 40);

    // The game's program, started again by the title's, waits for its beeps once more.
    speaker = Speaker(kPart);
    speaker.startProgram(true);
    const std::vector<Beep> crackle{{100, 1.0f}, {200, 0.0f}, {300, 0.5f}};
    CHECK(speaker.play(crackle, 0) == 0);
    speaker.startProgram(false);
    const uint64_t goesOn = speaker.play(crackle, 0);
    CHECK(goesOn > 2 * 65536 && goesOn < 3 * 65536);

    speaker.setOn(false);
    CHECK(!speaker.isOn() && speaker.play(SoundEffect::kStep, 5) == 5 && speaker.play(crackle, 5) == 5);
}

void testProgramTexts() {
    ProgramTexts texts;
    const std::vector<uint8_t> program = test::makeProgram1();
    CHECK(!texts.read(kPart, program));
    const std::span<const MessageLine> shut = texts.text(ProgramText::kDoorShut);
    CHECK(shut.size() == 3 && texts.text(ProgramText::kUsed).size() == 1);
    if (shut.size() != 3)
        return;
    CHECK(shut[0].text == std::string(29, 'E') && shut[0].x == 82 && shut[0].y == 10 && !shut[0].last);
    CHECK(shut[2].text == std::string(19, 'G') && shut[2].y == 26 && shut[2].last && shut[2].egaColor == 15);

    std::vector<uint8_t> other = program;
    other.back() = 7; // no character
    CHECK(texts.read(kPart, other) && texts.text(ProgramText::kDoorShut).empty());
    CHECK(texts.read(kPart, std::span(program).first(program.size() - 1)));
    other = program;
    other.insert(other.begin() + 60, 0); // all of them a byte further on
    CHECK(texts.read(kPart, other));
    CHECK(texts.read(kPart, {}));
}

void testAnyKey() {
    Controls controls(kPart, {});
    controls.setInBox(true);
    controls.controller(nullptr);
    CHECK(!controls.takeAnyKey());
    controls.event(down(key::kLShift));
    CHECK(!controls.takeAnyKey());
    controls.event(down('q'));
    CHECK(!controls.take(Command::kSelect) && controls.takeAnyKey() && !controls.takeAnyKey());
    controls.event(down('q', true)); // held, and so not pressed again
    CHECK(!controls.takeAnyKey());
    // One that selects counts once.
    controls.event(down(key::kReturn));
    CHECK(controls.takeAnyKey() && !controls.take(Command::kSelect));
    controls.event(up(key::kReturn));
    controls.event(down(key::kReturn));
    CHECK(controls.take(Command::kSelect) && !controls.takeAnyKey());
    controls.event(down('w'));
    controls.forget();
    CHECK(!controls.takeAnyKey());
}

/** Has a key pressed at one time, and let go right after. */
class PressingSystem : public HeadlessSystem {
public:
    PressingSystem(uint32_t key, uint64_t at) : _key(key), _at(at) {}
    bool pollEvent(Event &event) override {
        if (_events == 2 || getMillis() < _at + uint64_t(_events))
            return false;
        event = _events++ == 0 ? down(_key) : up(_key);
        return true;
    }

private:
    uint32_t _key;
    uint64_t _at;
    int _events = 0;
};

// A scene that moves waits a little at a time: a key counts at whatever moment it's pressed.
void testWaits() {
    constexpr int kWaits = 4;
    constexpr uint64_t kPressedWithin = 200; // ms, fewer than the waits take
    Surface screen;
    screen.create(8, 8, PixelFormat::kCLUT8);
    for (const auto &[key, expected] :
         {std::pair(key::kReturn, Console::Answer::kSelect), std::pair(key::kEscape, Console::Answer::kBack)})
        for (uint64_t at = 0; at < kPressedWithin; ++at) {
            PressingSystem system(key, at);
            Console console(system, {}, kPart, screen);
            console.controls().setInBox(true);
            Console::Answer answer = Console::Answer::kNone;
            for (int i = 0; i < kWaits && answer == Console::Answer::kNone; ++i) {
                answer = console.waitOnForKey(1);
                if (answer == Console::Answer::kNone)
                    console.delay(1);
            }
            CHECK(answer == expected);
        }
}

// A screen that holds the game for each picture, as one with vertical sync or a frame cap does.
class SlowSystem : public HeadlessSystem {
public:
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        delayMillis(kFrame - uint32_t(getMillis() % kFrame));
    }

    static constexpr uint32_t kFrame = 33;
};

void testSlowScreen() {
    SlowSystem system;
    const GameTarget target;
    Surface screen;
    screen.create(1, 1, PixelFormat::kCLUT8);
    Console console(system, target, kPart, screen);
    constexpr int kPauses = 200;
    constexpr int kPauseMs = 3;
    for (int i = 0; i < kPauses; ++i)
        console.pause(kPauseMs);
    const uint64_t took = system.getMillis();
    CHECK(took >= kPauses * kPauseMs && took <= kPauses * kPauseMs + 2 * SlowSystem::kFrame);
    CHECK(system.frames() >= 6);

    // Held by something else, as while its window is moved, it doesn't hurry after.
    system.delayMillis(1000);
    const uint64_t start = system.getMillis();
    console.pause(100);
    CHECK(system.getMillis() >= start + 100);
}

void testTyping() {
    Controls controls(kPart, {});
    controls.setInBox(true);
    controls.controller(nullptr);
    controls.event(down(key::kReturn)); // let go once the keyboard types
    controls.setTyping(true);
    controls.event(up(key::kReturn));
    const auto text = [&](const char *typed) {
        Event event;
        event.type = EventType::kTextInput;
        std::ranges::copy(std::string_view(typed), event.text);
        controls.event(event);
    };
    // The keys that select and move only type.
    controls.event(down(' '));
    text(" ");
    controls.event(down('a'));
    text("a");
    text("\xc3\xa9");
    controls.event(down(key::kBackspace));
    controls.event(down(key::kEscape));
    controls.event(down(key::kReturn));
    controls.event(down(key::kReturn, true));
    CHECK(!controls.take(Command::kSelect) && !controls.take(Command::kBack));
    std::string typed;
    while (const std::optional<char> character = controls.takeCharacter())
        typed += *character;
    CHECK(typed == " a\xc3\xa9\b\x1b\r");

    text("b");
    controls.setTyping(false);
    CHECK(!controls.takeCharacter());
    controls.controller(nullptr);
    controls.event(down(key::kReturn));
    CHECK(controls.take(Command::kSelect));
}

} // namespace

static const reluva::test::Suite
    kSuite("paganitzu.unit.play",
           {
               {"steps", [](const std::filesystem::path &) { testSteps(); }},
               {"joystick", [](const std::filesystem::path &) { testJoystick(); }},
               {"commands", [](const std::filesystem::path &) { testCommands(); }},
               {"code keys", [](const std::filesystem::path &) { testCodeKeys(); }},
               {"speaker", [](const std::filesystem::path &) { testSpeaker(); }},
               {"the program's texts", [](const std::filesystem::path &) { testProgramTexts(); }},
               {"any key", [](const std::filesystem::path &) { testAnyKey(); }},
               {"waits", [](const std::filesystem::path &) { testWaits(); }},
               {"a slow screen", [](const std::filesystem::path &) { testSlowScreen(); }},
               {"typing", [](const std::filesystem::path &) { testTyping(); }},
           });
