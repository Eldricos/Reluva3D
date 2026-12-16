// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/mmfw.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::scoobydoo {

/** One of the script file's classes: the kind of object an entry is. */
struct ScriptClass {
    std::string name;        // "LogicStatement", "Sequence", ...
    uint16_t recordSize = 0; // in bytes
};

/** One entry of the script file. */
struct ScriptEntry {
    std::string name;        // "theDigSiteScene"
    uint16_t classIndex = 0; // into ScriptFile::classes()
    uint32_t records = 0;    // how many of its class's records it holds
    uint32_t offset = 0;     // in the file
    uint32_t size = 0;       // in bytes: records × the record size, or more in an animation
};

/**
 * `Mummy.mms`, the game's scripts: an MMFW resource file whose own table
 * names its classes and entries, and gives each entry's class and number
 * of records (docs/engines/scoobydoo/games/jinx/formats/mmfw.md, The
 * scripts' table). An entry is read as raw records; what their fields
 * mean is in docs/engines/scoobydoo/games/jinx/systems/scripts.md.
 */
class ScriptFile {
public:
    /** Opens the file and reads its table, checking it against the entries. */
    Error open(const std::filesystem::path &path);

    const std::vector<ScriptClass> &classes() const { return _classes; }
    const std::vector<ScriptEntry> &entries() const { return _entries; }
    /** The class of entry `index`. */
    const ScriptClass &classOf(size_t index) const { return _classes[_entries[index].classIndex]; }
    /** The index of the entry named `name` (in any case), or -1. */
    int find(const std::string &name) const;
    /**
     * Whether entry `index` is just its records: all are but the
     * animations and one splash screen, which hold more.
     */
    bool wholeRecords(size_t index) const;

    /** Entry `index`'s bytes. */
    Error read(size_t index, std::vector<uint8_t> &out) const { return _file.read(index, out); }

    /**
     * The entry a record's 32-bit field names, or -1: references are
     * minus the entry's number. -1 itself stands for none, so entry 1 is
     * never taken to be named.
     */
    int reference(uint32_t value) const;
    /**
     * The same for a 16-bit field, as the boat puzzle's piles of fish and
     * barrels name the gang's animations: minus the number in 16 bits.
     */
    int reference16(uint16_t value) const { return reference(uint32_t(int32_t(int16_t(value)))); }

private:
    ResourceFile _file;
    std::vector<ScriptClass> _classes;
    std::vector<ScriptEntry> _entries;
};

} // namespace reluva::scoobydoo
