// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/formats/keyboard.h"

#include <array>
#include <charconv>
#include <string_view>

namespace reluva::gamepp {

namespace {

constexpr size_t kMostActions = 1024; // the game has 51

struct NamedKey {
    std::string_view name;
    int32_t key = 0;
};

// Besides the letters, the digits, Num0 to Num9 and F1 to F12 (0x83f468).
// The program has Dot for 0x6e too, and takes the last of a name.
constexpr std::array kNamedKeys = std::to_array<NamedKey>({
    {"Backspace", 0x8},      {"Tab", 0x9},        {"Clear", 0xc},         {"Return", 0xd},     {"Shift", 0x10},
    {"Control", 0x11},       {"Escape", 0x1b},    {"Space", 0x20},        {"Page Up", 0x21},   {"Page Down", 0x22},
    {"End", 0x23},           {"Home", 0x24},      {"Left", 0x25},         {"Up", 0x26},        {"Right", 0x27},
    {"Down", 0x28},          {"Insert", 0x2d},    {"Delete", 0x2e},       {"Mult", 0x6a},      {"Add", 0x6b},
    {"Forward Slash", 0x6c}, {"Sub", 0x6d},       {"Div", 0x6f},          {"Semicolon", 0xba}, {"Plus", 0xbb},
    {"Dot", 0xbc},           {"Comma", 0xbe},     {"Dash", 0xbd},         {"Slash", 0xbf},     {"Tilde", 0xc0},
    {"OpenBracket", 0xdb},   {"Backslash", 0xdc}, {"CloseBracket", 0xdd}, {"Quote", 0xde},     {"IntXtra", 0xe2},
});

int32_t numberIn(std::string_view digits, int32_t least, int32_t most) {
    int32_t n = -1;
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), n);
    return error == std::errc() && end == digits.data() + digits.size() && n >= least && n <= most ? n : -1;
}

/** By a name such as "<Page Up>". */
int32_t keyNamed(std::string_view name) {
    if (name.size() < 3 || name.front() != '<' || name.back() != '>')
        return kNoKey;
    name = name.substr(1, name.size() - 2);
    const char first = name.front();
    if (name.size() == 1 && ((first >= 'A' && first <= 'Z') || (first >= '0' && first <= '9')))
        return first;
    constexpr int32_t kFirstF = 0x70;
    constexpr int32_t kFirstNum = 0x60;
    if (const int32_t f = first == 'F' ? numberIn(name.substr(1), 1, 12) : -1; f > 0)
        return kFirstF + f - 1;
    if (const int32_t n = name.starts_with("Num") ? numberIn(name.substr(3), 0, 9) : -1; n >= 0)
        return kFirstNum + n;
    for (const NamedKey &k : kNamedKeys)
        if (k.name == name)
            return k.key;
    return kNoKey;
}

} // namespace

// 0x531fa0
std::vector<int32_t> readKeyboard(std::span<const uint8_t> data) {
    std::vector<int32_t> out;
    std::string_view left(reinterpret_cast<const char *>(data.data()), data.size());
    while (!left.empty()) {
        const size_t end = left.find('\n');
        std::string_view line = left.substr(0, end);
        left.remove_prefix(end == std::string_view::npos ? left.size() : end + 1);
        if (line.ends_with('\r'))
            line.remove_suffix(1);
        const size_t tab = line.find('\t');
        if (tab == std::string_view::npos)
            continue;
        const int32_t action = numberIn(line.substr(0, tab), 0, int32_t(kMostActions) - 1);
        if (action < 0)
            continue;
        if (out.size() <= size_t(action))
            out.resize(size_t(action) + 1, kNoKey);
        out[size_t(action)] = keyNamed(line.substr(tab + 1));
    }
    return out;
}

} // namespace reluva::gamepp
