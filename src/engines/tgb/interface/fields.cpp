// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/fields.h"

#include "common/fs.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <utility>

namespace reluva::tgb {

namespace {

// The whole numbers a text starts with, up to `most`: it ends at the first that isn't one.
std::vector<int> wholeNumbers(std::string_view text, size_t most) {
    std::vector<int> numbers;
    size_t at = 0;
    while (numbers.size() < most) {
        while (at < text.size() && std::isspace(uint8_t(text[at])))
            at++;
        size_t end = at;
        if (end < text.size() && (text[end] == '-' || text[end] == '+'))
            end++;
        const size_t digits = end;
        while (end < text.size() && std::isdigit(uint8_t(text[end])))
            end++;
        if (end == digits)
            break;
        numbers.push_back(textInteger(text.substr(at, end - at)));
        at = end;
    }
    return numbers;
}

} // namespace

Point textPoint(std::string_view text, Point otherwise) {
    const std::vector<int> numbers = wholeNumbers(text, 2);
    if (!numbers.empty())
        otherwise.x = numbers[0];
    if (numbers.size() > 1)
        otherwise.y = numbers[1];
    return otherwise;
}

std::string pointText(Point point) {
    return integerText(point.x) + " " + integerText(point.y);
}

Colour textColour(std::string_view text, Colour otherwise) {
    const std::vector<int> numbers = wholeNumbers(text, 4);
    otherwise.a = 255;
    uint8_t *const parts[] = {&otherwise.r, &otherwise.g, &otherwise.b, &otherwise.a};
    for (size_t n = 0; n < numbers.size(); n++)
        *parts[n] = uint8_t(numbers[n]);
    return otherwise;
}

std::string colourText(Colour colour) {
    std::string text;
    for (const uint8_t part : {colour.r, colour.g, colour.b, colour.a})
        text += (text.empty() ? "" : " ") + integerText(part);
    return text;
}

bool textTruth(std::string_view text) {
    return fs::toLower(text) == "true" || textNumber(text) != 0;
}

const Fields::Field *Fields::find(Name name) const {
    const auto found = _fields.find(name);
    return found == _fields.end() ? nullptr : &found->second;
}

void Fields::add(std::string_view name, Field field) {
    _fields[_machine.names().add(name)] = std::move(field);
}

std::string Fields::wordAt(const std::vector<std::string> &words, int place) {
    return words[size_t(place)];
}

int Fields::placeOf(const std::vector<std::string> &words, std::string_view word) {
    const std::string wanted = fs::toLower(word);
    for (size_t n = 0; n < words.size(); n++)
        if (fs::toLower(words[n]) == wanted)
            return int(n);
    return 0;
}

} // namespace reluva::tgb
