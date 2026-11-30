// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <filesystem>
#include <functional>

namespace reluva::x86 {
class Win32Process;
}

namespace reluva {
class System;
}

namespace reluva::yahtzee {

/** Registers the retail driver's drawing contexts and reports changes to the display surface. */
void addGdiSupport(x86::Win32Process &process, std::function<void(const Surface &)> present,
                   std::array<int, 2> &canvasOrigin, System *system, const std::filesystem::path &saves,
                   const std::function<void()> &stop);

} // namespace reluva::yahtzee
