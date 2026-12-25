// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::paganitzu {

/**
 * The memory in a file BASIC's BSAVE wrote
 * (docs/engines/paganitzu/formats/bsave.md); fails when it isn't one, or is
 * cut short.
 */
Error readBsave(std::span<const uint8_t> file, std::vector<uint8_t> &out);

} // namespace reluva::paganitzu
