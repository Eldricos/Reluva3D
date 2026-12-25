// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Runs of words packed as a mark, a count and the word: every episode's
// levels. See docs/engines/keen/formats/vorticons-levels.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::keen {

/**
 * Unpacks `words` words.
 * @param mark The word that starts a run.
 * @param used How many bytes of `packed` they took.
 */
Error unpackRlew(std::span<const uint8_t> packed, uint16_t mark, size_t words, std::vector<uint16_t> &out,
                 size_t &used);

/** Packs some the way the games do: a run of four or more, or of the mark, as one. */
std::vector<uint8_t> packRlew(std::span<const uint16_t> words, uint16_t mark);

} // namespace reluva::keen
