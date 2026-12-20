// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legoisland/content.h"

#include "common/content_folders.h"
#include "common/content_patch.h"
#include "common/fs.h"

namespace reluva::legoisland {

namespace stdfs = std::filesystem;

Error contentLayers(const ContentSession &session, const stdfs::path &release, std::vector<ContentFolderLayer> &out,
                    std::vector<std::string> *unmet) {
    return contentFolderLayers(session, {release}, "LEGO Island", nullptr, out, unmet);
}

bool isProgram(std::string_view name) {
    return name == "isle.exe" || name == "lego1.dll";
}

Error reviewPatches(const ContentSession &session, const stdfs::path &game, ContentCodeReview &out) {
    return reviewFolderPatches(session, {game}, isProgram, out);
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    // A .si whole: the CD's 27 hold 570 MB.
    limits.readBytes = 256 * 1024 * 1024;
    limits.readFiles = 4096;
    limits.writeBytes = 256 * 1024 * 1024;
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
    layout.game = "LEGO Island";
    const auto lego = fs::findDirectory(release, "lego");
    layout.folders = {lego ? lego->filename().string() : "lego"};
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
    // The save folder keeps names starting with ".reluva-" from the game
    // (GameProcess::mapPath).
    if (Error e = runContentFolderScripts(
            *target.content, {target.path},
            {scriptLimits(), "legoisland", target.savePath, target.savePath / ".reluva-cache"}, layers, printed))
        return e;
    if (log)
        log->insert(log->end(), printed.begin(), printed.end());
    return Error::success();
}

} // namespace reluva::legoisland
