// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/formats/movie_file.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace reluva::director {

/** What a member is, by its number in the file. */
enum class MemberKind : uint32_t {
    kBitmap = 1,
    kFilmLoop = 2,
    kField = 3,
    kSound = 6,
    kDigitalVideo = 10,
    kScript = 11,
    kTransition = 14,
};

/** What a kind is called; "kind 5" for one that isn't read. */
std::string kindName(MemberKind kind);

/** One member of a cast (docs/engines/director/formats/cast-members.md). */
struct Member {
    int number = 0;
    uint32_t chunk = 0; ///< its `CASt`, by which its media is found
    MemberKind kind = MemberKind::kBitmap;
    std::string name;
    uint32_t script = 0;          ///< its script's number in the file; 0 for none
    std::vector<uint8_t> details; ///< the part that depends on the kind
    std::string outside;          ///< a digital video's file, by its name alone
};

/** The cast in a file: a movie's own, or one that movies link. */
class Cast {
public:
    /** Reads the file and what its members are, not their media. */
    Error open(const std::filesystem::path &file);

    const MovieFile &file() const { return _file; }
    /** In the order of their numbers, which have gaps. */
    const std::vector<Member> &members() const { return _members; }
    /** The member of a number; null if there's none. */
    const Member *find(int number) const;
    /** The other casts its film loops take members from, as their files' paths were for its author. */
    const std::vector<std::string> &linked() const { return _linked; }
    /** A member's chunk of a name ("BITD"), empty if it has none. */
    std::span<const uint8_t> media(const Member &member, const std::string &name) const {
        return _file.data(_file.belonging(member.chunk, name));
    }

private:
    MovieFile _file;
    std::vector<Member> _members;
    std::vector<std::string> _linked;
};

} // namespace reluva::director
