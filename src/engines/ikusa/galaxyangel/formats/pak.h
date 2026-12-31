// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

// Galaxy Angel's archives, gadat000 to gadat042
// (docs/engines/ikusa/games/galaxyangel/formats/archives.md).

namespace reluva::ikusa::galaxyangel {

/** The number the game makes of a name's bytes, as they are: a table's sections and keys are found by it. */
uint32_t nameHash(std::string_view name);
/** The same of the name in lower case: an archive's entries are found by it. */
uint32_t entryId(std::string_view name);

/** An archive's index, and its entries read from its volumes as they're asked for. */
class Pak {
public:
    struct Entry {
        uint32_t id = 0;
        uint32_t volume = 0;
        uint32_t offset = 0; ///< in the volume
        uint32_t size = 0;   ///< there: packed, if it's packed
    };

    /** Reads an index; its volumes are beside it, .p00 on. Fails for another file of that ending, as the movies are. */
    Error open(const std::filesystem::path &index);

    /** In order of their ids. */
    const std::vector<Entry> &entries() const { return _entries; }
    /** Null if it isn't there. */
    ///@{
    const Entry *find(uint32_t id) const;
    const Entry *find(std::string_view name) const { return find(entryId(name)); }
    ///@}
    /** An entry's contents, unpacked and checked if it's packed. */
    Error read(const Entry &entry, std::vector<uint8_t> &out) const;

private:
    std::filesystem::path _index;
    std::vector<Entry> _entries;
};

} // namespace reluva::ikusa::galaxyangel
