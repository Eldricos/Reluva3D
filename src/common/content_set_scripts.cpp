// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_set_scripts.h"

#include "common/content_generated.h"
#include "common/mod_directory_archive.h"

#include <set>

namespace reluva {

Error withContentScriptFolders(const ContentSession &session, ContentLayerOpener open, ContentScriptFolders scripts,
                               int rank, const std::optional<std::string> &top, ContentLayerOpener &out) {
    std::set<std::string> shown;
    bool found = !top;
    for (const ContentSearchLayer &layer : contentSearchLayers(session)) {
        shown.insert(layer.id);
        if (top && layer.id == *top) {
            found = true;
            break;
        }
    }
    if (!found)
        return Error::fail(*top + " isn't in the profile");
    out = [open = std::move(open), scripts = std::move(scripts), shown = std::move(shown),
           rank](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &archives) {
        if (!shown.contains(layer.id))
            return Error::success();
        if (Error e = open(layer, archives))
            return e;
        if (const auto it = scripts.find(layer.id); it != scripts.end()) {
            auto written = std::make_unique<ModDirectoryArchive>();
            if (Error e = written->open(it->second))
                return e;
            archives.push_back({std::move(written), rank});
        }
        return Error::success();
    };
    return Error::success();
}

Error runContentSetScripts(const ContentSession &session, const ContentFolderScripts &run,
                           const ContentLayerOpener &open, int rank, const ContentSetMount &mount,
                           ContentScriptFolders &out, std::vector<std::string> &log) {
    ContentScriptFolders written;
    std::vector<std::string> lines;
    for (const ContentApprovedScript &script : session.approvedScripts()) {
        const std::string layer = "mod:" + script.localId;
        ContentLayerOpener upTo;
        if (Error e = withContentScriptFolders(session, open, written, rank, layer, upTo))
            return Error::fail(script.mod + "'s script: " + e.message);
        std::shared_ptr<const SearchSet> view;
        if (Error e = mount(upTo, view))
            return Error::fail(script.mod + "'s script: " + e.message);
        const ContentScriptFiles files = contentScriptFiles(view);
        const auto dataFile = contentScriptDataPath(run.savePath, script.localId);
        ContentScriptRun started{script.level, run.limits, &files, {}};
        if (Error e = loadContentScriptData(dataFile, 4 * run.limits.storedBytes + 64 * 1024, started.data))
            return Error::fail(script.mod + "'s script: " + e.message);
        ContentScriptResult result;
        if (Error e = runContentScript(*script.bytes, std::string(kContentScriptName), started, result))
            return Error::fail(script.mod + "'s script: " + e.message);
        for (const std::string &line : result.log)
            lines.push_back(script.mod + ": " + line);
        if (!result.problem.empty())
            return Error::fail(script.mod + ": " + result.problem);
        if (result.data != started.data)
            if (Error e = saveContentScriptData(dataFile, result.data))
                return Error::fail(script.mod + "'s script: " + e.message);
        if (result.files.empty())
            continue;
        const ContentCacheDescriptor descriptor{run.engine, "as installed", "1",           "script",
                                                "1",        "files",        script.digest, {}};
        std::filesystem::path kept;
        if (Error e = keepContentFiles(descriptor, result.files, run.cache, kept))
            return Error::fail(script.mod + "'s script: " + e.message);
        written[layer] = kept;
    }
    out = std::move(written);
    log.insert(log.end(), lines.begin(), lines.end());
    return Error::success();
}

} // namespace reluva
