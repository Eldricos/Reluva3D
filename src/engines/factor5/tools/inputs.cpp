// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/tools/inputs.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace reluva::factor5 {

const char *const kInputsHelp =
    "-keys: \"<seconds>:<what>,...\", a <what> being:\n"
    "  a letter, a digit, f1 to f12, esc, enter, space, tab, backspace, ctrl, shift, up, down, left or right,\n"
    "  with /<seconds> after it to be held for;\n"
    "  click<x>x<y>, the mouse's left button; move<x>x<y>; or by<x>x<y>, the mouse moved that far from where it is;\n"
    "  stick-x<value> or stick-y<value>, the controller's left stick from -1 to 1; triggers<value>,\n"
    "  its left one from -1, its right one to 1; or pad-a, pad-b, pad-x or pad-y,\n"
    "  held alike.\n";

namespace {

bool parseKey(const std::string &name, uint32_t &code) {
    static const std::map<std::string, uint32_t> kNames = {
        {"esc", key::kEscape}, {"enter", key::kReturn},        {"space", key::kSpace}, {"tab", key::kTab},
        {"up", key::kUp},      {"down", key::kDown},           {"left", key::kLeft},   {"right", key::kRight},
        {"ctrl", key::kLCtrl}, {"backspace", key::kBackspace}, {"shift", key::kLShift}};
    code = 0;
    if (const auto named = kNames.find(name); named != kNames.end())
        code = named->second;
    else if (name.size() == 1)
        code = uint8_t(name[0]);
    else if (const int f = name.size() > 1 && name[0] == 'f' ? std::atoi(name.c_str() + 1) : 0; f >= 1 && f <= 12)
        code = key::kF1 + uint32_t(f - 1);
    return code != 0;
}

bool parseInput(std::string what, TimedInput &input) {
    using Kind = TimedInput::Kind;
    if (const size_t slash = what.find('/'); slash != std::string::npos) {
        input.held = std::atof(what.c_str() + slash + 1);
        what.resize(slash);
    }
    static const std::map<std::string, uint32_t> kButtons = {
        {"pad-a", kPadSouth}, {"pad-b", kPadEast}, {"pad-x", kPadWest}, {"pad-y", kPadNorth}};
    if (std::sscanf(what.c_str(), "click%dx%d", &input.x, &input.y) == 2) {
        input.kind = Kind::kClick;
    } else if (std::sscanf(what.c_str(), "move%dx%d", &input.x, &input.y) == 2) {
        input.kind = Kind::kMove;
    } else if (std::sscanf(what.c_str(), "by%dx%d", &input.x, &input.y) == 2) {
        input.kind = Kind::kMove;
        input.by = true;
    } else if (const auto button = kButtons.find(what); button != kButtons.end()) {
        input.kind = Kind::kPadButton;
        input.button = button->second;
    } else if (std::sscanf(what.c_str(), "stick-x%f", &input.stick) == 1) {
        input.kind = Kind::kStickX;
    } else if (std::sscanf(what.c_str(), "stick-y%f", &input.stick) == 1) {
        input.kind = Kind::kStickY;
    } else if (std::sscanf(what.c_str(), "triggers%f", &input.stick) == 1) {
        input.kind = Kind::kTriggers;
    } else {
        return parseKey(what, input.key);
    }
    return true;
}

} // namespace

bool parseInputs(const std::string &text, std::vector<TimedInput> &out) {
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find(',', at), text.size());
        const std::string item = text.substr(at, end - at);
        at = end + 1;
        const size_t colon = item.find(':');
        TimedInput input;
        input.at = std::atof(item.c_str());
        if (colon == std::string::npos || !parseInput(item.substr(colon + 1), input))
            return false;
        out.push_back(input);
    }
    return true;
}

InputScript::InputScript(const std::vector<TimedInput> &inputs) {
    for (const TimedInput &input : inputs)
        _inputs.push_back({input, Stage::kWaiting});
}

std::vector<Event> InputScript::due(double now) {
    using Kind = TimedInput::Kind;
    constexpr double kPointing = 0.15; // seconds, for the game to see where before the button's down
    std::vector<Event> out;
    for (auto &[i, stage] : _inputs) {
        if (stage == Stage::kWaiting && now >= i.at) {
            if (i.kind == Kind::kClick || i.kind == Kind::kMove) {
                Event ev;
                ev.type = EventType::kMouseMove;
                ev.moveX = float(i.by ? i.x : i.x - _mouseX);
                ev.moveY = float(i.by ? i.y : i.y - _mouseY);
                _mouseX += int(ev.moveX);
                _mouseY += int(ev.moveY);
                ev.mouseX = _mouseX;
                ev.mouseY = _mouseY;
                out.push_back(ev);
            } else {
                press(i, true, out);
            }
            stage = i.kind == Kind::kClick ? Stage::kPointed : i.kind == Kind::kMove ? Stage::kDone : Stage::kDown;
        } else if (stage == Stage::kPointed && now >= i.at + kPointing) {
            press(i, true, out);
            i.at += kPointing;
            stage = Stage::kDown;
        } else if (stage == Stage::kDown && now >= i.at + i.held) {
            press(i, false, out);
            stage = Stage::kDone;
        }
    }
    return out;
}

void InputScript::press(const TimedInput &input, bool down, std::vector<Event> &out) {
    using Kind = TimedInput::Kind;
    Event ev;
    switch (input.kind) {
    case Kind::kStickX:
        _pad.axes[0] = down ? input.stick : 0;
        return;
    case Kind::kTriggers:
        _pad.axes[4] = down ? std::max(0.0f, -input.stick) : 0;
        _pad.axes[5] = down ? std::max(0.0f, input.stick) : 0;
        break;
    case Kind::kStickY:
        _pad.axes[1] = down ? input.stick : 0;
        return;
    case Kind::kPadButton:
        _pad.buttons = down ? _pad.buttons | 1u << input.button : _pad.buttons & ~(1u << input.button);
        return;
    case Kind::kClick:
    case Kind::kMove:
        ev.type = down ? EventType::kMouseDown : EventType::kMouseUp;
        ev.button = MouseButton::kLeft;
        ev.mouseX = _mouseX;
        ev.mouseY = _mouseY;
        break;
    case Kind::kKey:
        ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        ev.key = input.key;
        break;
    }
    out.push_back(ev);
}

} // namespace reluva::factor5
