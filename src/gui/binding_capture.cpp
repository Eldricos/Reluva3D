// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/binding_capture.h"

#include "common/binding_names.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <map>

namespace reluva::capture {

namespace {

// How far an input has to move from rest to count, of its full travel.
constexpr float kMoved = .5f;
// A raw token reads its axis from zero, so one already this far the way
// it moves would read as in use while it rests.
constexpr float kRestSlack = .1f;

std::string suffix(int player) {
    return player ? "2:" : ":";
}

std::string axisToken(const std::string &prefix, int axis, int direction, bool whole) {
    return prefix + std::to_string(axis) + (whole ? "" : direction > 0 ? "+" : "-");
}

int bits(uint32_t value) {
    int count = 0;
    for (; value; value &= value - 1)
        ++count;
    return count;
}

int lowest(uint32_t value) {
    for (int i = 0; i < 32; ++i)
        if (value & (1u << i))
            return i;
    return -1;
}

// A raw axis that moved: its token, or an error for one that rests partly
// the way it moved, as an uncalibrated pedal can.
bool rawAxis(float rest, float now, const std::string &prefix, int axis, bool whole, Found &found, int &count) {
    if (!std::isfinite(rest) || !std::isfinite(now) || std::abs(now - rest) <= kMoved)
        return false;
    ++count;
    const bool positive = now > rest;
    const float atRest = positive ? rest : -rest;
    const float active = positive ? now : -now;
    if (atRest > kRestSlack || active < kMoved)
        found.error =
            "That axis doesn't rest where a binding can start from; calibrate it as a pedal and bind the pedal.";
    else
        found.token = axisToken(prefix, axis, positive ? 1 : -1, whole);
    return true;
}

Found onlyOne(Found found, int count) {
    if (count > 1)
        return {{}, "More than one input moved. Let go of them all, then use one."};
    return found;
}

} // namespace

bool wholeAxis(const input::Action &action) {
    return action.analogue &&
           std::any_of(action.defaultBindings.begin(), action.defaultBindings.end(), [](const auto &t) {
               const bool axis = t.starts_with("axis") || t.starts_with("physicalaxis") || t.starts_with("joyaxis") ||
                                 t.starts_with("pedalaxis") || t.starts_with("shifteraxis") || t.starts_with("motion:");
               return axis && t.back() != '+' && t.back() != '-';
           });
}

Found controllerInput(const GamepadState &rest, const GamepadState &now, int player, bool whole) {
    const std::string tail = suffix(player);
    Found found;
    int count = 0;
    const uint32_t standard = (1u << kPadButtons) - 1;
    const uint32_t pressed = now.buttons & ~rest.buttons & standard;
    count += bits(pressed);
    if (pressed)
        found.token = "pad" + tail + input::padToken(lowest(pressed));
    for (int i = 0; i < 6; ++i) {
        const float before = rest.axes[i];
        const float after = now.axes[i];
        if (!std::isfinite(before) || !std::isfinite(after))
            continue;
        // A trigger runs 0..1; a stick moves either way from its centre.
        const bool moved = i >= 4 ? after > kMoved && before < kMoved / 2
                                  : std::abs(after) > kMoved && std::abs(after - before) > kMoved;
        if (!moved)
            continue;
        ++count;
        found.token = axisToken("axis" + tail, i, after > 0 ? 1 : -1, whole || i >= 4);
    }
    if (count)
        return onlyOne(found, count);
    // Only what the standard layout leaves out: a wheel's extra buttons and axes.
    const uint32_t physical = now.physicalButtons & ~rest.physicalButtons;
    count += bits(physical);
    if (physical)
        found.token = "physical" + tail + std::to_string(lowest(physical));
    for (int i = 0; i < 32; ++i)
        rawAxis(rest.physicalAxes[i], now.physicalAxes[i], "physicalaxis" + tail, i, whole, found, count);
    return onlyOne(found, count);
}

Found deviceInput(const Device &rest, const Device &now, int player, bool whole, const settings::PedalProfile *pedals) {
    const std::string tail = suffix(player);
    const std::string kind = pedals ? "pedal" : "shifter";
    Found found;
    int count = 0;
    const uint32_t pressed = now.buttons & ~rest.buttons;
    count += bits(pressed);
    if (pressed)
        found.token = kind + "button" + tail + std::to_string(lowest(pressed));
    const size_t axes = std::min(rest.axes.size(), now.axes.size());
    for (size_t i = 0; i < axes; ++i) {
        const int axis = static_cast<int>(i);
        int role = -1;
        for (int k = 0; pedals && k < 3; ++k)
            if (pedals->axis[k] == axis)
                role = k;
        if (role < 0) {
            rawAxis(rest.axes[i], now.axes[i], kind + "axis" + tail, axis, whole, found, count);
            continue;
        }
        const float travel = pedals->full[role] - pedals->rest[role];
        if (travel == 0 || !std::isfinite(now.axes[i]) || (now.axes[i] - pedals->rest[role]) / travel <= kMoved)
            continue;
        ++count;
        // The calibrated pedal, as the game reads it, not its raw axis.
        found.token = role == 2   ? std::string(player ? "clutch:2" : "clutch:1")
                      : role == 0 ? "axis" + tail + (whole ? "5" : "5+")
                                  : "axis" + tail + (whole ? "4" : "4+");
    }
    return onlyOne(found, count);
}

std::string padButtonsHeld(uint32_t buttons) {
    std::string held;
    for (int i = 0; i < kPadButtons; ++i)
        if (buttons & (1u << i))
            held += (held.empty() ? "" : ", ") + std::string(input::padButtonName(i));
    return held.empty() ? "None" : held;
}

std::string deviceButtonsHeld(uint32_t buttons) {
    std::string held;
    for (int i = 0; i < 32; ++i)
        if (buttons & (1u << i))
            held += (held.empty() ? "Button " : ", Button ") + std::to_string(i);
    return held.empty() ? "None" : held;
}

std::string contextName(const std::string &context) {
    std::string name;
    bool start = true;
    for (const char c : context) {
        if (c == '-' || c == '_') {
            name += ' ';
            start = true;
            continue;
        }
        name += start ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
        start = false;
    }
    return name;
}

} // namespace reluva::capture
