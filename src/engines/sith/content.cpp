// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sith/content.h"

#include "common/content_folders.h"
#include "common/content_names.h"
#include "common/content_patch.h"
#include "common/fs.h"
#include "common/log.h"
#include "engines/sith/formats/gob.h"

#include <algorithm>
#include <map>
#include <memory>

namespace reluva::sith {

namespace stdfs = std::filesystem;

namespace {

std::string lower(std::string_view name) {
    return fs::toLower(std::string(name));
}

// The archives of a folder's Resource and Episode, by their members.
class FolderArchives {
public:
    explicit FolderArchives(const stdfs::path &folder) {
        for (const char *sub : {"Resource", "Episode"}) {
            const auto dir = fs::findDirectory(folder, sub);
            if (!dir)
                continue;
            std::error_code ec;
            for (auto it = stdfs::directory_iterator(*dir, ec); !ec && it != stdfs::directory_iterator();
                 it.increment(ec)) {
                const std::string ext = lower(it->path().extension().string());
                if (!it->is_regular_file(ec) || (ext != ".gob" && ext != ".goo"))
                    continue;
                // One that can't be read is one the game can't find a name in either.
                auto gob = std::make_unique<GobArchive>();
                if (!gob->open(it->path()))
                    _archives.push_back(std::move(gob));
            }
        }
    }
    bool has(std::string_view name) const {
        return std::any_of(_archives.begin(), _archives.end(),
                           [&](const std::unique_ptr<GobArchive> &gob) { return gob->has(name); });
    }

private:
    std::vector<std::unique_ptr<GobArchive>> _archives;
};

// A name as the archives have it: the game finds `resource/x` in them as `x`.
std::string memberName(std::string_view name) {
    std::string key = normalizeArchiveName(name);
    if (key.starts_with("resource/"))
        key.erase(0, 9);
    return key;
}

} // namespace

bool archivesHave(const stdfs::path &folder, std::string_view name) {
    return FolderArchives(folder).has(memberName(name));
}

Error contentLayers(const ContentSession &session, const GameInfo &game, const stdfs::path &install,
                    std::vector<ContentFolderLayer> &out, std::vector<std::string> *unmet) {
    // The archives' indexes read once a folder, however many choices ask.
    std::map<stdfs::path, std::unique_ptr<FolderArchives>> read;
    const auto supplies = [&read](const stdfs::path &folder, std::string_view name) {
        auto &archives = read[folder];
        if (!archives)
            archives = std::make_unique<FolderArchives>(folder);
        return archives->has(memberName(name));
    };
    return contentFolderLayers(session, {install}, game.title, supplies, out, unmet);
}

bool isProgram(const GameInfo &game, std::string_view name) {
    return name == lower(game.program) || name == "smackw32.dll";
}

Error reviewPatches(const ContentSession &session, const GameInfo &game, const stdfs::path &install,
                    ContentCodeReview &out) {
    return reviewFolderPatches(
        session, {install}, [&game](std::string_view name) { return isProgram(game, name); }, out);
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    // An archive whole: Res2.gob is 60 MB.
    limits.readBytes = 128 * 1024 * 1024;
    limits.readFiles = 4096;
    limits.writeBytes = 64 * 1024 * 1024;
    limits.writeFiles = 1024;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    limits.writable = [](std::string_view name) {
        // The guest's Windows finds a file within MAX_PATH (260), C:\ before it.
        return portableContentScriptName(name) && !name.ends_with(".exe") && !name.ends_with(".dll") &&
               !name.ends_with(kContentPatchSuffix) && !name.ends_with(".lua");
    };
    return limits;
}

ContentLayout contentLayout(const GameInfo &game) {
    ContentLayout layout;
    layout.game = game.title;
    layout.folders = {"Episode", "Resource"};
    return layout;
}

Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet) {
    out = {};
    if (!target.content)
        return Error::success();
    std::vector<ContentFolderLayer> &layers = out.layers;
    const GameInfo *installed = gameInstalled(target.path);
    const GameInfo &game = installed ? *installed : games().front();
    if (Error e = contentLayers(*target.content, game, target.path, layers, unmet))
        return e;
    std::vector<std::string> printed;
    // The save folder is C:'s writable copy, which keeps names starting
    // with ".reluva-" from the game.
    if (Error e = runContentFolderScripts(*target.content, {target.path},
                                          {scriptLimits(), "sith", target.savePath, target.savePath / ".reluva-cache"},
                                          layers, printed))
        return e;
    for (const std::string &line : printed)
        log::warning("Mod script, %s", line.c_str());
    // The game keeps its settings (its display, its last player) in the
    // registry, which the host keeps in the save folder.
    const stdfs::path own = target.savePath / "registry.txt";
    const stdfs::path shared = target.gameSavePath / "registry.txt";
    std::error_code ec;
    if (!target.gameSavePath.empty() && !target.savePath.empty() && stdfs::is_regular_file(shared, ec)) {
        // Never over the profile's own: copy_file fails where it has one.
        // Failing leaves the profile without settings, as a first run.
        stdfs::create_directories(target.savePath, ec);
        stdfs::copy_file(shared, own, ec);
    }
    out.patches = target.content->approvedPatches();
    return Error::success();
}

} // namespace reluva::sith
