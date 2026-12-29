// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_folders.h"

#include "common/content_generated.h"
#include "common/content_names.h"
#include "common/content_read.h"
#include "common/content_search.h"
#include "common/fs.h"
#include "common/mod_directory_archive.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <set>

namespace reluva {

namespace stdfs = std::filesystem;

std::optional<stdfs::path> findLayeredPath(const stdfs::path &release, const std::vector<ContentFolderLayer> &layers,
                                           std::string_view relative) {
    std::string name(relative);
    std::replace(name.begin(), name.end(), '\\', '/');
    const auto find = [&](const stdfs::path &folder) {
        auto found = fs::findFile(folder, name);
        return found ? found : fs::findDirectory(folder, name);
    };
    const std::string key = normalizeArchiveName(name);
    if (!key.empty() && !isContentManagementName(key))
        for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer)
            if (!contentDeletionHides(layer->hidden, key))
                if (auto found = find(layer->folder))
                    return found;
    return find(release);
}

namespace {

// A folder over the release can add and replace files, never hide or
// rename one below it.
Error officialFolderLayersOnly(const std::vector<OfficialContent> &official, const std::string &game) {
    for (const OfficialContent &layer : official)
        if (!layer.deletions.empty() || !layer.renames.empty())
            return Error::fail(game + " can't play the official layer " + layer.id +
                               ": it removes or renames the game's files");
    return Error::success();
}

} // namespace

