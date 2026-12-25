// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The keys that episodes 1 to 3 know, and what the launcher has for them.

#include "engines/keen/vorticons/console.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace reluva::keen::vorticons {

namespace {

constexpr const char *kContext = "game";

struct KeyAction {
    const char *id;
    uint8_t scanCode;
};

constexpr std::array<KeyAction, 7> kKeyActions = {{{"status", scan::kSpace},
                                                   {"confirm", scan::kEnter},
                                                   {"menu", scan::kEscape},
                                                   {"help", scan::kF1},
                                                   {"sound", scan::kF2},
                                                   {"keyboard", scan::kF3},
                                                   {"save", scan::kF5}}};

// The characters of a US keyboard's rows, each from its first key's scan code.
struct Row {
    uint8_t first;
    std::string_view characters;
};
constexpr std::array<Row, 5> kRows = {{{0x02, "1234567890-=\b\t"},
                                       {0x10, "qwertyuiop[]\r"},
                                       {0x1e, "asdfghjkl;'`"},
                                       {0x2b, "\\zxcvbnm,./"},
                                       {0x39, " "}}};

struct Place {
    uint32_t key;
    uint8_t scanCode;
};
constexpr std::array<Place, 35> kPlaces = {
    {{key::kEscape, scan::kEscape}, {key::kLCtrl, scan::kCtrl},    {key::kRCtrl, scan::kCtrl},
     {key::kLAlt, scan::kAlt},      {key::kRAlt, scan::kAlt},      {key::kLShift, scan::kLeftShift},
     {key::kRShift, 0x36},          {key::kUp, scan::kUp},         {key::kDown, scan::kDown},
     {key::kLeft, scan::kLeft},     {key::kRight, scan::kRight},   {key::kHome, scan::kHome},
     {key::kEnd, scan::kEnd},       {key::kPageUp, scan::kPageUp}, {key::kPageDown, scan::kPageDown},
     {key::kInsert, 0x52},          {key::kDelete, 0x53},          {key::kKp0, 0x52},
     {key::kKp0 + 1, scan::kEnd},   {key::kKp0 + 2, scan::kDown},  {key::kKp0 + 3, scan::kPageDown},
     {key::kKp0 + 4, scan::kLeft},  {key::kKp0 + 5, 0x4c},         {key::kKp0 + 6, scan::kRight},
     {key::kKp0 + 7, scan::kHome},  {key::kKp0 + 8, scan::kUp},    {key::kKp0 + 9, scan::kPageUp},
     {key::kKpPeriod, 0x53},        {key::kKpEnter, scan::kEnter}, {key::kKpPlus, 0x4e},
     {key::kKpMinus, 0x4a},         {key::kKpMultiply, 0x37},      {key::kKpDivide, 0x35},
     {key::kF1 + 10, 0x57},         {key::kF1 + 11, 0x58}}};

} // namespace

std::vector<input::Action> controlActions() {
    return {
        {"up", "Up", kContext, {"key:UpArrow", "key:Keypad8", "pad:GamepadDpadUp", "axis:1-"}, false},
        {"down", "Down", kContext, {"key:DownArrow", "key:Keypad2", "pad:GamepadDpadDown", "axis:1+"}, false},
        {"left", "Left", kContext, {"key:LeftArrow", "key:Keypad4", "pad:GamepadDpadLeft", "axis:0-"}, false},
        {"right", "Right", kContext, {"key:RightArrow", "key:Keypad6", "pad:GamepadDpadRight", "axis:0+"}, false},
        {"up_left", "Up and Left", kContext, {"key:Home", "key:Keypad7"}, false},
        {"up_right", "Up and Right", kContext, {"key:PageUp", "key:Keypad9"}, false},
        {"down_left", "Down and Left", kContext, {"key:End", "key:Keypad1"}, false},
        {"down_right", "Down and Right", kContext, {"key:PageDown", "key:Keypad3"}, false},
        {"jump", "Jump", kContext, {"key:LeftCtrl", "key:RightCtrl", "pad:GamepadFaceDown"}, false},
        {"pogo", "Pogo Stick / Use Switch", kContext, {"key:LeftAlt", "key:RightAlt", "pad:GamepadFaceLeft"}, false},
        // The game has no key for it: it's both of the above at once.
        {"shoot", "Shoot (Jump and Pogo Together)", kContext, {"pad:GamepadFaceRight"}, false},
        {"status", "Status", kContext, {"key:Space", "pad:GamepadFaceUp"}, false},
        {"confirm", "Enter", kContext, {"key:Enter", "key:KeypadEnter", "pad:GamepadStart"}, false},
        {"menu", "Quit", kContext, {"key:Escape", "pad:GamepadBack"}, false},
        {"help", "Help", kContext, {"key:F1"}, false},
        {"sound", "Sound On or Off", kContext, {"key:F2"}, false},
        {"keyboard", "Keyboard", kContext, {"key:F3"}, false},
        {"save", "Save (On the Map)", kContext, {"key:F5"}, false},
    };
}

uint8_t actionKey(const std::string &action) {
    const auto it = std::ranges::find_if(kKeyActions, [&](const KeyAction &a) { return action == a.id; });
    return it == kKeyActions.end() ? uint8_t(0) : it->scanCode;
}

uint8_t scanCode(uint32_t key) {
    if (key >= key::kF1 && key < key::kF1 + 10)
        return uint8_t(scan::kF1 + (key - key::kF1));
    if (const auto it = std::ranges::find(kPlaces, key, &Place::key); it != kPlaces.end())
        return it->scanCode;
    for (const Row &row : kRows)
        if (const size_t at = key < 128 ? row.characters.find(char(key)) : std::string_view::npos;
            at != std::string_view::npos)
            return uint8_t(row.first + at);
    return 0;
}

char keyCharacter(uint8_t code) {
    switch (code) {
    case scan::kEscape:
        return key::kEscape;
    case 0x37:
        return '*';
    case 0x4a:
        return '-';
    case 0x4e:
        return '+';
    default:
        break;
    }
    for (const Row &row : kRows)
        if (code >= row.first && code < row.first + row.characters.size())
            return row.characters[size_t(code - row.first)];
    return code >= scan::kHome && code <= 0x53 ? '\1' : '\0';
}

} // namespace reluva::keen::vorticons
