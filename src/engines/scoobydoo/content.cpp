// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/content.h"

#include "common/content_patch.h"
#include "common/fs.h"
#include "engines/scoobydoo/detection.h"

namespace reluva::scoobydoo {

namespace stdfs = std::filesystem;

namespace {

constexpr const char *kGameName = "Scooby-Doo! Jinx at the Sphinx";

} // namespace

Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet,
                   std::vector<std::string> *log) {
    out = {};
    if (!target.content)
        return officialFolderLayers(target.official, kGameName, out.layers);
    out.patches = target.content->approvedPatches();
    std::vector<ContentFolderLayer> found;
    if (Error e = contentFolderLayers(*target.content, {target.path}, kGameName, nullptr, found, unmet))
        return e;
    std::vector<std::string> printed;
    // The save folder is C:'s writable copy, which keeps names starting
    // with ".reluva-" from the game.
    if (Error e = runContentFolderScripts(
            *target.content, {target.path},
            {scriptLimits(), "scoobydoo", target.savePath, target.savePath / ".reluva-cache"}, found, printed))
        return e;
    if (log)
        log->insert(log->end(), printed.begin(), printed.end());
    out.layers = std::move(found);
    return Error::success();
}

bool isProgram(std::string_view name) {
    return name == "scooby.exe";
}

Error reviewPatches(const ContentSession &session, const stdfs::path &release, ContentCodeReview &out) {
    return reviewFolderPatches(session, {release}, isProgram, out);
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    // Its resource files are large (Mummy.MMP is 107 MB), and a script
    // that remakes one reads it whole.
    limits.readBytes = 256 * 1024 * 1024;
    limits.readFiles = 4096;
    limits.writeBytes = 256 * 1024 * 1024;
    limits.writeFiles = 1024;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    limits.writable = [](std::string_view name) {
        return portableContentScriptName(name) && !isProgram(name) && !name.ends_with(".dll") &&
               !name.ends_with(kContentPatchSuffix) && !name.ends_with(".lua");
    };
    return limits;
}

ContentLayout contentLayout(const stdfs::path &release) {
    ContentLayout layout;
    layout.game = kGameName;
    std::string cd(kCdFolder);
    cd.pop_back();
    const auto found = fs::findDirectory(release, cd);
    layout.folders = {found ? found->filename().string() : cd};
    layout.files = {"*.mms", "*.mmp", "*.mma", "*.mmf"};
    return layout;
}

std::vector<std::string> secretFiles(std::string_view gameId) {
    if (gameId != kJinxId)
        return {};
    // The launcher's choices, as Scooby.ini's, and the players' saves.
    return {"Scooby.ini", "My Documents/"};
}

} // namespace reluva::scoobydoo
