// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/controls.h"

#include "engines/wof/game/keys.h"

#include <algorithm>
#include <set>
#include <utility>

namespace reluva::wof {

namespace {

// A control, and the game's own keys for it: any of them is itself, and what else it's bound to is the first.
struct Control {
    const char *context;
    const char *id;
    const char *label;
    std::vector<std::string> defaults;
    std::vector<uint32_t> keys;
};

constexpr const char *kGeneral = "general";
constexpr const char *kPlayers = "players";
constexpr const char *kChampions = "champions";
constexpr const char *kLists = "lists";
constexpr const char *kTurn = "turn";
constexpr const char *kFreeSpinWon = "free_spin";
constexpr const char *kTyping = "typing";
constexpr const char *kGameOver = "game_over";

// What the game gets for a key that isn't one of its own: it does nothing with this one but go on, where any key does.
constexpr uint32_t kAnyKey = key::kEscape;

const std::vector<Control> &controls() {
    static const std::vector<Control> kControls = {
        {kTurn, "spin", "Spin", {"key:F1"}, {kF1}},
        {kTurn, "buy_vowel", "Buy a Vowel", {"key:F3"}, {kF3}},
        {kTurn, "solve", "Solve", {"key:F5"}, {kF5}},

        {kFreeSpinWon, "use_free_spin", "Use a Free Spin", {"key:Y"}, {'y'}},
        {kFreeSpinWon, "keep_free_spin", "Keep the Free Spin", {"key:N"}, {'n'}},

        {kTyping, "finish", "Finish", {"key:Enter", "key:KeypadEnter"}, {key::kReturn, key::kKpEnter}},
        {kTyping,
         "take_back",
         "Take Back a Letter",
         {"key:Backspace", "key:LeftArrow", "key:Delete"},
         {key::kBackspace, key::kLeft, key::kDelete}},

        {kLists, "up", "Up", {"key:UpArrow"}, {key::kUp}},
        {kLists, "down", "Down", {"key:DownArrow"}, {key::kDown}},
        {kLists, "choose", "Choose", {"key:Enter", "key:KeypadEnter"}, {key::kReturn, key::kKpEnter}},
        {kLists, "not_listed", "Not on the List", {"key:F1"}, {kF1}},

        {kPlayers, "one_player", "One Player", {"key:F1"}, {kF1}},
        {kPlayers, "two_players", "Two Players", {"key:F3"}, {kF3}},
        {kPlayers, "three_players", "Three Players", {"key:F5"}, {kF5}},

        {kChampions, "returning", "Returning Champion", {"key:F1"}, {kF1}},
        {kChampions, "new_player", "New Player", {"key:F3"}, {kF3}},

        {kGameOver, "play_again", "Play Again", {"key:A"}, {'a'}},
        {kGameOver, "show_champions", "Show the Champions", {"key:Space"}, {key::kSpace}},
        {kGameOver, "exit", "Exit", {"key:E"}, {'e'}},

        {kGeneral, "continue", "Continue", {"key:Space"}, {key::kSpace}},
        {kGeneral, "leave", "Leave (Twice)", {"key:End"}, {key::kEnd}},
    };
    return kControls;
}

// The controls a question has; none where only letters are asked for.
const char *contextOf(Question asked) {
    switch (asked) {
    case Question::kNone:
    case Question::kTitle:
    case Question::kStart:
    case Question::kAfterRounds:
    case Question::kLeave:
        return kGeneral;
    case Question::kPeople:
        return kPlayers;
    case Question::kReturning:
        return kChampions;
    case Question::kChampion:
    case Question::kPrize:
        return kLists;
    case Question::kMove:
        return kTurn;
    case Question::kFreeSpin:
        return kFreeSpinWon;
    case Question::kName:
    case Question::kAnswer:
    case Question::kBonusConsonants:
    case Question::kBonusVowel:
        return kTyping;
    case Question::kAgain:
        return kGameOver;
    case Question::kConsonant:
    case Question::kVowel:
        break;
    }
    return "";
}

bool isFunctionKey(uint32_t key) {
    return key >= key::kF1 && key < key::kKp0;
}

// One that DOS says nothing of: Shift and the like by themselves, and those a PC of 1987 didn't have.
bool isUnseen(uint32_t key) {
    constexpr uint32_t kF11 = key::kF1 + 10;
    return key == key::kUnknown || key == kF11 || key == kF11 + 1 || (key >= key::kLShift && key <= key::kRAlt);
}

} // namespace

const std::vector<input::Action> &actions() {
    static const std::vector<input::Action> kActions = [] {
        std::vector<input::Action> out;
        for (const Control &control : controls()) {
            input::Action action;
            action.id = control.id;
            action.label = control.label;
            action.context = control.context;
            action.defaultBindings = control.defaults;
            action.exclusive = true;
            out.push_back(std::move(action));
        }
        return out;
    }();
    return kActions;
}

Controls::Controls(const std::map<std::string, std::string> &settings) {
    _event.configure(actions(), settings);
    _held.configure(actions(), settings);
}

std::optional<uint32_t> Controls::event(const Event &event, Question asked) {
    _context = contextOf(asked);
    _event.setContext(_context);
    switch (event.type) {
    case EventType::kKeyDown:
    case EventType::kMouseDown:
    case EventType::kMouseWheel:
        return keyFor(event);
    case EventType::kKeyUp:
    case EventType::kMouseUp:
        return {};
    case EventType::kFocusLost:
        _edges.clear();
        [[fallthrough]];
    default:
        // Else a controller's, or the mouse's movement.
        _held.event(event);
        return {};
    }
}

std::optional<uint32_t> Controls::keyFor(const Event &event) {
    const bool isKey = event.type == EventType::kKeyDown;
    const auto bound = [&](const Event &pressed) -> std::optional<uint32_t> {
        _event.clear();
        _event.event(pressed);
        for (const Control &control : controls())
            if (_event.value(control.id) != 0) {
                const bool own = isKey && std::ranges::count(control.keys, event.key);
                return own ? event.key : control.keys[0];
            }
        return {};
    };
    if (const auto key = bound(event))
        return key;
    if (!isKey || isUnseen(event.key))
        return {};
    // To DOS a function key with Shift is another key, and so is any with Ctrl or Alt; the rest are the same with Shift.
    if ((event.mods & (keymod::kCtrl | keymod::kAlt)) || ((event.mods & keymod::kShift) && isFunctionKey(event.key)))
        return kAnyKey;
    if (event.mods) {
        Event plain = event;
        plain.mods = 0;
        if (const auto key = bound(plain))
            return key;
    }
    // One of the game's that the player has taken from its control.
    const bool taken = std::ranges::any_of(controls(), [&](const Control &control) {
        return control.context == _context && std::ranges::count(control.keys, event.key);
    });
    return taken ? kAnyKey : event.key;
}

std::optional<uint32_t> Controls::look(const std::array<const GamepadState *, 2> &pads, Question asked) {
    const std::string context = contextOf(asked);
    if (context != _heldContext) {
        // What's still held from the question before isn't an answer to this one.
        _heldContext = context;
        _held.setContext(context);
        _edges.clear();
    }
    for (size_t player = 0; player < pads.size(); ++player)
        _held.controller(int(player), pads[player]);
    const std::set<std::string> pressed = _edges.observe(_held, actions());
    _edges.rearmIfNeutral();
    _held.beginFrame();
    for (const Control &control : controls())
        if (pressed.contains(control.id))
            return control.keys[0];
    return {};
}

} // namespace reluva::wof
