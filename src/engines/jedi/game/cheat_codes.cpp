// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/cheat_codes.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace reluva::jedi {

namespace {

// By Cheat's numbers, from 1.
constexpr std::array<std::string_view, int(Cheat::kAll)> kWords{
    "cds",     "ntfh",    "pogo",     "randy",    "imlame", "postal",   "data",    "bug",      "redlite",
    "secbase", "talay",   "sewers",   "testbase", "gromas", "dtention", "ramshed", "robotics", "narshada",
    "jabship", "impcity", "fuelstat", "executor", "arc",    "skip",     "brady",   "unlock",   "maxout",
};

} // namespace

std::optional<Cheat> CheatCodes::hear(uint32_t key) {
    if (_heard != Heard::kBoth) {
        const bool isSecond = _heard == Heard::kFirst && key == 'a';
        _heard = isSecond ? Heard::kBoth : key == 'l' ? Heard::kFirst : Heard::kNothing;
        _word.clear();
        return std::nullopt;
    }
    _word += key >= 'a' && key <= 'z' ? char(key) : '?';
    // No word is the start of another.
    const auto found = std::ranges::find_if(kWords, [this](std::string_view word) { return word.starts_with(_word); });
    if (found != kWords.end() && *found != _word)
        return std::nullopt;
    _heard = Heard::kNothing;
    if (found == kWords.end())
        return std::nullopt;
    return Cheat(found - kWords.begin() + 1);
}

} // namespace reluva::jedi
