// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::surfacethunder {

/**
 * A `.mgText` file's lines, each with the number the game asks for it by:
 * docs/engines/surfacethunder/formats/mgtext.md.
 */
struct TextFile {
    /** In the file's order; the text as stored, Windows-1252, its line breaks kept. */
    std::vector<std::pair<uint32_t, std::string>> lines;
};

/** Reads a `.mgText` file; fails if it's cut short or a line runs past its end. */
Error parseText(const std::vector<uint8_t> &bytes, TextFile &out);

} // namespace reluva::surfacethunder
