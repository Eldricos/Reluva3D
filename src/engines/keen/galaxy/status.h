// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::keen::galaxy {

struct Game;

/** Lets down the window with all that Keen has over the level, until a key's pressed. */
void showStatus(Game &game);

} // namespace reluva::keen::galaxy
