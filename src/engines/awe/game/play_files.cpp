// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/game/play_files.h"

#include "common/fs.h"
#include "common/md5.h"

#include <cstdint>
#include <map>
#include <string>

namespace reluva::awe {

namespace {

enum Group { kScenes, kTextFiles, kGroupCount };

// Which group `name`, in lower case, is of; kGroupCount: none.
Group groupOf(const std::string &name) {
    // The scenes ScenePage lists, both games'.
    if (name.starts_with("locations/") || name.starts_with("cutscenes/") || name.starts_with("interface/scenes/"))
        return name.ends_with(".ac2") || name.ends_with(".ac1") ? kScenes : kGroupCount;
    // Subtitles and the list of fonts only change what's shown.
    if (!(name.starts_with("text/") || name.starts_with("dialogue/")) || name.starts_with("text/movies/") ||
        name == "text/fonts.txt")
        return kGroupCount;
    return name.ends_with(".txt") || name.ends_with(".ac2") ? kTextFiles : kGroupCount;
}

} // namespace

std::vector<PlayFiles> playFiles(const Archive &files) {
    std::map<std::string, std::string> names; // as the archive has them, by lower case
    for (const std::string &name : files.list())
        names.emplace(fs::toLower(name), name);
    std::vector<PlayFiles> found(kGroupCount);
    found[kScenes].what = "scenes";
    found[kTextFiles].what = "story text";
    Md5 digests[kGroupCount];
    for (const auto &[lower, name] : names) {
        const Group group = groupOf(lower);
        if (group == kGroupCount)
            continue;
        std::vector<uint8_t> data;
        const bool read = !files.read(name, data);
        const std::string head = lower + " " + (read ? std::to_string(data.size()) : "unreadable") + "\n";
        digests[group].update(head.data(), head.size());
        digests[group].update(data.data(), data.size());
        ++found[group].count;
    }
    for (int group = 0; group < kGroupCount; ++group)
        found[size_t(group)].digest = digests[group].hexDigest();
    return found;
}

} // namespace reluva::awe
