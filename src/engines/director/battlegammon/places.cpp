// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/battlegammon/places.h"

#include "common/stream.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace reluva::director::battlegammon {

namespace {

/** The places of the line of a name; false if it isn't there or has fewer than 15. */
bool readPile(const std::string &text, const std::string &name, Pile &out) {
    // The name begins its line, and has spaces or the colon after it.
    size_t at = text.find(name);
    while (at != std::string::npos) {
        const char after = at + name.size() < text.size() ? text[at + name.size()] : '\0';
        if ((at == 0 || text[at - 1] == '\n') && (after == ' ' || after == ':'))
            break;
        at = text.find(name, at + 1);
    }
    if (at == std::string::npos)
        return false;
    const size_t end = std::min(text.find('\n', at), text.size());
    for (Point &place : out) {
        at = text.find('(', at);
        const size_t comma = at < end ? text.find(',', at) : end;
        if (comma >= end)
            return false;
        place.x = std::atoi(text.c_str() + at + 1);
        place.y = std::atoi(text.c_str() + comma + 1);
        at = comma;
    }
    return true;
}

} // namespace

Error readPlaces(const std::filesystem::path &file, Places &out) {
    std::vector<uint8_t> bytes;
    if (!readFile(file, bytes))
        return Error::fail("can't be read");
    const std::string text(bytes.begin(), bytes.end());
    bool whole = true;
    for (size_t i = 0; i < out.points.size(); ++i)
        whole = whole && readPile(text, "Line" + std::to_string(i + 1), out.points[i]);
    whole = whole && readPile(text, "hBlack", out.home[0]) && readPile(text, "hWhite", out.home[1]) &&
            readPile(text, "bBlack", out.bar[0]) && readPile(text, "bWhite", out.bar[1]);
    return whole ? Error::success() : Error::fail("hasn't a place for every piece");
}

} // namespace reluva::director::battlegammon
