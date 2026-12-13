// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/folders.h"

#include "common/content_generated.h"
#include "common/content_names.h"
#include "common/content_search.h"
#include "common/fs.h"
#include "common/mod_directory_archive.h"
#include "engines/nfs/formats/viv.h"

#include <algorithm>
#include <map>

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
                    std::vector<ContentFolderLayer> &out, std::vector<std::string> *unmet) {
    auto search = contentSearchLayers(session);
    for (const ContentSearchLayer &layer : search)
        if (!layer.mod ||
            (layer.kind != ContentKind::kCommunityOverlay && layer.kind != ContentKind::kCompatibilityPatch))
            return Error::fail("Need for Speed can't play " + layer.id + ": only mods that add or replace files");
    auto notes = applyResourceChoices(session, search, [&](const ContentSearchLayer *layer, std::string_view name) {
        // As the program finds it: whatever the case, and never a layer's
        // own manifest, which a choice can't name. A member of an archive
        // (generatedLayers) is the archive's, or in a folder named as it.
        const std::filesystem::path &folder = layer ? layer->folder : install;
        if (fs::findFile(folder, name))
            return true;
        const std::string key = normalizeArchiveName(name);
        const size_t end = key.rfind(".viv/");
        if (end == std::string::npos)
            return false;
        const auto archive = fs::findFile(folder, key.substr(0, end + 4));
        VivArchive viv;
        return archive && !viv.open(*archive) && viv.has(key.substr(end + 5));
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

Error generatedLayers(const stdfs::path &install, const std::vector<ContentFolderLayer> &layers,
                      const stdfs::path &cache, std::vector<ContentFolderLayer> &out) {
    // Normalized archive name -> each layer's member folder of it, by the layer's spelling.
    std::map<std::string, std::map<size_t, std::string>> archives;
    for (size_t i = 0; i < layers.size(); ++i)
        for (const auto &[key, name] : memberFolders(layers[i].folder))
            archives[key][i] = name;
    std::vector<ContentFolderLayer> generated;
    for (const auto &[key, archive] : archives) {
        // Spelled as the install has it, so the game lists it so.
        std::string name = archive.begin()->second;
        if (const auto installed = fs::findFile(install, name)) {
            const auto relative = installed->lexically_relative(install).generic_u8string();
            name.assign(relative.begin(), relative.end());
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

// A folder's files at its top only: where the programs and their patches
// are. Below, a mod's folder named as an archive (generatedLayers) would
// collide with the install's file for a whole stack.
class TopFiles : public Archive {
public:
    explicit TopFiles(std::unique_ptr<Archive> inner) : _inner(std::move(inner)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (std::string &name : _inner->list())
            if (top(name))
                out.push_back(std::move(name));
        return out;
    }
    // The stack reads only names it was listed.
    bool has(std::string_view name) const override { return _inner->has(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override { return _inner->read(name, out); }
    Error openReader(std::string_view name, ContentReadBudget budget,
                     std::unique_ptr<ContentReader> &out) const override {
        return _inner->openReader(name, budget, out);
    }
    std::string describe() const override { return _inner->describe(); }

private:
    static bool top(std::string_view name) { return name.find_first_of("/\\") == std::string_view::npos; }
    std::unique_ptr<Archive> _inner;
};

Error topFiles(const stdfs::path &folder, std::unique_ptr<Archive> &out) {
    auto archive = std::make_unique<ModDirectoryArchive>();
    if (Error e = archive->open(folder))
        return e;
    out = std::make_unique<TopFiles>(std::move(archive));
    return Error::success();
}

} // namespace

Error reviewPatches(const ContentSession &session, const stdfs::path &install, ContentCodeReview &out) {
    ContentStack stack;
    std::unique_ptr<Archive> base;
    if (Error e = topFiles(install, base); e || (e = stack.add({"base", ContentKind::kBase, std::move(base), {}})))
        return e;
    for (const ModInfo &mod : session.plan().mountedMods()) {
        std::unique_ptr<Archive> files;
        if (Error e = topFiles(mod.folder, files);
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

Error startContent(const GameTarget &target, std::vector<ContentFolderLayer> &layers, std::vector<std::string> *unmet) {
    layers.clear();
    if (!target.content)
        return Error::success();
    std::vector<ContentFolderLayer> generated;
    if (Error err = contentLayers(*target.content, target.path, layers, unmet))
        return err;
    if (Error err = generatedLayers(target.path, layers, target.savePath / "cache", generated))
        return err;
    layers.insert(layers.end(), generated.begin(), generated.end());
    startSettingsFrom(target.savePath, target.gameSavePath);
    return Error::success();
}

} // namespace reluva::nfs
