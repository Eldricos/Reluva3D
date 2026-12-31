// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// A TorqueScript text as its words and signs.

namespace reluva::tgb {

struct Token {
    enum class Kind { kEnd, kError, kName, kKeyword, kVariable, kInteger, kNumber, kText, kTagged, kSign };
    Kind kind = Kind::kEnd;
    std::string text; ///< The word or sign; a text without its quotes, its escapes worked out.
    uint32_t integer = 0;
    float number = 0;
    uint32_t line = 1;

    /** Whether it's this keyword or sign. */
    bool is(std::string_view wanted) const { return (kind == Kind::kSign || kind == Kind::kKeyword) && text == wanted; }
};

/** Every word and sign, and last kEnd, or kError at what can't be one. */
std::vector<Token> scriptTokens(std::string_view text);

} // namespace reluva::tgb
