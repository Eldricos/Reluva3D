// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/ui/controls.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace reluva::familyfeud {

namespace {

struct Control {
    const char *id;
    const char *label;
    const char *context;
    std::vector<std::string> bindings;
    Key key;
    Asked asked;
    bool repeats = false; // while it's held
};

const std::vector<Control> &controls() {
    static const std::vector<Control> kControls = {
        {"sound", "Sound On or Off", "any_time", {"key:F1"}, kSoundKey, Asked::kAnything},
        {"ring", "Ring In, Against the Computer", "face_off", {"key:Space"}, ' ', Asked::kRing},
        {"ring_1", "Family 1 Rings In", "face_off", {"key:A"}, 'A', Asked::kRing},
        {"ring_2", "Family 2 Rings In", "face_off", {"key:L"}, 'L', Asked::kRing},
        {"choose_1", "1: One Family, or Play", "choices", {"key:1", "key:Keypad1"}, '1', Asked::kChoice},
        {"choose_2", "2: Two Families, or Pass", "choices", {"key:2", "key:Keypad2"}, '2', Asked::kChoice},
        {"yes", "Yes", "choices", {"key:Y"}, 'Y', Asked::kChoice},
        {"no", "No", "choices", {"key:N"}, 'N', Asked::kChoice},
        {"up", "Up the List", "champions", {"key:UpArrow"}, kUpKey, Asked::kChampion, true},
        {"down", "Down the List", "champions", {"key:DownArrow"}, kDownKey, Asked::kChampion, true},
        {"select", "Pick a Champion", "champions", {"key:Enter", "key:KeypadEnter"}, kReturnKey, Asked::kChampion},
        {"none", "Pick None", "champions", {"key:Escape"}, kEscapeKey, Asked::kChampion},
        {"enter", "Finish the Line", "typing", {"key:Enter", "key:KeypadEnter"}, kReturnKey, Asked::kLine},
        {"erase", "Take Back a Letter", "typing", {"key:Backspace"}, kBackspaceKey, Asked::kLine, true},
    };
    return kControls;
}

bool hasLetter(uint32_t key) {
    return key >= ' ' && key < key::kDelete;
}

bool isModifier(uint32_t key) {
    return key >= key::kLShift && key <= key::kRAlt;
}

} // namespace

std::vector<input::Action> playActions() {
    std::vector<input::Action> actions;
    for (const Control &control : controls())
        actions.push_back({control.id, control.label, control.context, control.bindings});
    return actions;
}

Controls::Controls(const std::map<std::string, std::string> &settings) : _held(controls().size()) {
    const std::vector<input::Action> actions = playActions();
    for (const input::Action &action : actions) {
        if (std::ranges::any_of(_contexts, [&](const Context &c) { return c.name == action.context; }))
            continue;
        Context &added = _contexts.emplace_back();
        added.name = action.context;
        added.resolver.configure(actions, settings);
        added.resolver.setContext(added.name);
    }
}

void Controls::event(const Event &event) {
    if (event.type == EventType::kTextInput) {
        for (const char *c = event.text; *c && _typing; ++c)
            if (hasLetter(uint8_t(*c)))
                add({*c, std::exchange(_typedActions, {})});
        return;
    }
    for (Context &context : _contexts)
        context.resolver.event(event);
    const bool pressed = event.type == EventType::kKeyDown;
    Press press;
    press.actions = newlyHeld(pressed && event.repeat);
    if (pressed && hasLetter(event.key)) {
        if (_typing) {
            _typedActions = std::move(press.actions);
            return;
        }
        press.letter = Key(event.key);
    }
    if ((pressed && !event.repeat && !isModifier(event.key)) || !press.actions.empty())
        add(std::move(press));
}

void Controls::controllers(const std::array<const GamepadState *, 2> &pads) {
    for (Context &context : _contexts)
        for (int player = 0; player < 2; ++player)
            context.resolver.controller(player, pads[size_t(player)]);
    Press press;
    press.actions = newlyHeld(false);
    if (!press.actions.empty())
        add(std::move(press));
    for (Context &context : _contexts)
        context.resolver.beginFrame();
}

std::vector<size_t> Controls::newlyHeld(bool repeated) {
    std::vector<size_t> pressed;
    for (size_t i = 0; i < controls().size(); ++i) {
        const Control &control = controls()[i];
        const auto context =
            std::ranges::find_if(_contexts, [&](const Context &c) { return c.name == control.context; });
        const bool held = context->resolver.value(control.id) != 0;
        if (held && (!_held[i] || (repeated && control.repeats)))
            pressed.push_back(i);
        _held[i] = held;
    }
    return pressed;
}

void Controls::add(Press press) {
    constexpr size_t kRoom = 15; // in the PC's own keyboard buffer
    if (_presses.size() < kRoom)
        _presses.push_back(std::move(press));
}

std::optional<Key> Controls::take(Asked asked) {
    if (_presses.empty())
        return std::nullopt;
    const Press press = std::move(_presses.front());
    _presses.pop_front();
    if (asked == Asked::kLine && press.letter != kOtherKey)
        return press.letter;
    for (const size_t action : press.actions) {
        const Control &control = controls()[action];
        if (control.asked == asked || control.asked == Asked::kAnything)
            return control.key;
    }
    return kOtherKey;
}

} // namespace reluva::familyfeud
