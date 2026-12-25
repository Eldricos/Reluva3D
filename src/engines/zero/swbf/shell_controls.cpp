// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/events.h"
#include "common/text.h"
#include "engines/zero/swbf/shell_state.h"

#include <algorithm>

namespace reluva::zero::swbf {

namespace {

struct KeyName {
    uint32_t key;
    ControlCode code; // DirectInput's
    const char *name;
};

constexpr KeyName kKeyNames[] = {
    {key::kEscape, 0x01, "Esc"},
    {'1', 0x02, "1"},
    {'2', 0x03, "2"},
    {'3', 0x04, "3"},
    {'4', 0x05, "4"},
    {'5', 0x06, "5"},
    {'6', 0x07, "6"},
    {'7', 0x08, "7"},
    {'8', 0x09, "8"},
    {'9', 0x0a, "9"},
    {'0', 0x0b, "0"},
    {'-', 0x0c, "-"},
    {'=', 0x0d, "="},
    {key::kBackspace, 0x0e, "Backspace"},
    {key::kTab, 0x0f, "Tab"},
    {'q', 0x10, "Q"},
    {'w', 0x11, "W"},
    {'e', 0x12, "E"},
    {'r', 0x13, "R"},
    {'t', 0x14, "T"},
    {'y', 0x15, "Y"},
    {'u', 0x16, "U"},
    {'i', 0x17, "I"},
    {'o', 0x18, "O"},
    {'p', 0x19, "P"},
    {'[', 0x1a, "["},
    {']', 0x1b, "]"},
    {key::kReturn, 0x1c, "Enter"},
    {key::kLCtrl, 0x1d, "Ctrl"},
    {'a', 0x1e, "A"},
    {'s', 0x1f, "S"},
    {'d', 0x20, "D"},
    {'f', 0x21, "F"},
    {'g', 0x22, "G"},
    {'h', 0x23, "H"},
    {'j', 0x24, "J"},
    {'k', 0x25, "K"},
    {'l', 0x26, "L"},
    {';', 0x27, ";"},
    {'\'', 0x28, "'"},
    {'`', 0x29, "`"},
    {key::kLShift, 0x2a, "Shift"},
    {'\\', 0x2b, "\\"},
    {'z', 0x2c, "Z"},
    {'x', 0x2d, "X"},
    {'c', 0x2e, "C"},
    {'v', 0x2f, "V"},
    {'b', 0x30, "B"},
    {'n', 0x31, "N"},
    {'m', 0x32, "M"},
    {',', 0x33, ","},
    {'.', 0x34, "."},
    {'/', 0x35, "/"},
    {key::kRShift, 0x36, "Right Shift"},
    {key::kKpMultiply, 0x37, "Num *"},
    {key::kLAlt, 0x38, "Alt"},
    {key::kSpace, 0x39, "Space"},
    {key::kF1, 0x3b, "F1"},
    {key::kF1 + 1, 0x3c, "F2"},
    {key::kF1 + 2, 0x3d, "F3"},
    {key::kF1 + 3, 0x3e, "F4"},
    {key::kF1 + 4, 0x3f, "F5"},
    {key::kF1 + 5, 0x40, "F6"},
    {key::kF1 + 6, 0x41, "F7"},
    {key::kF1 + 7, 0x42, "F8"},
    {key::kF1 + 8, 0x43, "F9"},
    {key::kF1 + 9, 0x44, "F10"},
    {key::kKp0 + 7, 0x47, "Num 7"},
    {key::kKp0 + 8, 0x48, "Num 8"},
    {key::kKp0 + 9, 0x49, "Num 9"},
    {key::kKpMinus, 0x4a, "Num -"},
    {key::kKp0 + 4, 0x4b, "Num 4"},
    {key::kKp0 + 5, 0x4c, "Num 5"},
    {key::kKp0 + 6, 0x4d, "Num 6"},
    {key::kKpPlus, 0x4e, "Num +"},
    {key::kKp0 + 1, 0x4f, "Num 1"},
    {key::kKp0 + 2, 0x50, "Num 2"},
    {key::kKp0 + 3, 0x51, "Num 3"},
    {key::kKp0, 0x52, "Num 0"},
    {key::kKpPeriod, 0x53, "Num Del"},
    {key::kF1 + 10, 0x57, "F11"},
    {key::kF1 + 11, 0x58, "F12"},
    {key::kKpEnter, 0x9c, "Num Enter"},
    {key::kRCtrl, 0x9d, "Right Ctrl"},
    {key::kKpDivide, 0xb5, "Num /"},
    {key::kRAlt, 0xb8, "Right Alt"},
    {key::kHome, 0xc7, "Home"},
    {key::kUp, 0xc8, "Up"},
    {key::kPageUp, 0xc9, "Page Up"},
    {key::kLeft, 0xcb, "Left"},
    {key::kRight, 0xcd, "Right"},
    {key::kEnd, 0xcf, "End"},
    {key::kDown, 0xd0, "Down"},
    {key::kPageDown, 0xd1, "Page Down"},
    {key::kInsert, 0xd2, "Insert"},
    {key::kDelete, 0xd3, "Delete"},
};

constexpr ControlCode kEscapeCode = 0x01;

// What each action is called: on foot, and in anything else where that differs (0x424d60).
constexpr const char *kActionNames[kControlActions][2] = {
    {"primaryfire", nullptr},
    {"secondaryfire", nullptr},
    {"jump", "General.Land_Takeoff"},
    {"crouch", nullptr},
    {"zoom", nullptr},
    {"view", nullptr},
    {"reload", nullptr},
    {"General.enter", "General.exit"},
    {"squadleft", nullptr},
    {"squadright", nullptr},
    {"squadup", nullptr},
    {"squaddown", nullptr},
    {"primarynext", nullptr},
    {"primaryprev", nullptr},
    {"secondarynext", nullptr},
    {"secondaryprev", nullptr},
    {"prone", nullptr},
    {"playerlist", nullptr},
    {"chat", nullptr},
    {"teamchat", nullptr},
    {"commchat0", nullptr},
    {"commchat1", nullptr},
    {"commchat2", nullptr},
    {"commchat3", nullptr},
    {"commchat4", nullptr},
    {"commchat5", nullptr},
    {"commchat6", nullptr},
    {"commchat7", nullptr},
    {"map", nullptr},
    {"takescreenshot", nullptr},
    {"lraxis", "StrafeAxis"},
    {"udaxis", "ThrottleAxis"},
    {"looklraxis", "TurnAxis"},
    {"lookudaxis", "PitchAxis"},
    {nullptr, nullptr},
    {"moveright", "StrafeRight"},
    {"moveleft", "StrafeLeft"},
    {"moveforward", "ThrottleInc"},
    {"moveback", "ThrottleDec"},
    {"lookright", "TurnRight"},
    {"lookleft", "TurnLeft"},
    {"lookup", "PitchUp"},
    {"lookdown", "PitchDwn"},
};

// The joysticks' and mice's parts, after "ifs.controls." (0x6d55b8).
std::string partName(int number) {
    if (number < 32)
        return "btn" + std::to_string(number);
    if (number < 48) {
        constexpr const char *kWays[] = {"up", "right", "down", "left"};
        return "pov" + std::to_string((number - 32) / 4) + kWays[number % 4];
    }
    if (number < 64) {
        constexpr const char *kAxes[] = {"joyaxisx",  "joyaxisy",  "joyaxisz",   "joyaxisrx",
                                         "joyaxisry", "joyaxisrz", "joyslider0", "joyslider1"};
        return std::string(kAxes[(number - 48) / 2]) + (number % 2 ? "-" : "+");
    }
    if (number < kMouseButtonControl)
        return number == 64 ? "mousex" : "mousey";
    if (number < kMouseWheelControl)
        return "mbtn" + std::to_string(number - kMouseButtonControl);
    return number == kMouseWheelControl ? "mwheelup" : "mwheeldn";
}

std::u16string nameOf(const ShellState &state, ControlCode code) {
    if (code >= kFirstDeviceControl)
        return state.localize("ifs.controls." + partName((code >> 8) - 1));
    const auto *const it =
        std::find_if(std::begin(kKeyNames), std::end(kKeyNames), [code](const KeyName &k) { return k.code == code; });
    return it == std::end(kKeyNames) ? std::u16string() : toUtf16(it->name);
}

// The actions the screen lists: in a vehicle there's no crouching nor lying down.
bool isListed(int mode, int action) {
    constexpr int kCrouch = 3;
    constexpr int kProne = 16;
    return kActionNames[action][0] && (mode == 0 || (action != kCrouch && action != kProne));
}

// Gives an action a key, taking it from any other: in an empty place, or
// each of its two in turn (0x424a00).
void setKey(ShellState &state, int mode, int action, ControlCode code) {
    auto &keys = state.player().keys[size_t(mode)];
    auto &own = keys[size_t(action)];
    if (own[0] == code || own[1] == code)
        return;
    for (auto &other : keys)
        for (ControlCode &key : other)
            if (key == code)
                key = kNoControl;
    size_t slot = own[0] == kNoControl ? 0 : 1;
    if (own[0] != kNoControl && own[1] != kNoControl) {
        bool &second = state.lastSlot[{mode, action}];
        slot = second ? 1 : 0;
        second = !second;
    }
    own[slot] = code;
    state.player().changed = true;
}

} // namespace

ControlCode controlOfKey(uint32_t key) {
    const auto *const it =
        std::find_if(std::begin(kKeyNames), std::end(kKeyNames), [key](const KeyName &k) { return k.key == key; });
    return it == std::end(kKeyNames) ? kNoControl : it->code;
}

ControlCode controlOfButton(MouseButton button) {
    const int number = button == MouseButton::kLeft ? 0 : button == MouseButton::kRight ? 1 : 2;
    return ControlCode((kMouseButtonControl + number + 1) << 8);
}

ControlCode controlOfWheel(bool up) {
    return ControlCode((kMouseWheelControl + (up ? 0 : 1) + 1) << 8);
}

void addControlFunctions(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_GetControlMode", [&state](const ScriptArgs &) -> ScriptResults { return {state.controlMode}; });
    host.add("ScriptCB_SetControlMode", [&state](const ScriptArgs &args) -> ScriptResults {
        state.controlMode = std::clamp(int(args.number(0)), 0, kControlModes - 1);
        return {};
    });
    host.add("ScriptCB_GetKeyBoardCmds", [&host, &state](const ScriptArgs &) -> ScriptResults {
        ScriptValue list = ScriptValue::table();
        for (int action = 0; action < kControlActions; ++action) {
            if (!isListed(state.controlMode, action))
                continue;
            const char *name = kActionNames[action][state.controlMode > 0 ? 1 : 0];
            ScriptValue row = ScriptValue::table();
            row.fields["actionStr"] =
                state.localize(std::string("ifs.controls.") + (name ? name : kActionNames[action][0])) + u": ";
            std::u16string keys;
            for (const ControlCode code : state.player().keys[size_t(state.controlMode)][size_t(action)])
                if (code != kNoControl)
                    keys += (keys.empty() ? u"" : u", ") + nameOf(state, code);
            row.fields["keyStr"] = keys;
            list.items.push_back(row);
        }
        host.setGlobal("ifs_opt_pckeyboard_listbox_contents", list);
        return {};
    });
    host.add("ScriptCB_SetBinding", [&state](const ScriptArgs &args) -> ScriptResults {
        if (state.pressed.empty())
            return {};
        int left = int(args.number(0));
        for (int action = 0; action < kControlActions; ++action) {
            if (!isListed(state.controlMode, action) || --left > 0)
                continue;
            // Esc leaves it as it was.
            if (state.pressed.front() != kEscapeCode)
                setKey(state, state.controlMode, action, state.pressed.front());
            break;
        }
        return {1};
    });
    host.add("ScriptCB_ResetControl", [&state](const ScriptArgs &) -> ScriptResults {
        state.player().resetControls(state.controlMode);
        return {};
    });
    host.add("ScriptCB_ResetControlsToDefault", [&state](const ScriptArgs &) -> ScriptResults {
        state.player().resetControls(state.controlMode);
        return {};
    });
    host.add("ScriptCB_GetYAxisFlip", [&state](const ScriptArgs &) -> ScriptResults {
        return {state.player().flipped[size_t(state.controlMode)] ? 1 : 0};
    });
    host.add("ScriptCB_SetYAxisFlip", [&state](const ScriptArgs &args) -> ScriptResults {
        state.player().flipped[size_t(state.controlMode)] = args.number(0) != 0;
        state.player().changed = true;
        return {};
    });
    // Each speed with the least and most it can be.
    host.add("ScriptCB_GetMouseSensitivity", [&state](const ScriptArgs &) -> ScriptResults {
        return {state.player().mouseSpeed[size_t(state.controlMode)], 0.5f, 10};
    });
    host.add("ScriptCB_SetMouseSensitivity", [&state](const ScriptArgs &args) -> ScriptResults {
        state.player().mouseSpeed[size_t(state.controlMode)] = args.number(0);
        state.player().changed = true;
        return {};
    });
    host.add("ScriptCB_GetJoySensitivity", [&state](const ScriptArgs &) -> ScriptResults {
        return {state.player().stickSpeed[size_t(state.controlMode)], 0.5f, 10};
    });
    host.add("ScriptCB_GetControlScale", [&state](const ScriptArgs &) -> ScriptResults {
        return {state.player().stickSpeed[size_t(state.controlMode)]};
    });
    host.add("ScriptCB_SetControlScale", [&state](const ScriptArgs &args) -> ScriptResults {
        state.player().stickSpeed[size_t(state.controlMode)] = int(args.number(0));
        state.player().changed = true;
        return {};
    });
    host.add("ScriptCB_SetMouseMark", [&state](const ScriptArgs &) -> ScriptResults {
        state.mouseMark = state.pointer;
        return {};
    });
    host.add("ScriptCB_ResetMouseMark", [&state](const ScriptArgs &) -> ScriptResults {
        state.mouseMark = {-1, -1};
        return {};
    });
    host.add("ScriptCB_CheckMouseMark",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.mouseMark != state.pointer}; });
    host.add("ScriptCB_EnableCursor", [&state](const ScriptArgs &args) -> ScriptResults {
        state.cursor = args.number(0) != 0;
        return {};
    });
    addAnswer(host, "ScriptCB_GetNumControllers", 1);
    // A console's controllers' own.
    for (const char *name : {"ScriptCB_GetFunctionIdForAnalogId", "ScriptCB_GetFunctionIdForButtonId",
                             "ScriptCB_SetFunctionIdForAnalogId", "ScriptCB_SetFunctionIdForButtonId"})
        addAnswer(host, name, 0);
    host.add("ScriptCB_ReadLeftstick", [](const ScriptArgs &) -> ScriptResults { return {0, 0}; });
}

} // namespace reluva::zero::swbf
