// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Numbers on reluva-tool stlegacy's command lines, read strictly: a value
// that isn't one is refused, not taken as 0.

#pragma once

#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <string_view>
#include <system_error>

namespace reluva::stlegacy {

/** `text` as a whole number, in decimal digits alone; false if it isn't one, or doesn't fit. */
inline bool wholeNumber(std::string_view text, uint64_t &out) {
    const char *end = text.data() + text.size();
    const auto [at, error] = std::from_chars(text.data(), end, out);
    return !text.empty() && error == std::errc() && at == end;
}

/** `text` as a number of seconds above 0 ("0.5", "30"); false if it isn't one. */
inline bool seconds(const char *text, double &out) {
    char *end = nullptr;
    out = std::strtod(text, &end);
    return end != text && *end == '\0' && out > 0 && out < 1e9;
}

} // namespace reluva::stlegacy
