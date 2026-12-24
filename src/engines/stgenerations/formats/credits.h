// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "common/types.h"

namespace reluva::stgenerations {

/**
 * A record of the credits' table in sgens.exe (0x5401CC): a heading, a
 * name and a style, 1 when more names follow, 3 a section's title, 0 a
 * blank line. Its strings are Windows-1252, at most 199 bytes as read.
 */
struct CreditRecord {
    std::string heading;
    std::string name;
    uint32_t style = 0;
};

/** Which string of a record: its heading or its name. */
enum class CreditField { kHeading, kName };

/**
 * The credits' records of sgens.exe, those up to the first whose style
 * isn't one or whose string can't be read. False if the file isn't that
 * program: its first heading isn't "Producer", unless writeCredits wrote
 * it.
 */
bool readCredits(const std::vector<uint8_t> &exe, std::vector<CreditRecord> &out);

/**
 * sgens.exe with records' strings replaced (by record, from 0, and
 * field): each string written in a section added after the program's
 * last, its record pointing there. The program is only read by Reluva,
 * never run. Fails if it isn't the program readCredits reads, or has no
 * room for a section's header.
 */
Error writeCredits(const std::vector<uint8_t> &exe,
                   const std::map<std::pair<size_t, CreditField>, std::string> &strings, std::vector<uint8_t> &out);

} // namespace reluva::stgenerations
