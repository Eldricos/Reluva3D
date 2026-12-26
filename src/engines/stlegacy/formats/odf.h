// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Object definitions (ODF): `key = value` lines and `#include` lines, as
// the program's ParameterDB reads them; also the interface's misc/gui_*.cfg.
// See docs/engines/stlegacy/formats/odf.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reluva::stlegacy {

/** One record: a key, lowercased, and its value as the file has it. */
struct OdfRecord {
    std::string key;
    /**
     * From the first character after the `=` that isn't a space or tab to
     * the line's end, a CR there kept, and each continuation line joined
     * with a space where its LF was.
     */
    std::string value;
};

/** A file in ODF syntax, read as the program reads a loose one (0x62e100). */
struct OdfFile {
    /** In the file's order; a key may come more than once. */
    std::vector<OdfRecord> records;
    /** The names its `#include` lines give, in order. */
    std::vector<std::string> includes;
    /**
     * The file as reading leaves it, as db.pak holds it: each key
     * lowercased and ended with a NUL, each LF a NUL or, before a
     * continuation, a space; a NUL added at the end.
     */
    std::string text;
    /** Each record's key and value, as offsets into `text`. */
    std::vector<std::pair<uint32_t, uint32_t>> offsets;
};

/**
 * Reads a file in ODF syntax. Lines split on LF; a line that starts with a
 * space or tab continues the one before. A line starting `#include` names a
 * file in quotes; any other with an `=` is a record, keyed by what comes
 * before its first `=`. Nothing is a comment: a `//` line with an `=` is a
 * record too. A NUL in the file ends it, as the program sees it.
 * @return An error only for an `#include` with no name in quotes after it,
 *         where the program would fault.
 */
Error parseOdf(std::string_view data, OdfFile &out);

/**
 * An object's records once its includes are read: the first of each key
 * kept, as the program's table refuses a key it has (0x62c330), so a file's
 * own record wins over its includes', and an earlier include's over a
 * later's.
 */
class OdfTable {
public:
    /** Adds a record; false, and nothing changed, when its key is there already. */
    bool add(std::string_view key, std::string_view value);
    /** A key's value, the key lowercased first (0x62c490); null when there's none. */
    const std::string *find(std::string_view key) const;
    /** The records kept, in the order they came. */
    const std::vector<OdfRecord> &records() const { return _records; }

private:
    std::vector<OdfRecord> _records;
    std::unordered_map<std::string, size_t> _byKey; // lowercased key -> _records index
};

/**
 * A value read as the program's getters read it. Each starts at the
 * value's start, so a value ending in a `//` comment reads as its number.
 */
///@{
/** As the C library's atoi (0x62c510): white space, a sign, digits; 0 when there are none. */
int32_t odfInteger(std::string_view value);
/** As atof, taken to a float (0x62c550, 0x62bec0); 0 when there's no number. */
float odfReal(std::string_view value);
/**
 * `true` or `false` in any case, the whole value, else odfInteger's not
 * being 0 (0x62c590). A value with its line's CR is neither word.
 */
bool odfBool(std::string_view value);
/** The text between its first two quotes (0x62c710); nothing when it has no pair. */
std::optional<std::string> odfQuoted(std::string_view value);
/**
 * Up to `count` numbers as sscanf reads "%g,%g,%g" (`commas`, 0x62c610) or
 * "%g%g%g" (0x62c000); `out` past the last read is left as it was.
 * @return How many were read.
 */
int odfReals(std::string_view value, float *out, int count, bool commas);
/** The same for "%d%d%d" and "%d%d" (0x62c050, 0x62c0d0). */
int odfIntegers(std::string_view value, int32_t *out, int count);
///@}

} // namespace reluva::stlegacy
