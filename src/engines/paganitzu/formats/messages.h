// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::paganitzu {

/** One line of the game's text (docs/engines/paganitzu/formats/messages.md). */
struct MessageLine {
    std::string text; ///< In the characters Font has glyphs for.
    int x = 0;        ///< Of the pen, in pixels on the screen of 320x200.
    int y = 0;
    int egaColor = 0;
    int cgaColor = 0;
    bool last = false; ///< Else the line after it belongs to it too.
};

/** Every line of a part's text; the game asks for them by number, from 1. */
class Messages {
public:
    /** Fails for a file that's cut short or has a line without its place. */
    Error read(std::span<const uint8_t> file);
    const std::vector<MessageLine> &lines() const { return _lines; }
    /** The lines from `number` to the last of that message; none for a number there isn't. */
    std::span<const MessageLine> message(size_t number) const;

private:
    std::vector<MessageLine> _lines;
};

} // namespace reluva::paganitzu
