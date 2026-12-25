// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The player's keys, as bound, turned into the game's own
// (docs/engines/familyfeud/systems/screens.md).

#include "engines/familyfeud/ui/controls.h"
#include "tests/support/test.h"

#include <cstring>
#include <set>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

Event keyEvent(EventType type, uint32_t key, bool repeat = false) {
    Event event;
    event.type = type;
    event.key = key;
    event.repeat = repeat;
    return event;
}

void press(Controls &controls, uint32_t key) {
    controls.event(keyEvent(EventType::kKeyDown, key));
    controls.event(keyEvent(EventType::kKeyUp, key));
}

/** A key pressed that types something, as the system tells of it. */
void type(Controls &controls, uint32_t key, const char *text) {
    controls.event(keyEvent(EventType::kKeyDown, key));
    Event event;
    event.type = EventType::kTextInput;
    std::strncpy(event.text, text, sizeof(event.text) - 1);
    controls.event(event);
    controls.event(keyEvent(EventType::kKeyUp, key));
}

void testActions(const std::filesystem::path & /*tmp*/) {
    std::set<std::string> ids;
    for (const input::Action &action : playActions()) {
        CHECK(ids.insert(action.id).second && !action.label.empty());
        CHECK(input::validBindingList(action.defaultBindings));
    }
    CHECK(ids.size() == playActions().size());
}

void testChoices(const std::filesystem::path & /*tmp*/) {
    Controls controls({});
    CHECK(!controls.take(Asked::kChoice));
    press(controls, 'y');
    press(controls, key::kLShift); // by itself it's no key
    press(controls, '1');
    press(controls, 'q');
    press(controls, key::kUp);
    press(controls, key::kUp);
    CHECK(controls.take(Asked::kChoice) == 'Y' && controls.take(Asked::kChoice) == '1');
    CHECK(controls.take(Asked::kChoice) == kOtherKey);
    // What one is depends on what's asked.
    CHECK(controls.take(Asked::kChampion) == kUpKey && controls.take(Asked::kRing) == kOtherKey);
    press(controls, key::kF1);
    press(controls, key::kF1);
    CHECK(controls.take(Asked::kAnything) == kSoundKey && controls.take(Asked::kLine) == kSoundKey);
    CHECK(!controls.take(Asked::kAnything));

    // As many wait as the PC keeps.
    for (int i = 0; i < 40; ++i)
        press(controls, ' ');
    int kept = 0;
    while (controls.take(Asked::kRing) == ' ')
        ++kept;
    CHECK(kept == 15);
}

void testBound(const std::filesystem::path & /*tmp*/) {
    Controls controls({{"binding.face_off.ring", "key:Q;pad:GamepadFaceDown"}, {"binding.any_time.sound", "key:M"}});
    press(controls, 'q');
    press(controls, ' ');
    press(controls, 'm');
    press(controls, key::kF1);
    CHECK(controls.take(Asked::kRing) == ' ' && controls.take(Asked::kRing) == kOtherKey);
    CHECK(controls.take(Asked::kRing) == kSoundKey && controls.take(Asked::kRing) == kOtherKey);

    // A controller's button counts once, however long it's held.
    GamepadState pad;
    controls.controllers({&pad, nullptr});
    pad.buttons = 1u << kPadSouth;
    controls.controllers({&pad, nullptr});
    controls.controllers({&pad, nullptr});
    CHECK(controls.take(Asked::kRing) == ' ' && !controls.take(Asked::kRing));
}

void testTyping(const std::filesystem::path & /*tmp*/) {
    Controls controls({{"binding.any_time.sound", "key:M;key:F1"}});
    controls.setTyping(true);
    type(controls, 'm', "M");
    type(controls, '\'', "\"");
    type(controls, 'e', "\xc3\xa9"); // a letter the game doesn't have
    press(controls, key::kBackspace);
    press(controls, key::kF1);
    press(controls, key::kUp);
    press(controls, key::kKpEnter);
    for (const Key key : {Key('M'), Key('"'), kBackspaceKey, kSoundKey, kOtherKey, kReturnKey})
        CHECK(controls.take(Asked::kLine) == key);
    CHECK(!controls.take(Asked::kLine));

    // Held keys repeat: letters by themselves, and taking back here.
    controls.event(keyEvent(EventType::kKeyDown, key::kBackspace));
    controls.event(keyEvent(EventType::kKeyDown, key::kBackspace, true));
    controls.event(keyEvent(EventType::kKeyUp, key::kBackspace));
    controls.event(keyEvent(EventType::kKeyDown, key::kReturn));
    controls.event(keyEvent(EventType::kKeyDown, key::kReturn, true));
    controls.event(keyEvent(EventType::kKeyUp, key::kReturn));
    for (const Key key : {kBackspaceKey, kBackspaceKey, kReturnKey})
        CHECK(controls.take(Asked::kLine) == key);
    CHECK(!controls.take(Asked::kLine));

    // A letter typed too soon is still the key it's on.
    type(controls, 'l', "l");
    CHECK(controls.take(Asked::kRing) == 'L');
    controls.setTyping(false);
    type(controls, 'l', "l");
    CHECK(controls.take(Asked::kLine) == 'l' && !controls.take(Asked::kLine));
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.controls", {{"actions", testActions},
                                                             {"choices", testChoices},
                                                             {"bound by the player", testBound},
                                                             {"typing", testTyping}});
