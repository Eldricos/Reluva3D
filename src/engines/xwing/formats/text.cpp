// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/formats/text.h"

#include <array>
#include <charconv>
#include <string_view>

namespace reluva::xwing {

namespace {

constexpr std::string_view kSpace = " \t\r";

std::string_view trimmed(std::string_view s) {
    const size_t from = s.find_first_not_of(kSpace);
    return from == std::string_view::npos ? std::string_view() : s.substr(from, s.find_last_not_of(kSpace) - from + 1);
}

// The file's lines with something on them, comments left out.
std::vector<std::string_view> splitLines(const std::vector<uint8_t> &data) {
    std::vector<std::string_view> lines;
    std::string_view all(reinterpret_cast<const char *>(data.data()), data.size());
    while (!all.empty()) {
        const size_t end = all.find('\n');
        const std::string_view line = trimmed(all.substr(0, end));
        all.remove_prefix(end == std::string_view::npos ? all.size() : end + 1);
        if (!line.empty() && !line.starts_with("//"))
            lines.push_back(line);
    }
    return lines;
}

// `!NAME!text` in its parts; false for a name that isn't closed.
bool splitName(std::string_view line, TextFile::Line &out) {
    if (line.starts_with('!')) {
        const size_t end = line.find('!', 1);
        if (end == std::string_view::npos)
            return false;
        out.name = line.substr(1, end - 1);
        line.remove_prefix(end + 1);
    }
    out.text = line;
    return true;
}

// N numbers with commas between them.
template<size_t N>
bool numbers(std::string_view line, std::array<int, N> &out) {
    for (size_t i = 0; i < N; ++i) {
        const size_t comma = line.find(',');
        const std::string_view word = trimmed(line.substr(0, comma));
        const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), out[i]);
        if (error != std::errc() || end != word.data() + word.size() ||
            (comma == std::string_view::npos) != (i == N - 1))
            return false;
        line.remove_prefix(comma == std::string_view::npos ? line.size() : comma + 1);
    }
    return true;
}

} // namespace

const std::string *TextFile::find(const std::string &name) const {
    for (const Line &line : lines)
        if (!line.name.empty() && line.name == name)
            return &line.text;
    return nullptr;
}

Error parseText(const std::vector<uint8_t> &data, TextFile &out) {
    out = TextFile();
    for (std::string_view line : splitLines(data)) {
        TextFile::Line &to = out.lines.emplace_back();
        if (!splitName(line, to)) {
            const Error error = Error::fail("a name isn't closed: " + std::string(line.substr(0, 40)));
            out = TextFile();
            return error;
        }
    }
    return Error::success();
}

Error parseSubtitles(const std::vector<uint8_t> &data, std::vector<Subtitle> &out) {
    constexpr size_t kLines = 6;
    out.clear();
    const std::vector<std::string_view> lines = splitLines(data);
    std::vector<Subtitle> subtitles;
    for (size_t i = 0; i < lines.size(); i += kLines) {
        std::array<int, 2> place{};
        std::array<int, 3> colour{};
        std::array<int, 2> frames{};
        std::array<int, 1> size{};
        TextFile::Line text;
        if (lines.size() - i < kLines || !numbers(lines[i], place) || !numbers(lines[i + 1], colour) ||
            !numbers(lines[i + 2], frames) || !numbers(lines[i + 3], size) || !splitName(lines[i + 4], text) ||
            lines[i + 5] != "*")
            return Error::fail("subtitle " + std::to_string(i / kLines) + " isn't whole");
        subtitles.push_back({place[0],
                             place[1],
                             {uint8_t(colour[0]), uint8_t(colour[1]), uint8_t(colour[2])},
                             frames[0],
                             frames[1],
                             size[0],
                             text.text});
    }
    out = std::move(subtitles);
    return Error::success();
}

} // namespace reluva::xwing
