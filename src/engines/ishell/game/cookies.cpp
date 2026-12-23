// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/game/cookies.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>

namespace reluva::ishell {

namespace {

std::string lower(std::string_view text) {
    std::string out(text);
    for (char &c : out)
        c = char(std::tolower(uint8_t(c)));
    return out;
}

// A list's mark and the two characters after it that are passed over, whatever they are.
constexpr std::string_view kListMark = "kR";
constexpr std::string_view kListPrefix = "kR01";
constexpr char kListSeparator = '\x1d';

} // namespace

const std::string &Cookies::get(std::string_view name) const {
    static const std::string kNone;
    const auto it = _values.find(lower(name));
    return it == _values.end() ? kNone : it->second;
}

void Cookies::set(std::string_view name, std::string value) {
    _values[lower(name)] = std::move(value);
}

std::optional<int> cookieNumber(std::string_view text) {
    const bool sign = text.size() > 1 && (text[0] == '-' || text[0] == '+');
    if (text.empty())
        return std::nullopt;
    for (const char c : text.substr(sign ? 1 : 0))
        if (!std::isdigit(uint8_t(c)))
            return std::nullopt;
    return int(std::strtol(std::string(text).c_str(), nullptr, 10));
}

std::vector<std::string> cookieList(std::string_view text) {
    std::vector<std::string> items;
    if (text.substr(0, kListMark.size()) != kListMark || text.size() <= kListPrefix.size())
        return items;
    text.remove_prefix(kListPrefix.size());
    while (!text.empty()) {
        const size_t end = std::min(text.find(kListSeparator), text.size());
        // Two separators running have nothing between them.
        if (end)
            items.emplace_back(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return items;
}

std::string listCookie(const std::vector<std::string> &items) {
    std::string out(kListPrefix);
    for (size_t n = 0; n < items.size(); n++) {
        if (n)
            out += kListSeparator;
        out += items[n];
    }
    return out;
}

} // namespace reluva::ishell
