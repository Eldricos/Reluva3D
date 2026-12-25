// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/episode.h"

#include "engines/keen/galaxy/episode4/episode.h"
#include "engines/keen/galaxy/episode5/episode.h"

namespace reluva::keen::galaxy {

const Episode &episodeOf(int number) {
    return number == 5 ? episode5::episode() : episode4::episode();
}

} // namespace reluva::keen::galaxy
