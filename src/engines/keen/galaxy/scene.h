// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/galaxy/page.h"

namespace reluva::keen::galaxy {

struct World;

/** Draws what the view of a level shows: its tiles, and what's over them. */
void drawLevel(const World &world, Page &page);

} // namespace reluva::keen::galaxy
