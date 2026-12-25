// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Made-up data in the Commander Keen games' formats: whole games of it, with
// nothing of the games' in them.

#pragma once

#include "engines/keen/picture.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <initializer_list>
#include <string>
#include <vector>

namespace reluva::keen::test {

using Bytes = std::vector<uint8_t>;

/** Numbers and text put after `bytes`. */
///@{
void add16(Bytes &bytes, int value);
void add32(Bytes &bytes, size_t value);
void add(Bytes &bytes, const Bytes &more);
/** With zeros after it up to `size`. */
void addName(Bytes &bytes, const std::string &name, size_t size);
///@}
/** `more` put over `bytes` at `at`. */
void put(Bytes &bytes, size_t at, const Bytes &more);
/** The words' bytes. */
Bytes fromWords(const std::vector<uint16_t> &words);
/** The text's bytes. */
Bytes fromText(const std::string &text);

/** A picture whose colours change from pixel to pixel, `first` its first, and which is see-through at its corners. */
Picture makePicture(int width, int height, int first, bool masked = false);
/** A picture in planes, its mask among them where it's said to be. */
Bytes toPlanes(const Picture &picture, Mask mask);

/** Words packed as rlew.h unpacks them. */
Bytes packRlew(const std::vector<uint16_t> &words, uint16_t mark);
/** Bytes packed as lzw.h unpacks them, though made no shorter. */
Bytes packLzw(const Bytes &bytes);

/** Text screen of one letter, as BSAVE writes it. */
Bytes makeDosScreen(char letter);

/** A dictionary that spells each byte as its 8 bits, top first; and bytes packed by it. */
///@{
Bytes makeDictionary();
Bytes packWithDictionary(const Bytes &bytes);
///@}

/** A level file of episodes 1 to 3: `tiles` and `objects` row by row. */
Bytes makeLevel(int width, const std::vector<uint16_t> &tiles, const std::vector<uint16_t> &objects);

/** The same from drawings: each character's code is its tile, but those in `objects` start something in the air. */
Bytes makeLevel(const std::vector<std::string> &rows, const std::map<char, uint16_t> &objects);

/** One of episodes 1 to 3's whole games as makeVorticons() has it, but with levels, tiles and pictures enough to play. */
void makePlayable(const std::filesystem::path &dir, int episode);

/** The same of episode 4 or 5: a map, two levels of it, one with something deadly, and a demo. */
void makePlayableGalaxy(const std::filesystem::path &dir, int episode);

/** One of episodes 1 to 3's whole games, or 4 or 5's, in `dir`. */
///@{
void makeVorticons(const std::filesystem::path &dir, int episode);
void makeGalaxy(const std::filesystem::path &dir, int episode);
///@}

} // namespace reluva::keen::test
