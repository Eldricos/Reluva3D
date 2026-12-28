// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/game/element.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::ishell {

double ElementClock::at(double now) const {
    double time = _time;
    if (running)
        time += (now - _since) * rate / 100;
    return std::clamp(time, 0.0, std::max(duration, 0.0));
}

void ElementClock::goTo(double time, double now) {
    _time = std::clamp(time, 0.0, std::max(duration, 0.0));
    _since = now;
}

void ElementClock::run(bool on, double now) {
    _time = at(now);
    _since = now;
    running = on && duration >= 0;
}

namespace {

std::vector<std::string> split(const std::string &text, char separator) {
    std::vector<std::string> parts;
    size_t at = 0;
    for (size_t end = 0; (end = text.find(separator, at)) != std::string::npos; at = end + 1)
        parts.push_back(text.substr(at, end - at));
    parts.push_back(text.substr(at));
    return parts;
}

} // namespace

bool Table::parse(const std::string &text) {
    columns.clear();
    rows.clear();
    std::vector<std::string> lines = split(text, '\r');
    if (!lines.empty() && lines.back().empty())
        lines.pop_back();
    // The first line: nothing, how many columns, how many rows.
    if (lines.size() < 3 || split(lines[0], '\t').size() < 3)
        return false;
    const std::vector<std::string> sizes = split(lines[0], '\t');
    const size_t width = size_t(std::max(std::atoi(sizes[1].c_str()), 0));
    const size_t height = size_t(std::max(std::atoi(sizes[2].c_str()), 0));
    const auto cells = [&](const std::string &line) {
        std::vector<std::string> parts = split(line, '\t');
        parts.resize(width);
        return parts;
    };
    if (width == 0 || width > 4096 || height > lines.size() - 3)
        return false;
    columns = cells(lines[1]);
    types = cells(lines[2]);
    for (size_t n = 0; n < height; n++)
        rows.push_back(cells(lines[n + 3]));
    selection = 0;
    return true;
}

std::string Table::text() const {
    std::string out = "\t" + std::to_string(columns.size()) + "\t" + std::to_string(rows.size()) + "\r";
    const auto line = [&](const std::vector<std::string> &cells) {
        for (size_t n = 0; n < cells.size(); n++)
            out += (n ? "\t" : "") + cells[n];
        out += "\r";
    };
    line(columns);
    line(types);
    for (const std::vector<std::string> &row : rows)
        line(row);
    return out;
}

} // namespace reluva::ishell
