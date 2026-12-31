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

namespace x86 {

/** The help file a hosted 16-bit program shows, over its picture (docs/common/x86/win16-host.md). */
class Win16Help {
public:
    /** What a program asks WinHelp for. */
    enum Command : uint16_t { kContext = 1, kQuit = 2, kContents = 3 };

    /**
     * @param title The help's own, such as "SimAnt Help".
     * @param editTopic Gives a topic's title as it's to be shown; empty for as it is.
     */
    explicit Win16Help(std::string title, std::function<std::string(const std::string &)> editTopic = {});

    /**
     * Opens it at a topic; a file is read once, until another is asked for.
     * @param number The topic's, for kContext.
     */
    Error open(const std::filesystem::path &file, uint16_t command, uint32_t number);
    /**
     * Shows it until the player closes it, or leaves.
     * @param program The picture behind it, of the format and size the system shows: at least 640 x 480.
     * @param pointer Where the mouse is.
     * @param leave Asked when the player closes the window; true if they do leave.
     * @return Where the mouse is then.
     */
    Point read(System &system, const Surface &program, Point pointer,
               const std::function<bool(const Event &event)> &leave);

private:
    std::string _title;
    std::filesystem::path _file; // the one read
    HelpViewer _viewer;
};

} // namespace x86

} // namespace reluva