std::vector<ContentFolderLayer> driveLayers(const std::vector<ContentFolderLayer> &layers,
                                            const std::filesystem::path &release, const std::filesystem::path &root) {
    const std::filesystem::path within = root.lexically_normal().lexically_relative(release.lexically_normal());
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

Error officialFolderLayers(const std::vector<OfficialContent> &official, const std::string &game,
                           std::vector<ContentFolderLayer> &out) {
    if (Error e = officialFolderLayersOnly(official, game))
        return e;
    std::vector<ContentFolderLayer> layers;
    for (ContentSearchLayer &layer : officialSearchLayers(official))
        layers.push_back({std::move(layer.folder), {}});
    out = std::move(layers);
    return Error::success();
}

Error contentFolderLayers(const ContentSession &session, const ContentRelease &release, const std::string &game,
                          const ContentFolderSupplies &supplies, std::vector<ContentFolderLayer> &out,
                          std::vector<std::string> *unmet) {
    auto search = contentSearchLayers(session);
    if (Error e = officialFolderLayersOnly(session.plan().officialContent(), game))
        return e;
    for (const ContentSearchLayer &layer : search)
        if (layer.mod &&
            (layer.kind != ContentKind::kCommunityOverlay && layer.kind != ContentKind::kCompatibilityPatch))
            return Error::fail(game + " can't play " + layer.id + ": only mods that add or replace files");
    // As the program finds it: whatever the case, and never a layer's own
    // manifest, which a choice can't name.
    const auto has = [&](const stdfs::path &folder, std::string_view name) {
        return !folder.empty() && (fs::findFile(folder, name) || (supplies && supplies(folder, name)));
    };
    auto notes = applyResourceChoices(session, search, [&](const ContentSearchLayer *layer, std::string_view name) {
        if (layer)
            return has(layer->folder, name);
        return std::any_of(release.begin(), release.end(), [&](const stdfs::path &root) { return has(root, name); });
    });
    std::vector<ContentFolderLayer> layers;
    for (ContentSearchLayer &layer : search)
        layers.push_back({layer.folder, std::move(layer.hidden)});
    out = std::move(layers);
    if (unmet)
        unmet->insert(unmet->end(), notes.begin(), notes.end());
    return Error::success();
}

namespace {

// Folders' files at their tops only, the first folder's over the next's:
// where the programs and their patches are. Below, a mod's folder named as
// an archive would collide with the release's file for a whole stack.
class TopFiles : public Archive {
public:
    explicit TopFiles(std::vector<std::unique_ptr<Archive>> inner) : _inner(std::move(inner)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        std::set<std::string> seen;
        for (const auto &inner : _inner)
            for (std::string &name : inner->list())
                if (top(name) && seen.insert(normalizeArchiveName(name)).second)
                    out.push_back(std::move(name));
        return out;
    }
    // The stack reads only names it was listed.
    bool has(std::string_view name) const override { return owner(name) != nullptr; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const Archive *inner = owner(name);
        if (!inner)
            return Error::fail("Not found: " + std::string(name));
        return inner->read(name, out);
    }
    Error openReader(std::string_view name, ContentReadBudget budget,
                     std::unique_ptr<ContentReader> &out) const override {
        const Archive *inner = owner(name);
        if (!inner)
            return Error::fail("Not found: " + std::string(name));
        return inner->openReader(name, budget, out);
    }
    std::string describe() const override { return _inner.empty() ? "(no folder)" : _inner.front()->describe(); }

private:
    static bool top(std::string_view name) { return name.find_first_of("/\\") == std::string_view::npos; }
    const Archive *owner(std::string_view name) const {
        for (const auto &inner : _inner)
            if (inner->has(name))
                return inner.get();
        return nullptr;
    }
    std::vector<std::unique_ptr<Archive>> _inner;
};

Error topFiles(const ContentRelease &folders, std::unique_ptr<Archive> &out,
               std::vector<std::unique_ptr<Archive>> below = {}) {
    std::vector<std::unique_ptr<Archive>> inner;
    for (const stdfs::path &folder : folders) {
        if (folder.empty())
            continue;
        auto archive = std::make_unique<ModDirectoryArchive>();
        if (Error e = archive->open(folder))
            return e;
        inner.push_back(std::move(archive));
    }
    for (std::unique_ptr<Archive> &archive : below)
        if (archive)
            inner.push_back(std::move(archive));
    out = std::make_unique<TopFiles>(std::move(inner));
    return Error::success();
}

} // namespace

Error reviewFolderPatches(const ContentSession &session, const ContentRelease &release,
                          const std::function<bool(std::string_view)> &isProgram, ContentCodeReview &out,
                          std::vector<std::unique_ptr<Archive>> below) {
    ContentStack stack;
    std::unique_ptr<Archive> base;
    if (Error e = topFiles(release, base, std::move(below));
        e || (e = stack.add({"base", ContentKind::kBase, std::move(base), {}})))
        return e;
    for (const ModInfo &mod : session.plan().mountedMods()) {
        std::unique_ptr<Archive> files;
        if (Error e = topFiles({mod.folder}, files);
            e || (e = stack.add({"mod:" + mod.id, mod.kind, std::move(files), {}})))
            return Error::fail(mod.id + ": " + e.message);
    }
    ContentCodeReview review;
    if (Error e = reviewContentPatches(session, std::move(stack), isProgram, review))
        return e;
    out = std::move(review);
    return Error::success();
}

ContentScriptFiles contentFolderScriptFiles(const ContentRelease &release,
                                            const std::vector<ContentFolderLayer> &layers, size_t top) {
    // Lowest first: the release's last folder, up to `top`.
    std::vector<ContentFolderLayer> view;
    for (auto root = release.rbegin(); root != release.rend(); ++root)
        if (!root->empty())
            view.push_back({*root, {}});
    view.insert(view.end(), layers.begin(), layers.begin() + static_cast<std::ptrdiff_t>(top + 1));
    auto read = [view](const std::string &name, uint64_t limit, std::optional<std::vector<uint8_t>> &out) {
        for (auto layer = view.rbegin(); layer != view.rend(); ++layer) {
            if (contentDeletionHides(layer->hidden, name))
                continue;
            const auto file = fs::findFile(layer->folder, name);
            std::error_code ec;
            if (!file || !stdfs::is_regular_file(stdfs::symlink_status(*file, ec)))
                continue;
            std::vector<uint8_t> bytes;
            if (Error e = readContentFile(*file, limit, bytes))
                return e;
            out = std::move(bytes);
            return Error::success();
        }
        out.reset();
        return Error::success();
    };
    auto list = [view](const std::string &folder) {
        std::vector<std::string> names;
        for (const ContentFolderLayer &layer : view) {
            const auto dir = folder.empty() ? std::optional<stdfs::path>(layer.folder)
                                            : fs::findDirectory(layer.folder, folder.substr(0, folder.size() - 1));
            if (!dir)
                continue;
            std::error_code ec;
            for (auto it = stdfs::directory_iterator(*dir, ec); !ec && it != stdfs::directory_iterator();
                 it.increment(ec)) {
                const auto status = it->symlink_status(ec);
                const bool isFolder = stdfs::is_directory(status);
                if (!isFolder && !stdfs::is_regular_file(status))
                    continue;
                const auto spelled = it->path().filename().generic_u8string();
                std::string name = normalizeArchiveName(std::string(spelled.begin(), spelled.end()));
                if (isFolder)
                    name += '/';
                if (!isContentStageName(name) && !contentDeletionHides(layer.hidden, folder + name))
                    names.push_back(std::move(name));
            }
        }
        return names;
    };
    return {read, list};
}

Error runContentFolderScripts(const ContentSession &session, const ContentRelease &release,
                              const ContentFolderScripts &run, std::vector<ContentFolderLayer> &layers,
                              std::vector<std::string> &log) {
    std::vector<ContentFolderLayer> next = layers;
    std::vector<std::string> lines;
    for (const ContentApprovedScript &script : session.approvedScripts()) {
        const stdfs::path folder = session.folder(script.localId);
        const auto layer = std::find_if(next.begin(), next.end(), [&](const ContentFolderLayer &l) {
            return !folder.empty() && l.folder == folder;
        });
        if (layer == next.end())
            return Error::fail(script.mod + "'s script: its mod isn't in the profile");
        const size_t at = static_cast<size_t>(layer - next.begin());
        const auto dataFile = contentScriptDataPath(run.savePath, script.localId);
        ContentScriptRun started{script.level, run.limits, nullptr, {}};
        if (Error e = loadContentScriptData(dataFile, 4 * run.limits.storedBytes + 64 * 1024, started.data))
            return Error::fail(script.mod + "'s script: " + e.message);
        const ContentScriptFiles files = contentFolderScriptFiles(release, next, at);
        started.files = &files;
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
        stdfs::path kept;
        if (Error e = keepContentFiles(descriptor, result.files, run.cache, kept))
            return Error::fail(script.mod + "'s script: " + e.message);
        // What the player chose another mod's file for, the script's mod supplies none of.
        ContentFolderLayer written{kept, next[at].hidden};
        next.insert(next.begin() + static_cast<std::ptrdiff_t>(at + 1), std::move(written));
    }
    layers = std::move(next);
    log.insert(log.end(), lines.begin(), lines.end());
    return Error::success();
}

} // namespace reluva
