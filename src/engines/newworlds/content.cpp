// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/content.h"

#include "common/content_folders.h"
#include "common/fs.h"

#include <algorithm>
#include <system_error>

namespace reluva::newworlds {

namespace stdfs = std::filesystem;

namespace {

constexpr const char *kGameName = "Star Trek: New Worlds";

} // namespace

Error startContent(const GameTarget &target, std::vector<ContentFolderLayer> &layers, std::vector<std::string> *unmet,
                   std::vector<std::string> *log) {
    layers.clear();
    if (!target.content)
        return officialFolderLayers(target.official, kGameName, layers);
    std::vector<ContentFolderLayer> found;
    if (Error e = contentFolderLayers(*target.content, {target.path}, kGameName, nullptr, found, unmet))
        return e;
    std::vector<std::string> printed;
    if (Error e = runContentFolderScripts(
            *target.content, {target.path},
            {scriptLimits(), "newworlds", target.savePath, target.savePath / ".reluva-cache"}, found, printed))
        return e;
    if (log)
        log->insert(log->end(), printed.begin(), printed.end());
    layers = std::move(found);
    return Error::success();
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    // An archive or a movie whole, which a script may remake.
    limits.readBytes = 256 * 1024 * 1024;
    limits.readFiles = 8192;
    limits.writeBytes = 64 * 1024 * 1024;
    limits.writeFiles = 1024;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    // No program of the game's runs: a script is the only code a mod has.
    limits.writable = [](std::string_view name) { return portableContentScriptName(name) && !name.ends_with(".lua"); };
    return limits;
}

ContentLayout contentLayout(const stdfs::path &release) {
    ContentLayout layout;
    layout.game = kGameName;
    std::error_code ec;
    for (stdfs::directory_iterator it(release, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_directory(ec))
            layout.folders.push_back(it->path().filename().string());
    // The CD's movies, which a player copies in; and the folders the
    // archives' members are named in (str/eng/miss/rom01.stb), in which a
    // mod's file stands in for a member.
    for (const char *folder : {"MOVIES", "fnt", "game", "geo", "lbp", "map", "mdl", "stnwsfx", "str"})
        if (std::none_of(layout.folders.begin(), layout.folders.end(),
                         [&](const std::string &f) { return fs::toLower(f) == fs::toLower(folder); }))
            layout.folders.emplace_back(folder);
    std::stable_sort(layout.folders.begin(), layout.folders.end());
    // The game's own at its top; STNW.exe, read for its art, isn't a
    // mod's: a package with a program is laid out by hand.
    layout.files = {"*.cat", "*.dat", "*.rse", "*.wav", "*.mp3", "*.bik"};
    return layout;
}

} // namespace reluva::newworlds
