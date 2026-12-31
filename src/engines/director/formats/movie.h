// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/director/formats/cast.h"
#include "engines/director/formats/score.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::director {

/** The stage a movie asks for. */
struct Stage {
    int width = 0;
    int height = 0;
    uint8_t color = 0; ///< by its number in the movie's palette
};

/** A movie: its score, its labels, and its casts, its own and those it links. */
class Movie {
public:
    /** Reads the movie, and the casts it links from the same folder. */
    Error open(const std::filesystem::path &file);

    const Stage &stage() const { return _stage; }
    const Score &score() const { return _score; }
    Score &score() { return _score; }
    const std::vector<Label> &labels() const { return _labels; }

    /** The casts, by their numbers less 1: the first is the movie's own. */
    struct LinkedCast {
        std::string name;
        std::filesystem::path file;
        std::unique_ptr<Cast> cast;
    };
    const std::vector<LinkedCast> &casts() const { return _casts; }

    /** Where a member is; both null if there's no such cast or member. */
    struct Found {
        const Cast *cast = nullptr;
        const Member *member = nullptr;
    };
    /** @param own For what a film loop shows, the loop's own cast: its -1 is that, and from 0 those that cast links. */
    Found find(MemberRef what, const Cast *own = nullptr) const;

private:
    Error openLinked(const std::filesystem::path &file);
    void linkCasts();

    Stage _stage;
    Score _score;
    std::vector<Label> _labels;
    std::vector<LinkedCast> _casts;
    std::map<const Cast *, std::vector<const Cast *>> _linked; // what each cast links; null for one the movie doesn't
};

} // namespace reluva::director
