// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/formats/font.h"
#include "engines/jedi/formats/lists.h"
#include "engines/jedi/game_files.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::jedi {

/** The words at the top of the screen in a mission (TEXT.MSG). */
class MissionWords {
public:
    Error open(const GameFiles &files);
    /** Shows a message, unless one that matters more is there. @param clock In ticks. */
    void show(int number, uint32_t clock);
    /** Shows some words, over any message, and till any other comes (0x1b825). */
    void show(std::string words, uint32_t clock);
    /** Draws what is shown now, if anything. */
    /** @param scale How large each of their pixels is. */
    void draw(Surface &screen, int scale, uint32_t clock);
    /** Writes some words where they're told to be, for one frame. */
    void write(Surface &screen, int scale, int left, int y, std::string_view words) const;

private:
    static constexpr int kLeastPriority = 9;

    std::vector<Message> _messages;
    Font _font;
    std::optional<Message> _shown;
    uint32_t _until = 0;
};

} // namespace reluva::jedi
