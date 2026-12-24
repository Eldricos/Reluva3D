// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/tools/script.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace reluva::xwing {

const char *const kScriptHelp =
    "-keys: \"<seconds>:<what>,...\", <what> being a letter, a digit, esc, enter, space, tab, back, up, down, left, "
    "right, click<x>x<y> or rclick<x>x<y> (a mouse button), drag<x>x<y>x<to x>x<to y> (the left one), or "
    "move<dx>x<dy> (the mouse, in flight); a key or a button is held for +<seconds> after it, else for a moment\n";

namespace {

// Seconds a key is held, and a click waits after pointing: a few of the
// game's frames, so it sees each.
constexpr double kMoment = 0.15;

Event mouseEvent(EventType type, MouseButton button, int x, int y) {
    Event event;
    event.type = type;
    event.button = button;
    event.mouseX = x;
    event.mouseY = y;
    return event;
}

bool parseItem(double at, std::string what, std::vector<TimedEvent> &out) {
    static const std::map<std::string, uint32_t> kNames = {
        {"esc", key::kEscape}, {"enter", key::kReturn}, {"space", key::kSpace},
        {"tab", key::kTab},    {"up", key::kUp},        {"down", key::kDown},
        {"left", key::kLeft},  {"right", key::kRight},  {"back", key::kBackspace}};
    double held = kMoment;
    if (const size_t plus = what.find('+'); plus != std::string::npos) {
        held = std::atof(what.c_str() + plus + 1);
        what.resize(plus);
    }
    int x = 0;
    int y = 0;
    if (std::sscanf(what.c_str(), "move%dx%d", &x, &y) == 2) {
        Event event;
        event.type = EventType::kMouseMove;
        event.moveX = float(x);
        event.moveY = float(y);
        out.push_back({at, event});
        return true;
    }
    int toX = 0;
    int toY = 0;
    if (std::sscanf(what.c_str(), "drag%dx%dx%dx%d", &x, &y, &toX, &toY) == 4) {
        out.push_back({at, mouseEvent(EventType::kMouseMove, MouseButton::kNone, x, y)});
        out.push_back({at + kMoment, mouseEvent(EventType::kMouseDown, MouseButton::kLeft, x, y)});
        out.push_back({at + 2 * kMoment, mouseEvent(EventType::kMouseMove, MouseButton::kNone, toX, toY)});
        out.push_back({at + 2 * kMoment + held, mouseEvent(EventType::kMouseUp, MouseButton::kLeft, toX, toY)});
        return true;
    }
    const bool right = std::sscanf(what.c_str(), "rclick%dx%d", &x, &y) == 2;
    if (right || std::sscanf(what.c_str(), "click%dx%d", &x, &y) == 2) {
        const MouseButton button = right ? MouseButton::kRight : MouseButton::kLeft;
        out.push_back({at, mouseEvent(EventType::kMouseMove, MouseButton::kNone, x, y)});
        out.push_back({at + kMoment, mouseEvent(EventType::kMouseDown, button, x, y)});
        out.push_back({at + kMoment + held, mouseEvent(EventType::kMouseUp, button, x, y)});
        return true;
    }
    Event event;
    if (const auto named = kNames.find(what); named != kNames.end())
        event.key = named->second;
    else if (what.size() == 1 && std::isgraph(uint8_t(what[0])))
        event.key = uint32_t(std::tolower(uint8_t(what[0])));
    else
        return false;
    event.type = EventType::kKeyDown;
    out.push_back({at, event});
    event.type = EventType::kKeyUp;
    out.push_back({at + held, event});
    return true;
}

} // namespace

bool parseScript(const std::string &text, std::vector<TimedEvent> &out) {
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find(',', at), text.size());
        const std::string item = text.substr(at, end - at);
        at = end + 1;
        const size_t colon = item.find(':');
        if (colon == std::string::npos || !parseItem(std::atof(item.c_str()), item.substr(colon + 1), out))
            return false;
    }
    std::stable_sort(out.begin(), out.end(), [](const TimedEvent &a, const TimedEvent &b) { return a.at < b.at; });
    return true;
}

} // namespace reluva::xwing
