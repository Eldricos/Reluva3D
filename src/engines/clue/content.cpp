// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/clue/content.h"

#include "common/content_fingerprint.h"
#include "common/content_folders.h"
#include "common/log.h"

#include <algorithm>
#include <system_error>

namespace reluva::clue {

namespace stdfs = std::filesystem;

Error startContent(const GameTarget &target, std::vector<ContentFolderLayer> &layers, std::vector<std::string> *unmet,
                   std::vector<std::string> *log) {
    layers.clear();
    if (!target.content)
        return Error::success();
    std::vector<ContentFolderLayer> found;
    if (Error e = contentFolderLayers(*target.content, {target.path}, "Clue", nullptr, found, unmet))
        return e;
    std::vector<std::string> printed;
    if (Error e = runContentFolderScripts(*target.content, {target.path},
                                          {scriptLimits(), "clue", target.savePath, target.savePath / ".reluva-cache"},
                                          found, printed))
        return e;
    if (!target.gameSavePath.empty() && !target.savePath.empty()) {
        // copy_file won't overwrite the profile's own, nor the file itself.
        std::error_code ec;
        stdfs::create_directories(target.savePath, ec);
        stdfs::copy_file(target.gameSavePath / kPreferencesFile, target.savePath / kPreferencesFile, ec);
    }
    if (log)
        log->insert(log->end(), printed.begin(), printed.end());
    layers = std::move(found);
    return Error::success();
}

std::string contentFingerprint(const GameTarget &target) {
    ContentFingerprint print;
    const Error err = target.content
                          ? fingerprintContentSession(*target.content, print)
                          : fingerprintGameContent(target.engineId, target.gameId, target.official, {}, print);
    if (err) {
        log::warning("The game's files can't be compared in network play: %s", err.message.c_str());
        return {};
    }
    return print.digest;
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    // A video whole, which a script may remake.
    limits.readBytes = 128 * 1024 * 1024;
    limits.readFiles = 4096;
    limits.writeBytes = 64 * 1024 * 1024;
    limits.writeFiles = 1024;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    // No program of the game's runs: a script is the only code a mod has.
    limits.writable = [](std::string_view name) { return portableContentScriptName(name) && !name.ends_with(".lua"); };
    return limits;
}

ContentLayout contentLayout(const std::string &title, const stdfs::path &release) {
    ContentLayout layout;
    layout.game = title;
    std::error_code ec;
    for (stdfs::directory_iterator it(release, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_directory(ec))
            layout.folders.push_back(it->path().filename().string());
    std::sort(layout.folders.begin(), layout.folders.end());
    return layout;
}

} // namespace reluva::clue
