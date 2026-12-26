// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The tokens of the C-like files the game reads at run time: its
// configuration headers and the database's class headers. See
// docs/engines/stlegacy/formats/c-headers.md.

#include "common/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::stlegacy {

/** A token, its line from 1. */
struct CToken {
    enum class Kind {
        kName,      // a letter or '_', then letters, digits and '_'
        kNumber,    // digits, with a point if it has one, without a suffix's 'f'
        kString,    // between double quotes, the quotes left out
        kChar,      // between single quotes, the quotes left out
        kPunct,     // one character of anything else
        kDirective, // a line starting '#': what follows the '#' to the line's end, comments taken out
    };
    Kind kind = Kind::kPunct;
    std::string text;
    int line = 0;

    bool is(Kind k, std::string_view t) const { return kind == k && text == t; }
    bool punct(char c) const { return kind == Kind::kPunct && text.size() == 1 && text[0] == c; }
};

/**
 * A file's tokens, line and block comments passed over. Strings and
 * characters take no escapes: the game's paths end in a backslash before
 * their closing quote, and IParser reads to the next quote (0x6260b0).
 * @return An error for a string, character or comment that doesn't end.
 */
Error tokenizeC(std::string_view data, std::vector<CToken> &out);

} // namespace reluva::stlegacy
