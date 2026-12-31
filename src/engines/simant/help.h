// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>

namespace reluva::simant {

/**
 * A help topic's title without the number the file has after it: "Map
 * Window (id=0x102)" (docs/engines/simant/systems/help.md).
 */
std::string titleWithoutNumber(const std::string &title);

} // namespace reluva::simant
