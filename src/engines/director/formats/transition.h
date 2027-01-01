// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>

namespace reluva::director {

/** Dissolve, patterns: the only kind known to be used from a score. */
constexpr int kDissolvePatterns = 26;

/** How one frame turns into the next (docs/engines/director/formats/cast-members.md#transitions). */
struct Transition {
    int kind = 0; ///< as Lingo's puppetTransition numbers them
    int milliseconds = 0;
    int chunk = 0; ///< how coarse it is
};

/** Reads one from the member's own part. */
Error readTransition(std::span<const uint8_t> details, Transition &out);

} // namespace reluva::director
