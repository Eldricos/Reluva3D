// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/formats/key_map.h"

#include "common/events.h"
#include "common/text.h"

#include <optional>
#include <utility>

namespace reluva::stlegacy {

namespace {

// The C library's white space, which the program's line reader passes over (0x4c9dc0).
bool isSpace(char c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

// A line up to its comment, or none when that leaves only white space.
std::optional<std::string_view> meaningful(std::string_view line) {
    const size_t hash = line.find('#');
    if (hash != std::string_view::npos)
        line = line.substr(0, hash);
    for (const char c : line)
        if (!isSpace(c))
            return line;
    return std::nullopt;
}

// The words of a line, split at white space.
std::vector<std::string_view> words(std::string_view line) {
    std::vector<std::string_view> out;
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && isSpace(line[i]))
            ++i;
        const size_t start = i;
        while (i < line.size() && !isSpace(line[i]))
            ++i;
        if (i > start)
            out.push_back(line.substr(start, i - start));
    }
    return out;
}

// A block's line as " %1[+-] %s %s" reads it: the sign may touch the device.
std::optional<KeyInput> inputLine(std::string_view line) {
    size_t i = 0;
    while (i < line.size() && isSpace(line[i]))
        ++i;
    if (i == line.size() || (line[i] != '+' && line[i] != '-'))
        return std::nullopt;
    KeyInput in;
    in.held = line[i] == '+';
    const std::vector<std::string_view> rest = words(line.substr(i + 1));
    if (rest.size() < 2)
        return std::nullopt;
    in.device = std::string(rest[0]);
    in.input = std::string(rest[1]);
    return in;
}

constexpr size_t kMostInputs = 8; // 0x4caa3d

} // namespace

KeyMap parseKeyMap(std::string_view data) {
    KeyMap out;
    const std::vector<std::string> lines = text::split(data, '\n');
    size_t i = 0;
    const auto next = [&](int &number) -> std::optional<std::string_view> {
        while (i < lines.size()) {
            number = int(++i);
            if (std::optional<std::string_view> l = meaningful(lines[i - 1]))
                return l;
        }
        return std::nullopt;
    };
    int number = 0;
    while (std::optional<std::string_view> first = next(number)) {
        KeyBinding b;
        b.channel = std::string(words(*first)[0]);
        b.line = number;
        std::vector<int> taken = {number};
        bool good = true;
        while (std::optional<std::string_view> l = next(number)) {
            if ((*l)[0] == '}')
                break;
            taken.push_back(number);
            std::optional<KeyInput> in = good ? inputLine(*l) : std::nullopt;
            if (!in || b.inputs.size() == kMostInputs) {
                good = false;
                continue;
            }
            in->line = number;
            b.inputs.push_back(std::move(*in));
        }
        if (good)
            out.bindings.push_back(std::move(b));
        else
            out.unread.insert(out.unread.end(), taken.begin(), taken.end());
    }
    return out;
}

uint32_t keyMapKey(std::string_view name) {
    // The program's names for the keys Reluva has (0x73ec44); the cursor
    // keys are the grey ones, the bare arrows the keypad's.
    static constexpr std::pair<std::string_view, uint32_t> kNames[] = {
        {"One", '1'},
        {"Two", '2'},
        {"Three", '3'},
        {"Four", '4'},
        {"Five", '5'},
        {"Six", '6'},
        {"Seven", '7'},
        {"Eight", '8'},
        {"Nine", '9'},
        {"Zero", '0'},
        {"Minus", '-'},
        {"Equal", '='},
        {"Backspace", key::kBackspace},
        {"Tab", key::kTab},
        {"LeftBracket", '['},
        {"RightBracket", ']'},
        {"Enter", key::kReturn},
        {"Semicolon", ';'},
        {"Quote", '\''},
        {"BackQuote", '`'},
        {"BackSlash", '\\'},
        {"Comma", ','},
        {"Period", '.'},
        {"Slash", '/'},
        {"Space", key::kSpace},
        {"LeftShift", key::kLShift},
        {"RightShift", key::kRShift},
        {"Shift", key::kLShift},
        {"LeftControl", key::kLCtrl},
        {"RightCtrl", key::kRCtrl},
        {"Control", key::kLCtrl},
        {"LeftAlt", key::kLAlt},
        {"RightAlt", key::kRAlt},
        {"Alt", key::kLAlt},
        {"GreyUpArrow", key::kUp},
        {"GreyDownArrow", key::kDown},
        {"GreyLeftArrow", key::kLeft},
        {"GreyRightArrow", key::kRight},
        {"GreyInsert", key::kInsert},
        {"GreyDelete", key::kDelete},
        {"GreyHome", key::kHome},
        {"GreyEnd", key::kEnd},
        {"GreyPageUp", key::kPageUp},
        {"GreyPageDown", key::kPageDown},
        {"UpArrow", key::kKp0 + 8},
        {"DownArrow", key::kKp0 + 2},
        {"LeftArrow", key::kKp0 + 4},
        {"RightArrow", key::kKp0 + 6},
        {"Keypad5", key::kKp0 + 5},
        {"Home", key::kKp0 + 7},
        {"PageUp", key::kKp0 + 9},
        {"End", key::kKp0 + 1},
        {"PageDown", key::kKp0 + 3},
        {"Insert", key::kKp0},
        {"Delete", key::kKpPeriod},
        {"KeypadEnter", key::kKpEnter},
        {"GreyPlus", key::kKpPlus},
        {"GreyMinus", key::kKpMinus},
        {"GreyStar", key::kKpMultiply},
        {"GreySlash", key::kKpDivide},
    };
    // Names are matched in any case (0x4ca4a0).
    for (const auto &[n, code] : kNames)
        if (text::equalsIgnoreCase(n, name))
            return code;
    if (name.size() == 1 && ((name[0] >= 'A' && name[0] <= 'Z') || (name[0] >= 'a' && name[0] <= 'z')))
        return uint32_t(name[0] | 0x20);
    if (name.size() >= 2 && (name[0] == 'F' || name[0] == 'f')) {
        int n = 0;
        for (const char c : name.substr(1)) {
            if (c < '0' || c > '9')
                return 0;
            n = n * 10 + (c - '0');
        }
        if (n >= 1 && n <= 12)
            return key::kF1 + uint32_t(n - 1);
    }
    return 0;
}

} // namespace reluva::stlegacy
