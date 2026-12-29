// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simant/content.h"

#include "common/content_patch.h"
#include "common/fs.h"

namespace reluva::simant {

namespace stdfs = std::filesystem;

namespace {

constexpr const char *kGameName = "SimAnt";
constexpr std::string_view kGameId = "simant";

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
    // The save folder is where the program's writes go, and keeps names
    // starting with ".reluva-" from it.
    if (Error e = runContentFolderScripts(
            *target.content, {target.path},
            {scriptLimits(), "simant", target.savePath, target.savePath / ".reluva-cache"}, found, printed))
        return e;
    if (log)
        log->insert(log->end(), printed.begin(), printed.end());
    out.layers = std::move(found);
    return Error::success();
}

bool isProgram(std::string_view name) {
    return name == "simantw.exe";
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
    // Its largest file, WINGANT.DAT, is 379,458 bytes.
    limits.readBytes = 64 * 1024 * 1024;
    limits.readFiles = 1024;
    limits.writeBytes = 64 * 1024 * 1024;
    limits.writeFiles = 256;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    limits.writable = [](std::string_view name) {
        return portableContentScriptName(name) && !isProgram(name) && !name.ends_with(kContentPatchSuffix) &&
               !name.ends_with(".lua");
    };
    return limits;
}

ContentLayout contentLayout(const stdfs::path &release) {
    ContentLayout layout;
    layout.game = kGameName;
    const auto found = fs::findDirectory(release, "SOUND");
    layout.folders = {found ? found->filename().string() : "SOUND"};
    layout.files = {"*.dat", "*.ndx", "*.hlp", "font1", "font2", "font3", "font4"};
    return layout;
}

std::vector<std::string> secretFiles(std::string_view gameId) {
    if (gameId != kGameId)
        return {};
    // The game's choices of display and sound, as the player last left them.
    return {"SIMANT.CFG"};
}

} // namespace reluva::simant
