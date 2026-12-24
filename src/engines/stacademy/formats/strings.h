// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::stacademy {

/** Reads a table of strings (`.SDB`; docs/engines/stacademy/formats/sdb.md): what a script says, by number from 0. */
Error readStrings(const uint8_t *data, size_t size, std::vector<std::string> &out);

} // namespace reluva::stacademy
