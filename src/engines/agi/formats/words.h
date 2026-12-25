// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::agi {

/** A word the player can type. Words that mean the same are in one group, which scripts know them by. */
struct Word {
    std::string text;
    uint16_t group = 0;
};

/** The file the words are in. */
constexpr const char *kWordsName = "words.tok";

/**
 * Reads `words.tok`, in the file's order: alphabetical.
 * @param size When given, how many of the file's bytes were read.
 * @return An error if a part of it is past its end.
 */
Error parseWords(std::span<const uint8_t> file, std::vector<Word> &out, size_t *size = nullptr);

} // namespace reluva::agi
