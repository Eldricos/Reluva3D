// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/achievements.h"

#include <set>
#include <string>

namespace reluva::stgenerations {

/** A fair session with the game's own set, for the tools: prints what's earned, and keeps it nowhere. */
class ProgressReport {
public:
    ProgressReport();

    /** The session, which goes with the report. */
    achievements::Session &session() { return _session; }
    /** The ids of those earned. */
    const std::set<std::string> &earned() const { return _earned; }

private:
    std::set<std::string> _earned;
    achievements::UnlockStore _unlocks;
    achievements::Session _session;
};

} // namespace reluva::stgenerations
