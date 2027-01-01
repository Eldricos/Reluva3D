// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/lingo/value.h"

#include <string>
#include <vector>

namespace reluva::director {

/** Commands and functions a movie's scripts have beyond Lingo's own: an Xtra's. */
class ScriptLibrary {
public:
    virtual ~ScriptLibrary() = default;

    /** Does one, its name in lower case. False if it has none of the name. */
    virtual bool call(const std::string &name, std::vector<Value> &arguments, Value &result) = 0;
    /** What the player is to be told, once, after a call; empty for nothing. */
    virtual std::string takeNotice() { return {}; }
};

} // namespace reluva::director
