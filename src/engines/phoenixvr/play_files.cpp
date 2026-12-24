// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/play_files.h"

#include "common/fs.h"
#include "common/md5.h"
#include "common/stream.h"
#include "engines/phoenixvr/game/game.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <system_error>

namespace reluva::phoenixvr {

namespace {

enum Group { kScripts, kHotSpots, kProgram, kGroupCount };

// Which group `name`, in lower case, is of; kGroupCount: none.
Group groupOf(const std::string &name) {
    if (name.ends_with(".lst"))
        return kScripts;
    if (name.ends_with(".tst"))
        return kHotSpots;
    // The griddlers' picture and the letters' board are read from it.
    return name == "game.exe" ? kProgram : kGroupCount;
}

// The files of one folder, by their names in lower case after `prefix`: two that differ only by case
// both count, as either could be the one the game finds.
void addFiles(const std::filesystem::path &dir, const std::string &prefix,
              std::multimap<std::string, std::filesystem::path> &files) {
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        files.emplace(prefix + fs::toLower(it->path().filename().string()), it->path());
}

} // namespace

std::vector<PlayFiles> playFiles(const std::filesystem::path &dir) {
    std::multimap<std::string, std::filesystem::path> files;
    addFiles(dir, "", files);
    for (int n = 1; n <= Game::kLevels; n++) {
        const std::string level = "level" + std::to_string(n);
        if (const auto folder = fs::findDirectory(dir, level))
            addFiles(*folder, level + "/", files);
    }

    std::vector<PlayFiles> found(kGroupCount);
    found[kScripts].what = "scripts";
    found[kHotSpots].what = "hot spots";
    found[kProgram].what = "game.exe";
    Md5 digests[kGroupCount];
    for (const auto &[name, path] : files) {
        const Group group = groupOf(name);
        if (group == kGroupCount)
            continue;
        std::vector<uint8_t> data;
        const bool read = readFile(path, data);
        const std::string head = name + " " + (read ? std::to_string(data.size()) : "unreadable") + "\n";
        digests[group].update(head.data(), head.size());
        digests[group].update(data.data(), data.size());
        ++found[group].count;
    }
    for (size_t group = 0; group < kGroupCount; ++group)
        found[group].digest = digests[group].hexDigest();
    return found;
}

const std::vector<PlayRelease> &playReleases() {
    // As `reluva-tool phoenixvr play-files` prints them.
    static const std::vector<PlayRelease> kReleases = {
        {"English",
         {"48c79fb499331b4854b8253977306cf3", "cf39e46e3815b0d49c53b82f2dec36b5", "ba7fbb6674af2016b411ec925192c318"}},
    };
    return kReleases;
}

} // namespace reluva::phoenixvr
