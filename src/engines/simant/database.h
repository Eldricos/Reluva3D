// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

// SimAnt's databases (SHARED, WINGANT, MWINNT and SOUND), each an index
// (.NDX) and its records (.DAT), as the program reads them (T50): the
// records are the Macintosh game's resources, some packed. Read from the
// program; see docs/engines/simant/systems/translation.md.

namespace reluva::simant {

/** One of a database's records. */
struct DatabaseRecord {
    uint16_t id = 0;
    uint8_t kind = 0;          ///< what it is: 4 a list of strings, 6 the menus, 10 a text...
    uint8_t flags = 0;         ///< as the index has them; bit 0: packed in the file
    std::vector<uint8_t> data; ///< unpacked
    bool operator==(const DatabaseRecord &) const = default;
};

/** Kinds of record that hold the game's text. */
inline constexpr uint8_t kStringList = 4;
inline constexpr uint8_t kMenus = 6;
inline constexpr uint8_t kText = 10;

/** A database's records, in its index's order, each unpacked. Fails for a file cut short or a record that won't unpack. */
Error readDatabase(const std::vector<uint8_t> &index, const std::vector<uint8_t> &data,
                   std::vector<DatabaseRecord> &out);

/**
 * The index and records of a database of `records`, which the program
 * reads as readDatabase does: each packed one packed again, as literals.
 */
void writeDatabase(const std::vector<DatabaseRecord> &records, std::vector<uint8_t> &index, std::vector<uint8_t> &data);

/** The strings of a list (kStringList): a count, then each a length's byte and its bytes. */
Error readStringList(const std::vector<uint8_t> &record, std::vector<std::string> &out);
/** The list with `strings` in place of its own, as many; what follows them kept. Fails past 255 bytes a string. */
Error writeStringList(const std::vector<uint8_t> &record, const std::vector<std::string> &strings,
                      std::vector<uint8_t> &out);

/** A text's words (kText): up to its 0. */
std::string readText(const std::vector<uint8_t> &record);
/** The text with `words` in place of its own; what follows its 0 kept. */
std::vector<uint8_t> writeText(const std::vector<uint8_t> &record, const std::string &words);

/**
 * The menus' items (kMenus), in order: each menu's name, then its items,
 * "---" a line between them. Fails where the table of where they are
 * doesn't lead from one to the next.
 */
Error readMenus(const std::vector<uint8_t> &record, std::vector<std::string> &out);
/** The menus with `items` in place of theirs, as many, and the table of where they are made again. */
Error writeMenus(const std::vector<uint8_t> &record, const std::vector<std::string> &items, std::vector<uint8_t> &out);

} // namespace reluva::simant
