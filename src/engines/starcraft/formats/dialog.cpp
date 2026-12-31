// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/formats/dialog.h"

#include "common/bytes.h"

#include <algorithm>
#include <set>

namespace reluva::starcraft {

namespace {

constexpr size_t kPartSize = 86;
constexpr size_t kMovieSize = 30;

/** The text at an offset, up to its 0; an offset of 0 is for none. */
bool readText(std::span<const uint8_t> data, uint32_t at, std::string &out) {
    if (at == 0)
        return true;
    if (at >= data.size())
        return false;
    const std::span<const uint8_t> rest = data.subspan(at);
    const auto end = std::ranges::find(rest, uint8_t{0});
    out.assign(rest.begin(), end);
    return end != rest.end();
}

} // namespace

Error Dialog::open(std::span<const uint8_t> data) {
    parts.clear();
    std::set<uint32_t> visited; // a damaged list could go round for ever
    uint32_t at = 0;
    do {
        if (at + uint64_t{kPartSize} > data.size() || !visited.insert(at).second)
            return Error::fail("its list of parts is damaged");
        const uint8_t *p = &data[at];
        Part part;
        part.place = {int16_t(readLE16(p + 4)), int16_t(readLE16(p + 6)), int16_t(readLE16(p + 8)),
                      int16_t(readLE16(p + 10))};
        part.flags = readLE32(p + 24);
        part.id = int16_t(readLE16(p + 32));
        part.kind = readLE16(p + 34);
        if (part.kind >= kKinds || (part.kind == kDialog) != parts.empty())
            return Error::fail("it has a part of an unknown kind");
        if (!readText(data, readLE32(p + 20), part.text))
            return Error::fail("a text is cut short");
        uint32_t movie = part.kind == kMovieButton ? readLE32(p + 66) : 0;
        while (movie != 0) {
            if (movie + uint64_t{kMovieSize} > data.size() || !visited.insert(movie).second)
                return Error::fail("a button's list of movies is damaged");
            const uint8_t *m = &data[movie];
            Movie read;
            read.flags = readLE16(m + 4);
            read.x = int16_t(readLE16(m + 18));
            read.y = int16_t(readLE16(m + 20));
            if (!readText(data, readLE32(m + 10), read.file))
                return Error::fail("a movie's name is cut short");
            part.movies.push_back(read);
            movie = readLE32(m);
        }
        at = part.kind == kDialog ? readLE32(p + 66) : readLE32(p);
        parts.push_back(part);
    } while (at != 0);
    return Error::success();
}

} // namespace reluva::starcraft
