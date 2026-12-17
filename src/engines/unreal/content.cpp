// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/unreal/content.h"

#include "common/content_folders.h"
#include "common/fs.h"
#include "engines/unreal/formats/package_set.h"

#include <algorithm>
#include <system_error>

namespace reluva::unreal {

namespace stdfs = std::filesystem;

ContentLayout contentLayout(const GameInfo &game, const stdfs::path &gameDir) {
    ContentLayout layout;
    layout.game = game.name;
    std::vector<std::string> paths = defaultSearchPaths();
    PackageSet packages;
    if (!packages.open(gameDir, game.iniName))
        paths = packages.searchPaths();
    std::vector<std::string> folders{"System"};
    for (const std::string &path : paths) {
        std::string spec = path;
        std::replace(spec.begin(), spec.end(), '\\', '/');
        const size_t slash = spec.rfind('/');
        const auto top = searchFolderFromTop(slash == std::string::npos ? "" : spec.substr(0, slash));
        if (top && !top->empty())
            folders.push_back(top->substr(0, top->find('/')));
    }
    for (const char *folder : {"int", "mp3", "Movies"})
        folders.emplace_back(folder);
    for (const std::string &folder : folders) {
        const auto found = fs::findDirectory(gameDir, folder);
        const std::string name = found ? found->filename().string() : folder;
        if (std::none_of(layout.folders.begin(), layout.folders.end(),
                         [&](const std::string &f) { return fs::toLower(f) == fs::toLower(name); }))
            layout.folders.push_back(name);
    }
    return layout;
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    limits.readBytes = 128 * 1024 * 1024;
    limits.readFiles = 4096;
    limits.writeBytes = 64 * 1024 * 1024;
    limits.writeFiles = 1024;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    // No program of the game's runs: its packages' UnrealScript is run by
    // Reluva's VM, whose natives write only the profile's saves and settings.
    limits.writable = [](std::string_view name) { return portableContentScriptName(name) && !name.ends_with(".lua"); };
    return limits;
}

Error startContent(const GameTarget &target, const GameInfo &game, std::vector<ContentFolderLayer> &layers,
                   std::vector<std::string> *unmet, std::vector<std::string> *log) {
    layers.clear();
    if (!target.content)
        return Error::success();
    if (Error e = contentFolderLayers(*target.content, {target.path}, game.name, nullptr, layers, unmet))
        return e;
    std::vector<std::string> printed;
    // Beside the profile's Saves and Config, which the game reads nothing else of.
    if (Error e = runContentFolderScripts(
            *target.content, {target.path},
            {scriptLimits(), "unreal", target.savePath, target.savePath / ".reluva-cache"}, layers, printed))
        return e;
    if (log)
        log->insert(log->end(), printed.begin(), printed.end());
    if (target.savePath.empty() || target.gameSavePath.empty())
        return Error::success();
    const stdfs::path shared = target.gameSavePath / "Config";
    const stdfs::path own = target.savePath / "Config";
    std::error_code ec;
    for (stdfs::directory_iterator it(shared, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec))
            continue;
        stdfs::create_directories(own, ec);
        // Never over the profile's own: copy_file fails where it has one.
        // Failing leaves the profile without that file, as a first run.
        std::error_code copied;
        stdfs::copy_file(it->path(), own / it->path().filename(), copied);
    }
    return Error::success();
}

} // namespace reluva::unreal
