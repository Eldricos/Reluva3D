// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/netimmerse/alphateam/content.h"

#include "common/archive.h"
#include "common/content_folders.h"
#include "common/content_generated.h"
#include "common/content_patch.h"
#include "common/fs.h"
#include "common/mod_directory_archive.h"
#include "engines/netimmerse/formats/pac_archive.h"

#include <map>
#include <memory>
#include <set>

namespace reluva::netimmerse::alphateam {

namespace stdfs = std::filesystem;

namespace {

// The largest a rebuilt archive may be: Ambient.pac, the largest, is
// 127 MB, and every member is read before the archive is written.
constexpr uint64_t kGeneratedPacBytes = 512ull * 1024 * 1024;

// The release's archives at its top, by normalized name, as it spells
// them; never one of code.
std::map<std::string, std::string> releaseArchives(const stdfs::path &release) {
    std::map<std::string, std::string> out;
    std::error_code ec;
    for (stdfs::directory_iterator it(release, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = it->path().filename().string();
        const std::string key = normalizeArchiveName(name);
        if (it->is_regular_file(ec) && key.ends_with(".pac") && !isCode(key))
            out.emplace(key, name);
    }
    return out;
}

} // namespace

std::set<std::string> releaseMembers(const stdfs::path &release) {
    const std::map<std::string, std::string> archives = releaseArchives(release);
    std::set<std::string> out;
    for (const auto &[key, name] : archives) {
        PacArchive pac;
        if (!pac.open(release / name))
            for (const PacArchive::Entry &entry : pac.entries())
                out.insert(normalizeArchiveName(entry.name));
    }
    // Ambient.pac and LMap.pac each list an empty entry named as
    // themselves (docs: formats/pac.md): the name is the archive's.
    for (const auto &[key, name] : archives)
        out.erase(key);
    return out;
}

bool isCode(std::string_view name) {
    return name.ends_with(".exe") || name.ends_with(".dll") || name == "bhvr.pac";
}

Error contentLayers(const ContentSession &session, const stdfs::path &release, std::vector<ContentFolderLayer> &out,
                    std::vector<std::string> *unmet) {
    // A member of an archive at the top (generatedLayers) is the archive's,
    // or in a folder named as it.
    const auto member = [](const stdfs::path &folder, std::string_view name) {
        const std::string key = normalizeArchiveName(name);
        const size_t slash = key.find('/');
        if (slash == std::string::npos || !std::string_view(key).substr(0, slash).ends_with(".pac"))
            return false;
        const auto archive = fs::findFile(folder, key.substr(0, slash));
        PacArchive pac;
        return archive && !pac.open(*archive) && pac.has(key.substr(slash + 1));
    };
    return contentFolderLayers(session, {release}, "LEGO Alpha Team", member, out, unmet);
}

Error generatedLayers(const stdfs::path &release, const std::vector<ContentFolderLayer> &layers,
                      const stdfs::path &cache, std::vector<ContentFolderLayer> &out) {
    const std::map<std::string, std::string> archives = releaseArchives(release);
    std::vector<ContentFolderLayer> generated;
    for (const auto &[key, name] : archives) {
        auto released = std::make_shared<PacArchive>();
        if (Error e = released->open(release / name))
            return e;
        ContentContainerRequest request{"netimmerse/legoalphateam", "as installed", "pac", "1", name, {},
                                        kGeneratedPacBytes};
        request.sources.push_back({"release", released, {}});
        bool changed = false;
        std::error_code ec;
        for (size_t i = 0; i < layers.size(); ++i) {
            const ContentFolderLayer &layer = layers[i];
            const std::string origin = "layer " + std::to_string(i) + " " + layer.folder.generic_string();
            if (!layer.hidden.contains(key))
                if (const auto file = fs::findFile(layer.folder, name)) {
                    auto whole = std::make_shared<PacArchive>();
                    if (Error e = whole->open(*file))
                        return e;
                    request.sources = {{origin, std::move(whole), {}}};
                    // A whole archive above every member folder needs no rebuilding.
                    changed = false;
                }
            if (const auto folder = fs::findDirectory(layer.folder, name)) {
                auto members = std::make_shared<ModDirectoryArchive>();
                if (Error e = members->open(*folder, kGeneratedPacBytes))
                    return Error::fail(layer.folder.generic_string() + ": " + e.message);
                ContentContainerSource source{origin, std::move(members), {}};
                for (const std::string &hidden : layer.hidden)
                    if (hidden.size() > key.size() + 1 && hidden.starts_with(key + "/"))
                        source.hidden.insert(hidden.substr(key.size() + 1));
                request.sources.push_back(std::move(source));
                changed = true;
            }
            // Loose at the layer's top, the game would read one before
            // any archive's, whatever the layers' order (GameProcess):
            // here it takes its layer's place, above the folder of members.
            std::set<std::string> loose;
            for (stdfs::directory_iterator it(layer.folder, ec), end; !ec && it != end; it.increment(ec)) {
                const std::string member = normalizeArchiveName(it->path().filename().string());
                if (it->is_regular_file(ec) && released->has(member) && !archives.contains(member) &&
                    !layer.hidden.contains(member))
                    loose.insert(member);
            }
            if (loose.empty())
                continue;
            auto top = std::make_shared<ModDirectoryArchive>();
            if (Error e = top->open(layer.folder, kGeneratedPacBytes))
                return Error::fail(layer.folder.generic_string() + ": " + e.message);
            ContentContainerSource source{origin + " loose", top, {}};
            for (const std::string &listed : top->list())
                if (!loose.contains(normalizeArchiveName(listed)))
                    source.hidden.insert(normalizeArchiveName(listed));
            request.sources.push_back(std::move(source));
            changed = true;
        }
        if (!changed)
            continue;
        const auto write = [&released](const std::vector<ContentContainerMember> &members, std::vector<uint8_t> &pac) {
            std::vector<PacMember> files;
            for (const ContentContainerMember &member : members) {
                const PacArchive::Entry *own = released->entry(member.name);
                files.push_back({member.name, member.bytes, own ? own->modified : 0});
            }
            return writePac(files, pac);
        };
        stdfs::path folder;
        if (Error e = generateContentContainer(request, write, cache, folder))
            return e;
        generated.push_back({folder, {}});
    }
    out = std::move(generated);
    return Error::success();
}

Error reviewPatches(const ContentSession &session, const stdfs::path &game, ContentCodeReview &out) {
    // The behaviours, which the game's own loader maps, by their names in Bhvr.pac.
    std::vector<std::unique_ptr<Archive>> below;
    auto behaviours = std::make_unique<PacArchive>();
    if (const auto pac = fs::findFile(game, "Bhvr.pac"); pac && !behaviours->open(*pac))
        below.push_back(std::move(behaviours));
    return reviewFolderPatches(
        session, {game}, [](std::string_view name) { return name.ends_with(".exe") || name.ends_with(".dll"); }, out,
        std::move(below));
}

ContentScriptLimits scriptLimits() {
    ContentScriptLimits limits;
    limits.scriptBytes = 256 * 1024;
    limits.memoryBytes = 64 * 1024 * 1024;
    // A few seconds' work at the start.
    limits.steps = 200'000'000;
    // An archive whole: Ambient.pac is 127 MB.
    limits.readBytes = 256 * 1024 * 1024;
    limits.readFiles = 4096;
    limits.writeBytes = 256 * 1024 * 1024;
    limits.writeFiles = 4096;
    limits.options = 32;
    limits.storedBytes = 64 * 1024;
    limits.writable = [](std::string_view name) {
        return portableContentScriptName(name) && !isCode(name) && !name.starts_with("bhvr.pac/") &&
               !name.ends_with(kContentPatchSuffix) && !name.ends_with(".lua");
    };
    return limits;
}

ContentLayout contentLayout(const stdfs::path &release) {
    ContentLayout layout;
    layout.game = "LEGO Alpha Team";
    const std::map<std::string, std::string> archives = releaseArchives(release);
    std::vector<std::string> members;
    std::set<std::string> seen;
    for (const auto &[key, name] : archives)
        seen.insert(key);
    for (const auto &[key, name] : archives) {
        layout.folders.push_back(name);
        layout.files.push_back(name);
        // The game opens each member loose at its top before the archives.
        PacArchive pac;
        if (!pac.open(release / name))
            for (const PacArchive::Entry &entry : pac.entries())
                if (seen.insert(normalizeArchiveName(entry.name)).second)
                    members.push_back(entry.name);
    }
    layout.files.insert(layout.files.end(), members.begin(), members.end());
    return layout;
}

Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet,
                   std::vector<std::string> *log) {
    out = {};
    if (!target.content)
        return Error::success();
    out.patches = target.content->approvedPatches();
    std::vector<ContentFolderLayer> found;
    if (Error e = contentLayers(*target.content, target.path, found, unmet))
        return e;
    std::vector<std::string> printed;
    // The save folder keeps names starting with ".reluva-" from the game
    // (GameProcess).
    const stdfs::path cache = target.savePath / ".reluva-cache";
    if (Error e = runContentFolderScripts(*target.content, {target.path},
                                          {scriptLimits(), "netimmerse", target.savePath, cache}, found, printed))
        return e;
    std::vector<ContentFolderLayer> generated;
    if (Error e = generatedLayers(target.path, found, cache, generated))
        return e;
    found.insert(found.end(), generated.begin(), generated.end());
    out.layers = std::move(found);
    if (log)
        log->insert(log->end(), printed.begin(), printed.end());
    return Error::success();
}

} // namespace reluva::netimmerse::alphateam
