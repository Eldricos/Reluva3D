// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/content.h"

#include "common/archive.h"
#include "common/content_folders.h"
#include "common/content_names.h"
#include "common/content_patch.h"
#include "common/fs.h"
#include "common/mod_directory_archive.h"

#include <memory>

namespace reluva::yahtzee {

namespace stdfs = std::filesystem;

Error contentLayers(const ContentSession &session, const stdfs::path &release, std::vector<ContentFolderLayer> &out,
                    std::vector<std::string> *unmet) {
    return contentFolderLayers(session, {release}, "Ultimate Yahtzee", nullptr, out, unmet);
}

std::vector<ContentFolderLayer> driveLayers(const std::vector<ContentFolderLayer> &layers, const stdfs::path &release,
                                            const stdfs::path &root) {
    const stdfs::path within = root.lexically_normal().lexically_relative(release.lexically_normal());
    if (within.empty() || *within.begin() == "..")
        return {};
    if (within == ".")
        return layers;
    const std::string prefix = normalizeArchiveName(within.generic_string()) + "/";
    std::vector<ContentFolderLayer> out;
    for (const ContentFolderLayer &layer : layers) {
        // A layer that hides the folder (or one above it) gives the drive nothing.
        if (contentDeletionHides(layer.hidden, prefix))
            continue;
        const auto folder = fs::findDirectory(layer.folder, within.generic_string());
        if (!folder)
            continue;
        ContentFolderLayer seen{*folder, {}};
        for (const std::string &name : layer.hidden)
            if (name.starts_with(prefix))
                seen.hidden.insert(name.substr(prefix.size()));
        out.push_back(std::move(seen));
    }
    return out;
}

Error reviewPatches(const ContentSession &session, const stdfs::path &game, ContentCodeReview &out) {
    std::vector<std::unique_ptr<Archive>> below;
    for (const std::string_view folder : kProgramFolders) {
        const auto found = fs::findDirectory(game, std::string(folder));
        auto archive = std::make_unique<ModDirectoryArchive>();
        if (found && !archive->open(*found))
            below.push_back(std::move(archive));
    }
    return reviewFolderPatches(session, {game}, isProgram, out, std::move(below));
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    // A movie whole.
    limits.readBytes = 128 * 1024 * 1024;
    limits.readFiles = 4096;
    limits.writeBytes = 64 * 1024 * 1024;
    limits.writeFiles = 1024;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    limits.writable = [](std::string_view name) {
        return portableContentScriptName(name) && !name.ends_with(".exe") && !name.ends_with(".dll") &&
               !name.ends_with(kContentPatchSuffix) && !name.ends_with(".lua");
    };
    return limits;
}

ContentLayout contentLayout(const stdfs::path &release) {
    ContentLayout layout;
    layout.game = "Ultimate Yahtzee";
    const stdfs::path game = gameFolder(release);
    if (game != release) {
        layout.folders = {game.filename().string()};
        layout.files = {"*.smk"};
        return layout;
    }
    // Each edition's own folder too, spelled as the game folder has it.
    for (const char *folder : {"SCRIPTS", "TEXTURES", "WAVES", "MUSIC", "ENGLISH", "FRENCH", "GERMAN"}) {
        const auto found = fs::findDirectory(release, folder);
        layout.folders.push_back(found ? found->filename().string() : folder);
    }
    layout.files = {"*.hlp", "*.cnt", "track*.wav", "track*.mp3", "*.smk"};
    return layout;
}

Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet,
                   std::vector<std::string> *log) {
    out = {};
    if (!target.content)
        return Error::success();
    out.patches = target.content->approvedPatches();
    std::vector<ContentFolderLayer> &layers = out.layers;
    if (Error e = contentLayers(*target.content, target.path, layers, unmet))
        return e;
    std::vector<std::string> printed;
    // The save folder is C:'s writable copy, which keeps names starting
    // with ".reluva-" from the game.
    if (Error e = runContentFolderScripts(
            *target.content, {target.path},
            {scriptLimits(), "yahtzee", target.savePath, target.savePath / ".reluva-cache"}, layers, printed))
        return e;
    if (log)
        log->insert(log->end(), printed.begin(), printed.end());
    if (target.savePath.empty() || target.gameSavePath.empty())
        return Error::success();
    // The game's settings (an edition's .INI), in C:\WINDOWS as C:'s
    // writable copy keeps them.
    const auto shared = fs::findDirectory(target.gameSavePath, "WINDOWS");
    if (!shared)
        return Error::success();
    const stdfs::path own = target.savePath / shared->filename();
    std::error_code ec;
    for (stdfs::directory_iterator it(*shared, ec), end; !ec && it != end; it.increment(ec)) {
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

} // namespace reluva::yahtzee
