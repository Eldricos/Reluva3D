// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's database: the classes DbHdrs/*.h declare (DATACLASS) and the
// CSV tables in Db/ whose rows are objects of them. See
// docs/engines/stlegacy/formats/database.md.

#include "common/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::stlegacy {

/** An ENUM's name and its values' names, in order. */
struct DbEnum {
    std::string name;
    std::vector<std::string> values;
};

/** A member of a class. */
struct DbMember {
    /** Its type's words, a space between each ("char *", "enum Kind", "LDynArray < const char * >"). */
    std::string type;
    std::string name;
    /** Marked USER: the program's own, with no column in a table. */
    bool user = false;
};

/** A DATACLASS. */
struct DbClass {
    std::string name;
    /** The class DATACLASS_INHERIT names; empty for none. */
    std::string parent;
    std::vector<DbMember> members;

    /** How many columns a table of it has: the row's name, then each member but the USER ones. */
    size_t columns() const;
};

/** What a header declares. */
struct DbHeader {
    std::vector<DbEnum> enums;
    std::vector<DbClass> classes;
    /** Its `#include`s' names; the program has none of the files they name. */
    std::vector<std::string> includes;
};

/**
 * Reads a class header as LHandParserChdr does: `ENUM name { a, b, };`,
 * `DATACLASS(name)` or `DATACLASS_INHERIT(name, parent)` to `ENDCLASS`,
 * its members `[USER] type name;`. Preprocessor lines are passed over but
 * for the names `#include` gives.
 * @return An error, with its line, for what isn't one of those.
 */
Error parseDbHeader(std::string_view data, DbHeader &out);

/** A row of a table: its name, then its fields, each without the spaces around it. */
struct DbRow {
    std::string name;
    std::vector<std::string> fields;
    int line = 0;
};

/** A table: its rows, in the file's order. */
struct DbTable {
    std::vector<DbRow> rows;
};

/**
 * Reads a table: a row a line, its fields between commas. A line starting
 * `//` is a comment, the header row among them; a blank line is passed
 * over. Quotes are kept as any other character: none of the game's tables
 * has one.
 */
DbTable parseDbTable(std::string_view data);

/**
 * Whether a field is a value of a member's type: a number for `float` and
 * `int`, `true`, `false`, `0` or `1` for `bool`, for `enum` one of its
 * ENUM's names or what follows the last `_` of one (a table gives
 * `kKind_Value` as `Value`), anything for the rest. An empty field is taken to fit any
 * type, its member left as it was.
 */
bool dbFieldFits(std::string_view field, const DbMember &member, const std::vector<DbEnum> &enums);

} // namespace reluva::stlegacy
