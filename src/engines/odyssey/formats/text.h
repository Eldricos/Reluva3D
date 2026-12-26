// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The Odyssey formats as text, one way for reluva-tool's commands and the
// data viewer's text page alike.

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/formats/two_da.h"

#include <string>
#include <string_view>

namespace reluva::odyssey {

/** A cell or a string on one line: its tabs, line ends and backslashes escaped. */
std::string escaped(std::string_view s);

/**
 * A GFF file's tree as `reluva-tool odyssey gff` prints it: its kind and
 * version, then each field's label, type and value, indented.
 */
std::string gffText(const GFF &gff);

/**
 * A table as `reluva-tool odyssey 2da` prints it, tab-separated: the column
 * labels, then each row's label and cells.
 */
std::string twoDAText(const TwoDA &table);

/** A string's entry on a line, as `reluva-tool odyssey tlk` prints it. */
std::string talkEntryText(const std::string &strref, const TalkTable::Entry &entry);

} // namespace reluva::odyssey
