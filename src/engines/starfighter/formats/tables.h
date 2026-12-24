// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::starfighter {

/**
 * The `name = value` text of scenes (.scene), flight models (.flt), fonts
 * (.font) and packfiles' settings (.info), in its order, with the comments
 * left out (docs/engines/starfighter/formats/text.md).
 */
struct Settings {
    std::vector<std::pair<std::string, std::string>> values;
    /** The last value of that name, in any case; empty for none. */
    std::string value(std::string_view name) const;
};
/** Fails with the line that has no `=`. */
Error readSettings(std::string_view text, Settings &out);

/** What a .catalog says of each sound and line of speech. */
struct CatalogItem {
    std::string id;
    std::string text;  ///< in Windows-1252, as the file has it
    std::string sound; ///< a sound's name, without its ending; empty for none
    bool pausable = false;
    int priority = 0;
    int loops = 0; ///< times it's played; 0 for on and on
    int volume = 0;
    int volumeKind = 0;
    int balance = 0;
    bool streamed = false; ///< in Streams, not a packfile
    bool queued = false;
    float timeout = 0;
};
/** Fails if a line hasn't its columns. */
Error readCatalog(std::string_view text, std::vector<CatalogItem> &out);

/** A font's letters, each a piece of one of its pictures. */
struct Font {
    struct Letter {
        int code = 0; ///< in Windows-1252
        size_t picture = 0;
        int before = 0; ///< pixels left empty before it, its own, and after
        int width = 0;
        int after = 0;
        float left = 0; ///< its place on the picture, of 1
        float top = 0;
        float right = 0;
        float bottom = 0;
    };
    int height = 0;
    std::vector<std::string> pictures;
    std::vector<Letter> letters;
};
Error readFont(std::string_view text, Font &out);

} // namespace reluva::starfighter
