// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/game_ini.h"

#include <cstddef>

namespace reluva::odyssey::kotor {

namespace {

// fgets' buffer, 0x200 bytes (0x5e73c9): a longer line comes as pieces.
constexpr size_t kLineBytes = 0x200 - 1;

// The file opened "r" (0x6f55dd), read with fgets (0x6f6ca9) and gone back
// over with fseek from where it is (0x6f6359), in text mode as Microsoft
// documents its runtime: CRLF read as LF, and a CTRL+Z the file's end. The
// seeking is in the file's own bytes.
class IniFile {
public:
    explicit IniFile(std::string_view text) : _text(text.substr(0, text.find('\x1a'))) {}

    // The next line with its LF, a long one in pieces; false at the end.
    bool readLine(std::string &line) {
        line.clear();
        while (_at < _text.size() && line.size() < kLineBytes) {
            if (_text[_at] == '\r' && _at + 1 < _text.size() && _text[_at + 1] == '\n')
                ++_at;
            line += _text[_at++];
            if (line.back() == '\n')
                break;
        }
        return !line.empty();
    }

    // A seek to before the start fails, and leaves the place as it was.
    void back(size_t bytes) {
        if (bytes <= _at)
            _at -= bytes;
    }

private:
    std::string_view _text;
    size_t _at = 0;
};

// A line as the program keeps it: copied up to its first NUL (0x5e1d10).
std::string kept(const std::string &line) {
    return line.substr(0, line.find('\0'));
}

} // namespace

GameIni::GameIni(std::string_view text) {
    // A line starting '[' starts a section, which takes the lines up to the
    // next such line (0x5e7453); every other line the outer loop reads
    // starts a section of its own, which takes no lines (0x5e73e0,
    // 0x5e742d).
    IniFile file(text);
    std::string line;
    bool more = file.readLine(line);
    while (more) {
        Section &section = _sections.emplace_back();
        section.line = kept(line);
        if (line[0] == '[') {
            while (file.readLine(line)) {
                if (line[0] == '[') {
                    // Gone back over by its length to a NUL and one more,
                    // which is the whole line when it ends CRLF, and read
                    // again (0x5e74bd to 0x5e74d6). An LF line, one with a
                    // NUL or a piece without its LF lands elsewhere. Where
                    // the program's lands then is a guess: its runtime
                    // promises a text-mode seek only by 0 or to where
                    // ftell was. Always past the section's own line's
                    // start, so the reading ends.
                    file.back(kept(line).size() + 1);
                    break;
                }
                section.lines.push_back(kept(line));
            }
        }
        more = file.readLine(line);
    }
}

std::optional<std::string> GameIni::value(std::string_view section, std::string_view key) const {
    for (const Section &s : _sections) {
        // A line a NUL cuts to nothing names no section here. The program
        // takes its name from the bytes its buffer holds from before
        // (0x5e7563, 0x5e7567).
        if (s.line.empty())
            continue;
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
