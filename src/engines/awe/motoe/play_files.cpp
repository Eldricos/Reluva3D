// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/motoe/play_files.h"

#include "common/fs.h"
#include "common/md5.h"

#include <cstdint>
#include <map>
#include <string>

namespace reluva::awe::motoe {

namespace {

enum Group { kScenes, kTextFiles, kGroupCount };

// Which group `name`, in lower case, is of; kGroupCount: none.
Group groupOf(const std::string &name) {
    // The scenes ScenePage lists. The other, for And Then There Were None's
    // .ac1, would be read here too.
    if (name.starts_with("locations/") || name.starts_with("cutscenes/") || name.starts_with("interface/scenes/"))
        return name.ends_with(".ac2") || name.ends_with(".ac1") ? kScenes : kGroupCount;
    // Subtitles and the list of fonts only change what's shown.
    if (!name.starts_with("text/") || name.starts_with("text/movies/") || name == "text/fonts.txt")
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

const std::vector<PlayRelease> &playReleases() {
    // As `reluva-tool awe play-files` prints them.
    static const std::vector<PlayRelease> kReleases = {
        {"English 1.0", {"447073c4a22bab49962431ff2068df47", "8600e9e0b38c2eb65f40689af4003ed6"}},
    };
    return kReleases;
}

} // namespace reluva::awe::motoe
