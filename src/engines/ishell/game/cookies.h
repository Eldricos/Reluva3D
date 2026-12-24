// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::ishell {

/**
 * A title's variables, which iShell calls cookies: text by name. Names
 * differ only by their letters, not their case (0x10008050 in
 * Nutshell.dll); one never set is empty.
 */
class Cookies {
public:
    /** One's text, and setting it. */
    ///@{
    const std::string &get(std::string_view name) const;
    void set(std::string_view name, std::string value);
    ///@}
    /** Every one set, by its name in lower case. */
    const std::map<std::string, std::string> &all() const { return _values; }

private:
    std::map<std::string, std::string> _values;
};

/** A cookie's text as a whole number: digits, a sign before them or not; nothing for other text. */
std::optional<int> cookieNumber(std::string_view text);

/** A list kept in one cookie (Kromo's collections), and back; other text is an empty list. */
///@{
std::vector<std::string> cookieList(std::string_view text);
std::string listCookie(const std::vector<std::string> &items);
///@}

} // namespace reluva::ishell
