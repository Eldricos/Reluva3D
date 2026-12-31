// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::hasbroclassic {

// The texts in Data/: docs/engines/hasbroclassic/games/classiccard/formats/eng.md.

/** A text's lines (.eng, Credits.dat), blank ones too, up to the '~' that ends it. */
std::vector<std::string> readTextLines(std::string_view text);

/** The sound a character makes with an expression. */
struct CharacterSound {
    int character = 0;  // from 1
    int expression = 0; // from 1
    int sound = 0;      // from 1, by the entries of classic.ds
};
/** Reads charsound.dat; a line that isn't three numbers in their ranges is passed over, as the program does. */
std::vector<CharacterSound> readCharacterSounds(std::string_view text);

} // namespace reluva::hasbroclassic
