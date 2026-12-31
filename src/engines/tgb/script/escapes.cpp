// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/script/escapes.h"

#include "common/text.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>

namespace reluva::tgb {

namespace {

// The bytes of a text that say its colour, and how they're written: "\c1".
struct ColorCode {
    char code;
    const char *written;
};
constexpr std::array<ColorCode, 13> kColorCodes = {{
    {'\x01', "0"},
    {'\x02', "1"},
    {'\x03', "2"},
    {'\x04', "3"},
    {'\x05', "4"},
    {'\x06', "5"},
    {'\x07', "6"},
    {'\x0b', "7"},
    {'\x0c', "8"},
    {'\x0e', "9"},
    {'\x0f', "r"},
    {'\x10', "p"},
    {'\x11', "o"},
}};

const ColorCode *colorCode(char c) {
    const auto *const found =
        std::find_if(kColorCodes.begin(), kColorCodes.end(), [&](const ColorCode &color) { return color.code == c; });
    return found == kColorCodes.end() ? nullptr : found;
}

} // namespace

bool isColorCode(char c) {
    return colorCode(c) != nullptr;
}

std::string escapedText(std::string_view text) {
    std::string out;
    for (const char c : text) {
        const ColorCode *const color = colorCode(c);
        if (c == '"' || c == '\\' || c == '\'')
            out += std::string("\\") + c;
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else if (c == '\t')
            out += "\\t";
        // The program can read "\cp" and "\co", but doesn't write them.
        else if (color && color->written[0] != 'p' && color->written[0] != 'o')
            out += std::string("\\c") + color->written;
        else if (c >= 0 && c < ' ')
            out += text::format("\\x%02X", unsigned(uint8_t(c)));
        else
            out += c;
    }
    return out;
}

std::optional<char> readEscape(std::string_view text, size_t &at) {
    const auto hex = [&](size_t place) {
        constexpr std::string_view kDigits = "0123456789abcdef";
        const auto digit =
            place < text.size() ? kDigits.find(char(std::tolower(uint8_t(text[place])))) : std::string_view::npos;
        return digit == std::string_view::npos ? -1 : int(digit);
    };
    if (at >= text.size())
        return std::nullopt;
    const char c = text[at++];
    if (c == 'n')
        return '\n';
    if (c == 'r')
        return '\r';
    if (c == 't')
        return '\t';
    if (c == 'x') {
        const int high = hex(at);
        const int low = hex(at + 1);
        if (high < 0 || low < 0)
            return std::nullopt;
        at += 2;
        return char(high << 4 | low);
    }
    if (c == 'c') {
        for (const ColorCode &color : kColorCodes)
            if (at < text.size() && text[at] == color.written[0]) {
                at++;
                return color.code;
            }
        return std::nullopt;
    }
    return c;
}

} // namespace reluva::tgb
