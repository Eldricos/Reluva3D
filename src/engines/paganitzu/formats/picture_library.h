// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::paganitzu {

/**
 * A library of PCX pictures, as Genus's pcxLib made them
 * (docs/engines/paganitzu/formats/picture-libraries.md): the title's, the story's and
 * the ending's.
 */
class PictureLibrary {
public:
    struct Entry {
        std::string name; ///< "SKULLE.PCC".
        size_t offset = 0;
        size_t size = 0;
    };

    /** Reads the directory; fails unless its entries fill the file. */
    Error open(std::vector<uint8_t> file);
    const std::vector<Entry> &entries() const { return _entries; }
    /** The entry of that name, in any case; null when there is none. */
    const Entry *find(std::string_view name) const;
    /** The picture in the display's colours (CLUT8): 16 for EGA, 4 for CGA. */
    Error read(const Entry &entry, Surface &out) const;
    /** Whether the picture is one for CGA. */
    bool isCga(const Entry &entry) const;

private:
    std::vector<uint8_t> _file;
    std::vector<Entry> _entries;
};

} // namespace reluva::paganitzu
