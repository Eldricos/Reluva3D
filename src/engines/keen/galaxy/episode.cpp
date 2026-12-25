// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/episode.h"

#include "engines/keen/galaxy/episode4/episode.h"

namespace reluva::keen::galaxy {

const Episode &episodeOf(int /*number*/) {
    return episode4::episode();
}

} // namespace reluva::keen::galaxy
