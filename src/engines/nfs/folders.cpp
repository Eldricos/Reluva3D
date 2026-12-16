// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/folders.h"

#include "common/content_generated.h"
#include "common/content_names.h"
#include "common/content_read.h"
#include "common/content_search.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/mod_directory_archive.h"
#include "engines/nfs/formats/viv.h"
#include "engines/nfs/games.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>

namespace reluva::nfs {

void startSettingsFrom(const std::filesystem::path &own, const std::filesystem::path &shared) {
    if (own.empty() || shared.empty())
        return;
    const std::filesystem::path settings = std::filesystem::path("game") / "FeData" / "config" / "config.dat";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(shared / settings, ec))
        return;
    // Failing leaves the profile without settings, as a first run.
    std::filesystem::create_directories((own / settings).parent_path(), ec);
    std::filesystem::copy_file(shared / settings, own / settings, ec);
}

Error contentLayers(const ContentSession &session, const std::filesystem::path &install,
                    const std::filesystem::path &cd, std::vector<ContentFolderLayer> &out,
                    std::vector<std::string> *unmet) {
    auto search = contentSearchLayers(session);
    for (const ContentSearchLayer &layer : search)
        if (!layer.mod ||
            (layer.kind != ContentKind::kCommunityOverlay && layer.kind != ContentKind::kCompatibilityPatch))
            return Error::fail("Need for Speed can't play " + layer.id + ": only mods that add or replace files");
    // As the program finds it: whatever the case, and never a layer's own
    // manifest, which a choice can't name. A member of an archive
    // (generatedLayers) is the archive's, or in a folder named as it.
    const auto has = [](const std::filesystem::path &folder, std::string_view name) {
        if (fs::findFile(folder, name))
            return true;
        const std::string key = normalizeArchiveName(name);
        const size_t end = key.rfind(".viv/");
        if (end == std::string::npos)
            return false;
        const auto archive = fs::findFile(folder, key.substr(0, end + 4));
        VivArchive viv;
        return archive && !viv.open(*archive) && viv.has(key.substr(end + 5));
    };
    auto notes = applyResourceChoices(session, search, [&](const ContentSearchLayer *layer, std::string_view name) {
        if (layer)
            return has(layer->folder, name);
        return has(install, name) || (!cd.empty() && has(cd, name));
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

namespace stdfs = std::filesystem;

// The names of a folder's entries that are folders (or not), sorted.
std::vector<std::string> entries(const stdfs::path &dir, bool folders) {
    std::vector<std::string> names;
    std::error_code ec;
    for (const auto &e : stdfs::directory_iterator(dir, ec))
        if (e.is_directory(ec) == folders)
            names.push_back(e.path().filename().string());
    std::sort(names.begin(), names.end());
    return names;
}

} // namespace

bool hasCdFiles(const stdfs::path &dir) {
    return !filesWithExtension(dir, "GameData/Audio/pc", ".mus").empty();
}

GameFolders findFolders(const stdfs::path &install, const std::map<std::string, std::string> &settings,
                        const char *executable) {
    GameFolders out;
    out.install = install;

    auto setting = settings.find("cdpath");
    if (setting != settings.end() && !setting->second.empty()) {
        stdfs::path cd = setting->second;
        if (cd.is_relative())
            cd = install / cd;
        if (hasCdFiles(cd)) {
            out.cd = cd;
            out.cdSource = "cdpath setting";
        }
        // A cdpath without the CD's files isn't used, but neither is a
        // folder found otherwise: the user asked for that one.
        return out;
    }

    if (hasCdFiles(install)) {
        out.cd = install;
        out.cdSource = "install folder";
        return out;
    }

    // The parent as the install's own path names it: a relative install
    // gives a relative CD folder, beside it. Only "." and ".." go through
    // absolute(), which (unlike canonical forms) doesn't ask the file system,
    // so Windows can't hand back other spellings (long names for the temp
    // folder's short ones) and the CD stays under the install's prefix.
    std::error_code ec;
    auto tidy = [](stdfs::path p) {
        p = p.lexically_normal();
        return p.has_filename() ? p : p.parent_path();
    };
    stdfs::path self = tidy(install);
    if (self.empty() || self == "." || self.filename() == "..")
        self = tidy(stdfs::absolute(self.empty() ? stdfs::path(".") : self, ec));
    const stdfs::path parent = self.parent_path();
    for (const std::string &name : entries(parent.empty() ? stdfs::path(".") : parent, true)) {
        const stdfs::path dir = parent / name;
        if (stdfs::equivalent(dir, install, ec))
            continue;
        if (fs::findFile(dir, executable) && hasCdFiles(dir)) {
            out.cd = dir;
            out.cdSource = "folder beside the install";
            return out;
        }
    }
    return out;
}

std::vector<std::string> trackFolders(const stdfs::path &install) {
    std::vector<std::string> out;
    if (auto dir = fs::findDirectory(install, "GameData/Tracks"))
        for (const std::string &name : entries(*dir, true)) {
            const std::string lower = fs::toLower(name);
            if (lower.size() == 6 && lower.compare(0, 3, "trk") == 0 &&
                std::all_of(lower.begin() + 3, lower.end(), [](char c) { return c >= '0' && c <= '9'; }))
                out.push_back(name);
        }
    return out;
}

std::vector<std::string> carFolders(const stdfs::path &install) {
    std::vector<std::string> out;
    if (auto dir = fs::findDirectory(install, "GameData/CarModel"))
        for (const std::string &name : entries(*dir, true))
            if (fs::toLower(name) != "traffic" && fs::findFile(*dir / name, "car.viv"))
                out.push_back(name);
    return out;
}

ContentLayout nfs3ContentLayout(const stdfs::path &install) {
    ContentLayout layout;
    layout.game = "Need for Speed III";
    layout.folders = {"GameData", "FeData"};
    // Car mods come as a car's folder, to go in GameData/CarModel, and track
    // mods as a track's, in place of one of the game's: the game's own
    // tracks are the folders it knows by number.
    layout.slots.push_back({"car", "GameData/CarModel", "car.viv", carFolders(install), {"Traffic"}, true});
    layout.slots.push_back({"track", "GameData/Tracks", "*.frd", trackFolders(install), {}, false});
    return layout;
}

std::vector<std::string> filesWithExtension(const stdfs::path &dir, const char *relative, const char *extension) {
    std::vector<std::string> out;
    if (dir.empty())
        return out;
    if (auto folder = fs::findDirectory(dir, relative))
        for (const std::string &name : entries(*folder, false))
            if (fs::toLower(stdfs::path(name).extension().string()) == extension)
                out.push_back(name);
    return out;
}

namespace {

// The largest a rebuilt archive may be: the largest retail one is about
// 1.6 MB, and a member is all read before the archive is written.
constexpr uint64_t kGeneratedVivBytes = 256ull * 1024 * 1024;

// The folders under `folder` named as a .viv, by normalized name, with
// their relative spelling; none is looked into.
std::map<std::string, std::string> memberFolders(const stdfs::path &folder) {
    std::map<std::string, std::string> out;
    std::error_code ec;
    for (auto it = stdfs::recursive_directory_iterator(folder, stdfs::directory_options::skip_permission_denied, ec);
         !ec && it != stdfs::recursive_directory_iterator(); it.increment(ec)) {
        if (it->is_symlink(ec) || !it->is_directory(ec))
            continue;
        if (isContentStageName(it->path().filename().string())) {
            it.disable_recursion_pending();
            continue;
        }
        if (fs::toLower(it->path().extension().string()) != ".viv")
            continue;
        it.disable_recursion_pending();
        const auto relative = it->path().lexically_relative(folder).generic_u8string();
        const std::string name(relative.begin(), relative.end());
        out.emplace(normalizeArchiveName(name), name);
    }
    return out;
}

Error writeMembers(const std::vector<ContentContainerMember> &members, std::vector<uint8_t> &out) {
    std::vector<VivFile> files;
    for (const ContentContainerMember &member : members) {
        if (member.name.find_first_of("/\\") != std::string::npos)
            return Error::fail("a .viv holds no folders: " + member.name);
        files.push_back({member.name, member.bytes});
    }
    return writeViv(files, out);
}

} // namespace

Error generatedLayers(const stdfs::path &install, const stdfs::path &cd, const std::vector<ContentFolderLayer> &layers,
                      const stdfs::path &cache, std::vector<ContentFolderLayer> &out) {
    // Normalized archive name -> each layer's member folder of it, by the layer's spelling.
    std::map<std::string, std::map<size_t, std::string>> archives;
    for (size_t i = 0; i < layers.size(); ++i)
        for (const auto &[key, name] : memberFolders(layers[i].folder))
            archives[key][i] = name;
    std::vector<ContentFolderLayer> generated;
    for (const auto &[key, archive] : archives) {
        // Spelled as the install has it, else the CD, so the game lists it so.
        std::string name = archive.begin()->second;
        for (const stdfs::path &root : {install, cd})
            if (const auto released = root.empty() ? std::nullopt : fs::findFile(root, name)) {
                const auto relative = released->lexically_relative(root).generic_u8string();
                name.assign(relative.begin(), relative.end());
                break;
            }
        ContentContainerRequest request{"nfs", "as installed", "viv", "1", name, {}, kGeneratedVivBytes};
        auto whole = [&](const stdfs::path &folder, const std::string &origin) -> Error {
            const auto file = fs::findFile(folder, name);
            if (!file)
                return Error::success();
            auto viv = std::make_shared<VivArchive>();
            if (Error e = viv->open(*file))
                return e;
            request.sources = {{origin, std::move(viv), {}}};
            return Error::success();
        };
        if (Error e = whole(install, "install"))
            return e;
        if (request.sources.empty() && !cd.empty())
            if (Error e = whole(cd, "cd"))
                return e;
        if (request.sources.empty())
            request.sources.push_back({"empty", std::make_shared<VivArchive>(), {}});
        bool changed = false;
        for (size_t i = 0; i < layers.size(); ++i) {
            const ContentFolderLayer &layer = layers[i];
            const std::string origin = "layer " + std::to_string(i) + " " + layer.folder.generic_string();
            if (!layer.hidden.count(key)) {
                if (Error e = whole(layer.folder, origin))
                    return e;
                // A whole archive above every member folder needs no rebuilding.
                if (request.sources[0].origin == origin)
                    changed = false;
            }
            const auto own = archive.find(i);
            if (own == archive.end())
                continue;
            auto members = std::make_unique<ModDirectoryArchive>();
            if (Error e =
                    members->open(layer.folder / stdfs::path(std::u8string(own->second.begin(), own->second.end())),
                                  kGeneratedVivBytes))
                return Error::fail(layer.folder.generic_string() + ": " + e.message);
            ContentContainerSource source{origin, std::move(members), {}};
            for (const std::string &hidden : layer.hidden)
                if (hidden.size() > key.size() + 1 && hidden.compare(0, key.size() + 1, key + "/") == 0)
                    source.hidden.insert(hidden.substr(key.size() + 1));
            request.sources.push_back(std::move(source));
            changed = true;
        }
        if (!changed)
            continue;
        stdfs::path folder;
        if (Error e = generateContentContainer(request, writeMembers, cache, folder))
            return e;
        generated.push_back({folder, {}});
    }
    out = std::move(generated);
    return Error::success();
}

namespace {

// Folders' files at their tops only, the first folder's over the next's:
// where the programs and their patches are. Below, a mod's folder named as
// an archive (generatedLayers) would collide with the install's file for a
// whole stack.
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
    std::string describe() const override { return _inner.front()->describe(); }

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

// An empty folder in `folders` stands for none.
Error topFiles(const std::vector<stdfs::path> &folders, std::unique_ptr<Archive> &out) {
    std::vector<std::unique_ptr<Archive>> inner;
    for (const stdfs::path &folder : folders) {
        if (folder.empty())
            continue;
        auto archive = std::make_unique<ModDirectoryArchive>();
        if (Error e = archive->open(folder))
            return e;
        inner.push_back(std::move(archive));
    }
    out = std::make_unique<TopFiles>(std::move(inner));
    return Error::success();
}

} // namespace

Error reviewPatches(const ContentSession &session, const stdfs::path &install, const stdfs::path &cd,
                    ContentCodeReview &out) {
    ContentStack stack;
    std::unique_ptr<Archive> base;
    // NFS II SE's 3dfx program is on its CD alone.
    if (Error e = topFiles({install, cd}, base);
        e || (e = stack.add({"base", ContentKind::kBase, std::move(base), {}})))
        return e;
    for (const ModInfo &mod : session.plan().mountedMods()) {
        std::unique_ptr<Archive> files;
        if (Error e = topFiles({mod.folder}, files);
            e || (e = stack.add({"mod:" + mod.id, mod.kind, std::move(files), {}})))
            return Error::fail(mod.id + ": " + e.message);
    }
    ContentCodeReview review;
    // Which of the programs runs is chosen later.
    const auto isProgram = [](std::string_view name) { return name.ends_with(".exe"); };
    if (Error e = reviewContentPatches(session, std::move(stack), isProgram, review))
        return e;
    out = std::move(review);
    return Error::success();
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    limits.readBytes = 64 * 1024 * 1024;
    limits.readFiles = 4096;
    limits.writeBytes = 64 * 1024 * 1024;
    limits.writeFiles = 1024;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    limits.writable = [](std::string_view name) {
        // The guest's Windows finds a file within MAX_PATH (260) with the
        // install's own folder before it, which the 200 bytes leave room for.
        return portableContentScriptName(name) && !name.ends_with(".exe") && !name.ends_with(".dll") &&
               !name.ends_with(kContentPatchSuffix) && !name.ends_with(".lua");
    };
    return limits;
}

namespace {

// The files a script of the layer `top` reads: the layers up to it, then
// the install, then the CD.
ContentScriptFiles scriptFiles(const stdfs::path &install, const stdfs::path &cd,
                               const std::vector<ContentFolderLayer> &layers, size_t top) {
    std::vector<ContentFolderLayer> view(layers.begin(), layers.begin() + static_cast<std::ptrdiff_t>(top + 1));
    view.insert(view.begin(), ContentFolderLayer{install, {}});
    if (!cd.empty())
        view.insert(view.begin(), ContentFolderLayer{cd, {}});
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

} // namespace

Error scriptLayers(const ContentSession &session, const stdfs::path &install, const stdfs::path &cd,
                   const stdfs::path &savePath, const stdfs::path &cache, std::vector<ContentFolderLayer> &layers,
                   std::vector<std::string> &log) {
    const ContentScriptLimits limits = scriptLimits();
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
        const auto dataFile = contentScriptDataPath(savePath, script.localId);
        ContentScriptRun run{script.level, limits, nullptr, {}};
        if (Error e = loadContentScriptData(dataFile, 4 * limits.storedBytes + 64 * 1024, run.data))
            return Error::fail(script.mod + "'s script: " + e.message);
        const ContentScriptFiles files = scriptFiles(install, cd, next, at);
        run.files = &files;
        ContentScriptResult result;
        if (Error e = runContentScript(*script.bytes, std::string(kContentScriptName), run, result))
            return Error::fail(script.mod + "'s script: " + e.message);
        for (const std::string &line : result.log)
            lines.push_back(script.mod + ": " + line);
        if (!result.problem.empty())
            return Error::fail(script.mod + ": " + result.problem);
        if (result.data != run.data)
            if (Error e = saveContentScriptData(dataFile, result.data))
                return Error::fail(script.mod + "'s script: " + e.message);
        if (result.files.empty())
            continue;
        const ContentCacheDescriptor descriptor{"nfs", "as installed", "1", "script", "1", "files", script.digest, {}};
        stdfs::path kept;
        if (Error e = keepContentFiles(descriptor, result.files, cache, kept))
            return Error::fail(script.mod + "'s script: " + e.message);
        // What the player chose another mod's file for, the script's mod supplies none of.
        ContentFolderLayer written{kept, next[at].hidden};
        next.insert(next.begin() + static_cast<std::ptrdiff_t>(at + 1), std::move(written));
    }
    layers = std::move(next);
    log.insert(log.end(), lines.begin(), lines.end());
    return Error::success();
}

stdfs::path cdFolder(const GameTarget &target) {
    const GameInfo *game = findGame(target.gameId);
    const stdfs::path cd = findFolders(target.path, target.settings, game ? game->executable : "nfs3.exe").cd;
    std::error_code ec;
    if (cd.empty() || stdfs::equivalent(cd, target.path, ec))
        return {};
    return cd;
}

Error startContent(const GameTarget &target, std::vector<ContentFolderLayer> &layers, std::vector<std::string> *unmet) {
    layers.clear();
    if (!target.content)
        return Error::success();
    const stdfs::path cd = cdFolder(target);
    std::vector<ContentFolderLayer> generated;
    if (Error err = contentLayers(*target.content, target.path, cd, layers, unmet))
        return err;
    std::vector<std::string> printed;
    if (Error err =
            scriptLayers(*target.content, target.path, cd, target.savePath, target.savePath / "cache", layers, printed))
        return err;
    for (const std::string &line : printed)
        log::warning("Mod script, %s", line.c_str());
    if (Error err = generatedLayers(target.path, cd, layers, target.savePath / "cache", generated))
        return err;
    layers.insert(layers.end(), generated.begin(), generated.end());
    startSettingsFrom(target.savePath, target.gameSavePath);
    return Error::success();
}

} // namespace reluva::nfs
