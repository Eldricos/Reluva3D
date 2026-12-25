// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Wheel of Fortune folder made up for tests: files as the game's are laid
// out (docs/engines/wof/formats/), with contents of our own.

#include "engines/wof/game/flow.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::test {

using Bytes = std::vector<uint8_t>;

/** Where the made-up program's data segment is in its file. */
constexpr size_t kWofData = 32 + 0x1ef30;
/** What its puzzles' rows are XORed with. */
constexpr std::array<uint8_t, 4> kWofKeys = {0x11, 0x22, 0x33, 0x44};

/** MENU.EXE, not packed. */
Bytes wofProgram();
/** `count` pictures of a width and height in pixels: each one's pixels are its number's low two bits. */
Bytes wofPictures(int count, int width, int height);
/** GIRL.DAT: 20 pictures of 4x2, but the last, of 8x1; each of her number's low two bits, masks clear on the left. */
Bytes wofHostess();
/** ANSWERS.DAT: eight puzzles, the second game's four marked as played. */
Bytes wofPuzzles();
/** Writes a file. */
void writeBytes(const std::filesystem::path &path, const Bytes &bytes);

/** Makes the folder, with the six files the game needs. */
void makeWof(const std::filesystem::path &dir);

/** Writes what's heard: . ! x * T for a tick, a ding, a turn lost, a round solved and the title, - for silence. */
wof::Sounds soundsTo(std::string &heard);

} // namespace reluva::test
