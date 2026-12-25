// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey::kotor {

/**
 * `swkotor.ini`'s text read as the program reads it, with its own reader
 * rather than Windows' (0x5e72e0); see
 * docs/engines/odyssey/games/kotor/formats/resources.md#aliases.
 *
 * Section and key names match with their case kept. Only the first
 * section of a name is searched, and in it the first line whose text
 * before its first `=` is the key, with no spaces trimmed.
 */
class GameIni {
public:
    /** No sections: every key is missing. */
    GameIni() = default;
    /**
     * The file's text, line ends LF or CRLF; the reader keeps what it
     * needs.
     */
    explicit GameIni(std::string_view text);

    /**
     * A key's value: everything after the line's first `=`, its line feed
     * cut; "" for `Key=`.
     * @return nullopt if the section or the key isn't there.
     */
    std::optional<std::string> value(std::string_view section, std::string_view key) const;

private:
    // A line the reader started a section with, and the lines it took
    // into it: those up to the next line starting `[`. A line that
    // doesn't start with `[` makes a section too, with no lines.
    struct Section {
        std::string line;
        std::vector<std::string> lines;
    };

    std::vector<Section> _sections;
};

} // namespace reluva::odyssey::kotor
