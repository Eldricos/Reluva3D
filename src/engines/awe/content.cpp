// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/content.h"

#include "common/content_folders.h"
#include "common/content_search.h"
#include "engines/awe/attwn/attwn.h"
#include "engines/awe/games.h"
#include "engines/awe/motoe/motoe.h"
#include "engines/awe/translation.h"

#include <algorithm>
#include <system_error>
#include <utility>

namespace reluva::awe {

namespace stdfs = std::filesystem;

namespace {

// Where the layers go in the set, the release below them all.
constexpr int kRelease = 0;
constexpr int kFirstLayer = 100;
constexpr int kLayerSpan = 10;
constexpr int kScriptRank = kLayerSpan - 1;

// A search set, the release's files with the layers over them, as the one
// archive the game reads.
class LayeredFiles : public Archive {
public:
    explicit LayeredFiles(std::shared_ptr<const SearchSet> set) : _set(std::move(set)) {}

    std::vector<std::string> list() const override { return _set->list(); }
    bool has(std::string_view name) const override { return _set->has(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override { return _set->read(name, out); }
    std::string describe() const override { return "the game's files with layers over them"; }

private:
    std::shared_ptr<const SearchSet> _set;
};

// `open`, each archive it gives read as `game` reads its install.
ContentLayerOpener asGameFiles(const GameInfo *game, ContentLayerOpener open) {
    if (!game || !game->layerFiles)
        return open;
    const auto wrap = game->layerFiles;
    return [wrap, open = std::move(open)](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
        std::vector<ContentLayerArchive> opened;
        if (Error e = open(layer, opened))
            return e;
        for (ContentLayerArchive &a : opened)
            a.archive = wrap(std::move(a.archive));
        out.insert(out.end(), std::make_move_iterator(opened.begin()), std::make_move_iterator(opened.end()));
        return Error::success();
    };
}

// The release as `game` opens it, then the layers `open` gives over it.
Error mountFiles(const GameInfo *game, const stdfs::path &release, const ContentSession &session,
                 const ContentLayerOpener &open, std::shared_ptr<SearchSet> &out, std::vector<std::string> *unmet) {
    auto set = std::make_shared<SearchSet>();
    std::unique_ptr<Archive> files;
    if (Error e = openGameFiles(game, release, files))
        return e;
    set->add(std::move(files), kRelease);
    if (Error e = mountContentSession(session, *set, kFirstLayer, kLayerSpan, asGameFiles(game, open), unmet))
        return e;
    out = std::move(set);
    return Error::success();
}

// Without a profile: the release with the official layers its entry plays
// over it (an add-on kept apart, P9.5), each read as the install is.
Error openOfficialFiles(const GameInfo *game, const GameTarget &target, std::unique_ptr<Archive> &out) {
    std::vector<ContentFolderLayer> layers;
    if (Error e = officialFolderLayers(target.official, game ? game->title : target.description, layers))
        return e;
    std::vector<stdfs::path> folders;
    for (const ContentFolderLayer &layer : layers)
        folders.push_back(layer.folder);
    return openFilesUnder(game, target.path, folders, out);
}

} // namespace

Error openFilesUnder(const GameInfo *game, const stdfs::path &release, const std::vector<stdfs::path> &over,
                     std::unique_ptr<Archive> &out) {
    if (over.empty())
        return openGameFiles(game, release, out);
    auto set = std::make_shared<SearchSet>();
    std::unique_ptr<Archive> files;
    if (Error e = openGameFiles(game, release, files))
        return e;
    set->add(std::move(files), kRelease);
    int rank = kFirstLayer;
    for (const stdfs::path &layer : over) {
        auto folder = std::make_unique<DirectoryArchive>();
        if (Error e = folder->open(layer))
            return e;
        std::unique_ptr<Archive> read = std::move(folder);
        if (game && game->layerFiles)
            read = game->layerFiles(std::move(read));
        set->add(std::move(read), rank);
        rank += kLayerSpan;
    }
    out = std::make_unique<LayeredFiles>(std::move(set));
    return Error::success();
}

Error openContentFiles(const GameInfo *game, const stdfs::path &release, const ContentSession &session,
                       const ContentScriptFolders &scripts, std::unique_ptr<Archive> &out,
                       std::vector<std::string> *unmet) {
    // The games have no mods of their own (contentSupport): every layer is
    // a folder of files read as the install's are.
    ContentLayerOpener open;
    if (Error e = withContentScriptFolders(session, openLooseContentLayer, scripts, kScriptRank, std::nullopt, open))
        return e;
    std::shared_ptr<SearchSet> set;
    if (Error e = mountFiles(game, release, session, open, set, unmet))
        return e;
    out = std::make_unique<LayeredFiles>(std::move(set));
    return Error::success();
}

Error runContentScripts(const GameInfo *game, const stdfs::path &release, const ContentSession &session,
                        const ContentFolderScripts &run, ContentScriptFolders &out, std::vector<std::string> &log) {
    const auto mount = [&](const ContentLayerOpener &open, std::shared_ptr<const SearchSet> &view) {
        std::shared_ptr<SearchSet> set;
        if (Error e = mountFiles(game, release, session, open, set, nullptr))
            return e;
        view = std::move(set);
        return Error::success();
    };
    return runContentSetScripts(session, run, openLooseContentLayer, kScriptRank, mount, out, log);
}

Error openTargetFiles(const GameInfo *game, const GameTarget &target, std::unique_ptr<Archive> &out,
                      std::vector<std::string> *log) {
    if (!target.content)
        return openOfficialFiles(game, target, out);
    std::vector<std::string> printed;
    ContentScriptFolders scripts;
    if (Error e = runContentScripts(game, target.path, *target.content,
                                    {scriptLimits(), "awe", target.savePath, target.savePath / ".reluva-cache"},
                                    scripts, printed))
        return e;
    std::vector<std::string> unmet;
    std::unique_ptr<Archive> files;
    if (Error e = openContentFiles(game, target.path, *target.content, scripts, files, &unmet))
        return e;
    std::vector<std::string> translated;
    if (Error e = applyTranslation(translationAdapter(*game), *target.content, files, &translated))
        return e;
    if (!target.gameSavePath.empty() && !target.savePath.empty()) {
        // copy_file won't overwrite the profile's own, nor the file itself.
        std::error_code ec;
        stdfs::create_directories(target.savePath, ec);
        stdfs::copy_file(target.gameSavePath / kOptionsFile, target.savePath / kOptionsFile, ec);
    }
    if (log) {
        for (const std::string &line : printed)
            log->push_back("Mod script, " + line);
        for (const std::string &line : unmet)
            log->push_back("Mod profile: " + line);
        log->insert(log->end(), translated.begin(), translated.end());
    }
    out = std::move(files);
    return Error::success();
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    // A movie whole: Orient Express's 46 hold 570 MB.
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

std::vector<FileSignature> officialFiles(std::string_view gameId) {
    if (gameId == "motoe")
        return motoe::releaseFiles();
    if (gameId == "attwn")
        return attwn::releaseFiles();
    return {};
}

} // namespace reluva::awe
