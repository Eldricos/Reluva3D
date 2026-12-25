// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <memory>

namespace reluva::tilepuzzle {

/** Tells a story over the screen that asks, page by page, and goes away at its end. */
std::unique_ptr<Screen> makeStoryScreen(const Story &story);

} // namespace reluva::tilepuzzle
