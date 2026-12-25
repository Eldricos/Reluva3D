// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/game_ini.h"

#include <algorithm>
#include <cstddef>

namespace reluva::odyssey::kotor {

namespace {

// fgets' buffer, 0x200 bytes (0x5e73c9): a longer line comes as pieces.
constexpr size_t kLineBytes = 0x200 - 1;

// The lines as fgets gives them from a file opened "r" (0x6f55dd): CRLF
// read as LF, each line with its LF, a long one in pieces.
std::vector<std::string> readLines(std::string_view text) {
    std::string lf;
    lf.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i)
        if (!(text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n'))
            lf += text[i];
    std::vector<std::string> lines;
    for (size_t at = 0; at < lf.size();) {
        const size_t end = lf.find('\n', at);
        const size_t length = std::min(end == std::string::npos ? lf.size() - at : end + 1 - at, kLineBytes);
        lines.push_back(lf.substr(at, length));
        at += length;
    }
    return lines;
}

} // namespace

GameIni::GameIni(std::string_view text) {
    // A line starting '[' ends the section before it, and the reader goes
    // back over it to start the next (0x5e74bd); every other line the
    // outer loop reads starts a section of its own, which takes no lines
    // (0x5e73e0, 0x5e742d).
    const std::vector<std::string> lines = readLines(text);
    for (size_t i = 0; i < lines.size();) {
        Section &section = _sections.emplace_back();
        section.line = lines[i++];
        if (section.line[0] != '[')
            continue;
        while (i < lines.size() && lines[i][0] != '[')
            section.lines.push_back(lines[i++]);
    }
}

std::optional<std::string> GameIni::value(std::string_view section, std::string_view key) const {
    for (const Section &s : _sections) {
        // The name: cut at the first ']', then after the first '[', or
        // after the first character if there's none (0x5e7541 to 0x5e7567).
        // A line starting ']' is cut to nothing, so its name runs on past
        // the cut, to the line's end.
        const std::string_view line = s.line;
        const size_t close = line.find(']');
        const std::string_view cut = line.substr(0, close);
        const size_t open = cut.find('[');
        const std::string_view name =
            open != std::string_view::npos ? cut.substr(open + 1) : (close == 0 ? line.substr(1) : cut.substr(1));
        if (name != section)
            continue;
        // Only the first section of the name is searched (0x5e7670).
        for (const std::string &line : s.lines) {
            const size_t equals = line.find('=');
            // A line with no '=' that equals the key would have the
            // program read its value from address 1 (0x5e768e); Reluva
            // passes over it.
            if (equals == std::string::npos || std::string_view(line).substr(0, equals) != key)
                continue;
            std::string value = line.substr(equals + 1);
            if (!value.empty() && value.back() == '\n')
                value.pop_back();
            return value;
        }
        return std::nullopt;
    }
    return std::nullopt;
}

} // namespace reluva::odyssey::kotor
