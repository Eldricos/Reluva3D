// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"

#include <string>
#include <vector>

namespace reluva::xwing {

/** An event at a moment of a run, in seconds from its start. */
struct TimedEvent {
    double at = 0;
    Event event;
};

/** What parseScript() reads, for a command's usage message. */
extern const char *const kScriptHelp;

/**
 * Input as a command's -keys gives it, "<seconds>:<what>,...", as events in
 * the order they come.
 * @return False if it can't be read.
 */
bool parseScript(const std::string &text, std::vector<TimedEvent> &out);

} // namespace reluva::xwing
