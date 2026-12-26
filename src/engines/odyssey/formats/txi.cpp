// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/txi.h"

#include <algorithm>
#include <cctype>
#include <charconv>

namespace reluva::odyssey {

namespace {

std::vector<std::string> words(std::string_view line) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
            ++i;
        const size_t start = i;
        while (i < line.size() && line[i] != ' ' && line[i] != '\t')
            ++i;
        if (i > start)
            out.emplace_back(line.substr(start, i - start));
    }
    return out;
}

// Whatever the system's locale: from_chars always reads a '.' as the point.
bool toNumber(const std::string &s, float &out) {
    const char *end = s.data() + s.size();
    const auto [ptr, ec] = std::from_chars(s.data(), end, out);
    return !s.empty() && ec == std::errc() && ptr == end;
}

// A line of numbers, or none if any word isn't one.
bool numbers(const std::vector<std::string> &w, std::vector<float> &out) {
    out.clear();
    for (const std::string &s : w) {
        float f = 0;
        if (!toNumber(s, f))
            return false;
        out.push_back(f);
    }
    return !out.empty();
}

std::string lower(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return out;
}

} // namespace

TXI::TXI(std::string_view text) {
    // Lines end in CR LF in every file; a bare LF or CR ends one too.
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find_first_of("\r\n", at);
        if (end == std::string_view::npos)
            end = text.size();
        const std::vector<std::string> w = words(text.substr(at, end - at));
        at = end;
        while (at < text.size() && (text[at] == '\r' || text[at] == '\n'))
            ++at;
        if (w.empty())
            continue;
        std::vector<float> row;
        // A line of numbers belongs to the block before it: channelscale's,
        // upperleftcoords'... (grassinfo's `3` aside, which has none).
        if (numbers(w, row)) {
            if (!_lines.empty())
                _lines.back().numbers.push_back(std::move(row));
            continue;
        }
        _lines.push_back({lower(w[0]), {w.begin() + 1, w.end()}, {}});
    }
}

const TXI::Line *TXI::find(std::string_view keyword) const {
    const std::string key = lower(keyword);
    for (auto it = _lines.rbegin(); it != _lines.rend(); ++it)
        if (it->keyword == key)
            return &*it;
    return nullptr;
}

float TXI::number(std::string_view keyword, float otherwise) const {
    const Line *line = find(keyword);
    float f = 0;
    return line && !line->values.empty() && toNumber(line->values[0], f) ? f : otherwise;
}

std::string TXI::value(std::string_view keyword) const {
    const Line *line = find(keyword);
    return line && !line->values.empty() ? line->values[0] : std::string();
}

std::array<int, 2> TXI::frames() const {
    if (lower(value("proceduretype")) != "cycle")
        return {1, 1};
    return {std::max(1, int(number("numx", 1))), std::max(1, int(number("numy", 1)))};
}

std::vector<TXI::Glyph> TXI::glyphs() const {
    const Line *ul = find("upperleftcoords");
    const Line *lr = find("lowerrightcoords");
    std::vector<Glyph> out;
    if (!ul || !lr)
        return out;
    const size_t n = std::min(ul->numbers.size(), lr->numbers.size());
    for (size_t i = 0; i < n; ++i) {
        const std::vector<float> &a = ul->numbers[i];
        const std::vector<float> &b = lr->numbers[i];
        if (a.size() < 2 || b.size() < 2)
            break;
        out.push_back({a[0], a[1], b[0], b[1]});
    }
    return out;
}

} // namespace reluva::odyssey
