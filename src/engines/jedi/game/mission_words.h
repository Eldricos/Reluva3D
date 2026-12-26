// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/formats/font.h"
#include "engines/jedi/formats/lists.h"
#include "engines/jedi/game_files.h"

#include <cstdint>
#include <vector>

namespace reluva::jedi {

/** The words at the top of the screen in a mission (TEXT.MSG). */
class MissionWords {
public:
    Error open(const GameFiles &files);
    /** Shows a message, unless one that matters more is there. @param clock In ticks. */
    void show(int number, uint32_t clock);
    /** Draws what is shown now, if anything. */
    void draw(Surface &screen, uint32_t clock);

private:
    static constexpr int kLeastPriority = 9;

    std::vector<Message> _messages;
    Font _font;
    const Message *_shown = nullptr;
    uint32_t _until = 0;
};

} // namespace reluva::jedi
