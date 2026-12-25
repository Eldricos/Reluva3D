// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace reluva::agi {

/** What the codes in a message stand for, as `%v5` does for a variable's value. Numbers with nothing behind them give nothing. */
class TextValues {
public:
    virtual ~TextValues() = default;

    /** `%v`: a variable's value. */
    virtual uint8_t variable(int /*number*/) const { return 0; }
    /** `%s`: a string the scripts keep. */
    virtual std::string string(int /*number*/) const { return {}; }
    /** `%m`: a message of the script that's running. */
    virtual std::string message(int /*number*/) const { return {}; }
    /** `%g`: a message of logic 0. */
    virtual std::string commonMessage(int /*number*/) const { return {}; }
    /** `%w`: a word the player typed, from 1. */
    virtual std::string word(int /*number*/) const { return {}; }
    /** The name of an item; `%o` names it by a variable with its number. */
    virtual std::string itemName(int /*number*/) const { return {}; }
};

/** A message ready to be shown. */
struct TextBlock {
    std::string text; // with '\n' between lines
    int lines = 0;
    int columns = 0; // of the longest line
};

/**
 * Puts a message's values in, and breaks it into lines at spaces, each
 * shorter than `width` (a word that long is cut). `\` keeps the character
 * after it as it is.
 */
TextBlock layOutText(std::string_view message, int width, const TextValues &values);

} // namespace reluva::agi
