// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <memory>
#include <string>

namespace reluva::tilepuzzle {

/**
 * Shows a whole level as it stands, until a key, a button or a click.
 * @param about What's said below it; empty for how many gems there are to find.
 */
std::unique_ptr<Screen> makeMapScreen(const World &world, std::string title, std::string about = {});

} // namespace reluva::tilepuzzle
