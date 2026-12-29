// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <filesystem>
#include <functional>
#include <string_view>

namespace reluva::x86 {
class Win32Process;
}

namespace reluva {
class System;
}

namespace reluva::yahtzee {

/** The Save and Load dialog's own words, Reluva's, for a translation's table. */
inline constexpr std::array<std::string_view, 11> kFileDialogText = {"Save Game",
                                                                     "Load Game",
                                                                     "No saved games",
                                                                     "File name",
                                                                     "Cancel",
                                                                     "Replace",
                                                                     "Save",
                                                                     "Load",
                                                                     "Enter a valid filename.",
                                                                     "Choose an existing saved game.",
                                                                     "A save with this name already exists."};

/**
 * Registers the retail driver's drawing contexts and returns a presenter for titled OK dialogs when interactive.
 * @param say Gives a line of Reluva's own (kFileDialogText) as it's shown, in UTF-8: a translation's.
 */
std::function<void(std::string_view, std::string_view)>
addGdiSupport(x86::Win32Process &process, std::function<void(const Surface &)> present,
              std::array<int, 2> &canvasOrigin, System *system, const std::filesystem::path &saves,
              const std::function<void()> &stop, const std::function<std::string(std::string_view)> &say);

} // namespace reluva::yahtzee
