// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/lyt.h"

#include <charconv>

namespace reluva::odyssey {

namespace {

std::vector<std::string_view> words(std::string_view line) {
    std::vector<std::string_view> out;
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
            ++i;
        const size_t start = i;
        while (i < line.size() && line[i] != ' ' && line[i] != '\t')
            ++i;
        if (i > start)
            out.push_back(line.substr(start, i - start));
    }
    return out;
}

// Whatever the system's locale: from_chars always reads a '.' as the point.
bool number(std::string_view s, float &out) {
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc() && ptr == s.data() + s.size();
}

bool count(std::string_view s, size_t &out) {
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc() && ptr == s.data() + s.size();
}

} // namespace

Error Layout::parse(std::string_view text) {
    *this = {};
    std::vector<std::vector<std::string_view>> lines;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find_first_of("\r\n", at);
        if (end == std::string_view::npos)
            end = text.size();
        std::vector<std::string_view> w = words(text.substr(at, end - at));
        if (!w.empty())
            lines.push_back(std::move(w));
        at = end;
        while (at < text.size() && (text[at] == '\r' || text[at] == '\n'))
            ++at;
    }
    std::string why;
    size_t i = 0;
    // A section: its count's keyword, then that many lines of `words`
    // words at least.
    const auto section = [&](std::string_view keyword, size_t wordCount, auto &&take) {
        while (i < lines.size() && lines[i][0] != keyword)
            ++i;
        size_t n = 0;
        if (i >= lines.size() || lines[i].size() < 2 || !count(lines[i][1], n)) {
            why = "it has no " + std::string(keyword);
            return;
        }
        ++i;
        for (size_t k = 0; k < n && why.empty(); ++k, ++i) {
            if (i >= lines.size() || lines[i].size() < wordCount) {
                why = "its " + std::string(keyword) + " says " + std::to_string(n) + " and line " +
                      std::to_string(k + 1) + " of them doesn't read";
                return;
            }
            take(lines[i]);
        }
    };
    const auto placed = [&](std::vector<Placed> &out) {
        return [&](const std::vector<std::string_view> &w) {
            Placed p;
            p.model = std::string(w[0]);
            for (size_t k = 0; k < 3; ++k)
                if (!number(w[1 + k], p.position[k]))
                    why = "a position of " + p.model + " isn't a number";
            out.push_back(std::move(p));
        };
    };
    if (lines.empty() || lines[0][0] != "#MAXLAYOUT")
        return Error::fail("not a layout: no #MAXLAYOUT line");
    for (const auto &line : lines)
        if (line[0] == "filedependancy" && line.size() > 1)
            scene = std::string(line[1]);
    section("roomcount", 4, placed(rooms));
    if (why.empty())
        section("trackcount", 4, placed(tracks));
    if (why.empty())
        section("obstaclecount", 4, placed(obstacles));
    if (why.empty())
        section("doorhookcount", 10, [&](const std::vector<std::string_view> &w) {
            DoorHook h;
            h.room = std::string(w[0]);
            h.name = std::string(w[1]);
            for (size_t k = 0; k < 3; ++k)
                if (!number(w[3 + k], h.position[k]))
                    why = "a position of door hook " + h.name + " isn't a number";
            for (size_t k = 0; k < 4; ++k)
                if (!number(w[6 + k], h.orientation[k]))
                    why = "an orientation of door hook " + h.name + " isn't a number";
            doorHooks.push_back(std::move(h));
        });
    if (!why.empty()) {
        *this = {};
        return Error::fail(why);
    }
    return {};
}

} // namespace reluva::odyssey
