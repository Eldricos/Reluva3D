// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/formats/movie.h"
#include "engines/director/formats/script.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::director {

/** A script, which stays there for as long as this does, its movie gone or not. */
struct LoadedScript {
    std::shared_ptr<const ScriptList> list;
    const Script *script = nullptr;

    /** Its handler of a name, in any case; null if it has none. */
    const Handler *handler(const std::string &name) const;
};

/** The scripts of a movie and of the casts it links. */
class MovieScripts {
public:
    Error read(const Movie &movie);

    /** A member's: its own if it is a script, else the one attached to it. Without a script if there's none. */
    LoadedScript of(const Movie &movie, MemberRef member) const;

    /** A handler every script can call. Both are null if none has the name. */
    struct Found {
        LoadedScript from;
        const Handler *handler = nullptr;
    };
    /** The first of a name in the movie scripts, in the order of the casts and of their scripts. */
    Found find(const std::string &name) const;

private:
    std::vector<std::shared_ptr<const ScriptList>> _lists; // one for each cast
};

} // namespace reluva::director
