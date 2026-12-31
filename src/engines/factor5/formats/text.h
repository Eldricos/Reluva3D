// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::factor5 {

/** The languages a text file has, in its order. */
constexpr std::array<const char *, 5> kLanguages = {"English", "German", "French", "Italian", "Spanish"};

/**
 * A `_TXT` file: the game's text in every language, as
 * docs/engines/factor5/games/rogue/formats/txt.md describes.
 */
struct TextTable {
    /** A string: what names it in the game's scripts, and its text, in Windows-1252. */
    struct Entry {
        std::string tag; // English only: the others go by number
        std::string text;
    };
    std::vector<std::vector<Entry>> languages;
};

/** Reads a `_TXT` file. */
Error parseText(std::span<const uint8_t> data, TextTable &out);

/** The key a chain of strings starts with, for the tests that build a file. */
constexpr uint8_t kTextKey = 0xf5;

} // namespace reluva::factor5
