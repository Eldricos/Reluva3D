// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The English Reluva shows in Clue of its own, not the game's: the
// computer players' levels, the network screens' titles and messages. A
// translation pack's table for it is reluva.txt's (T11), each line keyed
// by its English, %1 to %9 standing for what's put in it.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::clue {

/** A line of Reluva's own, and the font of dialogInfo.res it's drawn in. */
struct OwnText {
    const char *english;
    int font;
};

/** Every line of Reluva's own, in the order its table lists them. */
const std::vector<OwnText> &ownText();

/** The name translated lines of Reluva's own are read from, among the game's files. */
constexpr const char *kOwnTextFile = "reluva.txt";

/** reluva.txt as Reluva has it: its English, a line each. */
std::string ownTextFile();

/** `text` with %1 to %9 replaced by `args` (one missing: nothing). */
std::string withArgs(std::string_view text, const std::vector<std::string> &args);

/** What a line made of `pattern` (with its %1 to %9) put in it; none if it isn't one. */
std::optional<std::vector<std::string>> argsOf(std::string_view pattern, std::string_view line);

} // namespace reluva::clue
