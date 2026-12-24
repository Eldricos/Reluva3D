// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <memory>

namespace reluva::tilepuzzle {

/** The level editor, on the game's first level not beaten yet. How it's used: docs/engines/tilepuzzle/systems/editor.md. */
std::unique_ptr<Screen> makeEditorScreen(const Context &ctx);

} // namespace reluva::tilepuzzle
