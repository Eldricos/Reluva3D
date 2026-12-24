// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::stacademy {

/** One line of a definition: a word, and what follows it. */
struct DefinitionLine {
    std::string key;
    std::vector<std::string> values;
};

/**
 * Reads the text the game defines things in, less its `#` comments and
 * empty lines (docs/engines/stacademy/formats/definitions.md).
 */
///@{
/** Ships, planets and other objects (`.SHP`, `.OBJ`): `Key:value:value`. */
std::vector<DefinitionLine> readObjectDefinition(const uint8_t *data, size_t size);
/** Screens (`.SDF`): words with spaces between. */
std::vector<DefinitionLine> readScreenDefinition(const uint8_t *data, size_t size);
///@}

} // namespace reluva::stacademy
