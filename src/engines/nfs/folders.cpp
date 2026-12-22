// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/folders.h"

#include "common/content_folders.h"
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
    // A member of an archive (generatedLayers) is the archive's, or in a
    // folder named as it.
    const auto member = [](const std::filesystem::path &folder, std::string_view name) {
        const std::string key = normalizeArchiveName(name);
        const size_t end = key.rfind(".viv/");
        if (end == std::string::npos)
            return false;
        const auto archive = fs::findFile(folder, key.substr(0, end + 4));
        VivArchive viv;
        return archive && !viv.open(*archive) && viv.has(key.substr(end + 5));
    };
    return contentFolderLayers(session, {install, cd}, "Need for Speed", member, out, unmet);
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

Error reviewPatches(const ContentSession &session, const stdfs::path &install, const stdfs::path &cd,
                    ContentCodeReview &out) {
    // Which of the programs runs is chosen later; NFS II SE's 3dfx one is on its CD alone.
    return reviewFolderPatches(
        session, {install, cd}, [](std::string_view name) { return name.ends_with(".exe"); }, out);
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

Error scriptLayers(const ContentSession &session, const stdfs::path &install, const stdfs::path &cd,
                   const stdfs::path &savePath, const stdfs::path &cache, std::vector<ContentFolderLayer> &layers,
                   std::vector<std::string> &log) {
    return runContentFolderScripts(session, {install, cd}, {scriptLimits(), "nfs", savePath, cache}, layers, log);
}

stdfs::path cdFolder(const GameTarget &target) {
    const GameInfo *game = findGame(target.gameId);
    const stdfs::path cd = findFolders(target.path, target.settings, game ? game->executable : "nfs3.exe").cd;
    std::error_code ec;
    if (cd.empty() || stdfs::equivalent(cd, target.path, ec))
        return {};
    return cd;
}

Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet) {
    out = {};
    // Without a profile, the official layers the game plays (an add-on
    // kept apart, P9.2).
    if (!target.content)
        return officialFolderLayers(target.official, "Need for Speed", out.layers);
    std::vector<ContentFolderLayer> &layers = out.layers;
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
    out.patches = target.content->approvedPatches();
    return Error::success();
}

} // namespace reluva::nfs
