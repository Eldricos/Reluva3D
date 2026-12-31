// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

// The characters that a script's text writes with a backslash.

namespace reluva::tgb {

/** A text as it's written in a script, without its quotes. */
std::string escapedText(std::string_view text);
/** What's after a backslash in a script's text, from `at`, which moves past it. Nothing for what can't be. */
std::optional<char> readEscape(std::string_view text, size_t &at);

/** Whether a byte in a text is one of those that say its colour. */
bool isColorCode(char c);

} // namespace reluva::tgb
