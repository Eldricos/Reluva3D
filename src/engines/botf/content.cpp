// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/content.h"

#include "common/content_folders.h"

#include <algorithm>
#include <system_error>

namespace reluva::botf {

namespace stdfs = std::filesystem;

namespace {

constexpr const char *kGameName = "Star Trek: Birth of the Federation";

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
    if (Error e = runContentFolderScripts(*target.content, {target.path},
                                          {scriptLimits(), "botf", target.savePath, target.savePath / ".reluva-cache"},
                                          found, printed))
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
    // A sound archive or a movie whole, which a script may remake.
    limits.readBytes = 128 * 1024 * 1024;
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
    std::stable_sort(layout.folders.begin(), layout.folders.end());
    // The game's own at its top, and stbof.res's kinds of file, as its
    // 6,013 files have them (T52).
    layout.files = {"*.res", "*.snd", "*.wav", "*.avi", "*.mpr", "*.tga", "*.wdf", "*.gif", "*.hob", "*.ani",
                    "*.cur", "*.tdb", "*.fnt", "*.scr", "*.bin", "*.wtf", "*.tec", "*.lst", "*.sst", "*.bst",
                    "*.mnu", "*.rst", "*.vtx", "*.smt", "*.est", "*.dic", "*.pst", "*.tfd", "*.tbl", "*.txt"};
    return layout;
}

} // namespace reluva::botf
