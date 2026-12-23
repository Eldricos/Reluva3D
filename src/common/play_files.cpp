// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/play_files.h"

#include <algorithm>

namespace reluva {

namespace {

size_t differences(const std::vector<PlayFiles> &files, const PlayRelease &release) {
    size_t count = 0;
    for (size_t i = 0; i < files.size(); ++i)
        count += i >= release.digests.size() || files[i].digest != release.digests[i];
    return count;
}

} // namespace

const PlayRelease *playRelease(const std::vector<PlayFiles> &files, const std::vector<PlayRelease> &releases) {
    for (const PlayRelease &release : releases)
        if (differences(files, release) == 0)
            return &release;
    return nullptr;
}

std::vector<std::string> alteredPlayFiles(const std::vector<PlayFiles> &files,
                                          const std::vector<PlayRelease> &releases) {
    const auto closest =
        std::min_element(releases.begin(), releases.end(), [&](const PlayRelease &a, const PlayRelease &b) {
            return differences(files, a) < differences(files, b);
        });
    std::vector<std::string> altered;
    for (size_t i = 0; i < files.size(); ++i)
        if (closest == releases.end() || i >= closest->digests.size() || files[i].digest != closest->digests[i])
            altered.push_back("The files of its " + files[i].what + " aren't a known release's.");
    return altered;
}

} // namespace reluva
