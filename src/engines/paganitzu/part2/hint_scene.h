// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/render/painter.h"
#include "engines/paganitzu/ui/console.h"

#include <random>

namespace reluva::paganitzu::part2 {

/**
 * What Al is told where he finds a room's hint, by a face that fills the
 * screen (docs/engines/paganitzu/systems/room-events.md#part-2s-hints).
 */
void showHint(Painter &painter, Console &console, std::mt19937 &random, int room);

} // namespace reluva::paganitzu::part2
