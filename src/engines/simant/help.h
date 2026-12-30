// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "graphics/draw.h"
#include "graphics/help_viewer.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace reluva {

class System;

namespace simant {

/** The game's help, SIMANT.HLP, over its picture (docs/engines/simant/systems/help.md). */
class Help {
public:
    /** What the program asks WinHelp for. */
    enum Command : uint16_t { kContext = 1, kQuit = 2, kContents = 3 };

    /**
     * Opens it at a topic; the file is read the first time.
     * @param number The topic's, for kContext.
     */
    Error open(const std::filesystem::path &file, uint16_t command, uint32_t number);
    /**
     * Shows it until the player closes it, or leaves.
     * @param game The picture behind it, of the format and size the system shows.
     * @param pointer Where the mouse is.
     * @param leave Asked when the player closes the window; true if they do leave.
     * @return Where the mouse is then.
     */
    Point read(System &system, const Surface &game, Point pointer,
               const std::function<bool(const Event &event)> &leave);

    /** A translation's words in place of the help's English, by their keys (common/help_translation.h). */
    void setWords(std::map<std::string, std::string, std::less<>> words) { _viewer.setWords(std::move(words)); }

private:
    HelpViewer _viewer;
};

/** A topic's title without the number the file has after it: "Map Window (id=0x102)". */
std::string titleWithoutNumber(const std::string &title);

} // namespace simant

} // namespace reluva
