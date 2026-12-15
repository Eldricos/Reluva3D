// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/filesystem.h"

#include "common/content_generated.h"
#include "common/content_patch.h"
#include "common/fs.h"
#include "common/mod_directory_archive.h"
#include "engines/age/formats/ar_archive.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>

namespace reluva::age {

namespace {

std::vector<std::filesystem::path> archivesIn(const std::filesystem::path &dir) {
    std::vector<std::filesystem::path> archives;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (fs::toLower(it->path().extension().string()) == ".ar" && it->is_regular_file(ec))
            archives.push_back(it->path());
    std::sort(archives.begin(), archives.end(), [](const auto &a, const auto &b) {
        return fs::toLower(a.filename().string()) < fs::toLower(b.filename().string());
    });
    return archives;
}

Error openFolder(const std::filesystem::path &dir, const std::vector<std::filesystem::path> &archives, bool modFolder,
                 std::vector<std::string> &warnings, std::vector<ContentLayerArchive> &out);

Error mountInstall(SearchSet &set, const std::filesystem::path &install, bool addOns,
                   std::vector<std::string> &warnings) {
    auto archives = archivesIn(install);
    if (!addOns)
        std::erase_if(archives, [](const auto &path) { return !ownArchive(path.filename().string()); });
    if (archives.empty())
        return Error::fail("No .ar archives in " + install.string());
    std::vector<ContentLayerArchive> opened;
    if (Error err = openFolder(install, archives, false, warnings, opened))
        return err;
    // Nor are the add-ons' bytes read as loose files.
    if (!addOns)
        opened.back().archive = hideContentNames(std::move(opened.back().archive), [](std::string_view name) {
            return name.find('/') == std::string_view::npos && name.ends_with(".ar") && !ownArchive(name);
        });
    for (auto &entry : opened)
        set.add(std::move(entry.archive), entry.rank);
    return Error::success();
}

Error openFolder(const std::filesystem::path &dir, const std::vector<std::filesystem::path> &archives, bool modFolder,
                 std::vector<std::string> &warnings, std::vector<ContentLayerArchive> &out) {
    // Ranks 1 to its archives', then its loose files; the last of the
    // folder's span is a script's files' (kScriptRank).
    if (archives.size() >= kPrioritiesPerFolder - 2)
        return Error::fail("Too many .ar files in " + dir.string());
    std::vector<ContentLayerArchive> opened;
    int rank = 0;
    for (const auto &p : archives) {
        auto ar = std::make_unique<ArArchive>();
        if (Error err = ar->open(p)) {
            warnings.push_back(err.message);
            continue;
        }
        opened.push_back({std::move(ar), ++rank});
    }

    // The loose files, above the archives. They include the archives
    // themselves and the program's files, which is harmless.
    std::unique_ptr<Archive> loose;
    if (modFolder) {
        auto mod = std::make_unique<ModDirectoryArchive>();
        if (Error err = mod->open(dir))
            return err;
        loose = std::move(mod);
    } else {
        auto plain = std::make_unique<DirectoryArchive>();
        if (Error err = plain->open(dir))
            return err;
        loose = std::move(plain);
    }
    opened.push_back({std::move(loose), ++rank});
    for (auto &entry : opened)
        out.push_back(std::move(entry));
    return Error::success();
}

} // namespace

bool ownArchive(std::string_view name) {
    // The retail archives (formats/ar.md); the game reads any other .ar
    // in its folder too.
    constexpr std::array<std::string_view, 4> kOwn = {"mm2core.ar", "mm2tex.ar", "mm2aud.ar", "mm2audex.ar"};
    const std::string lower = fs::toLower(name);
    return std::find(kOwn.begin(), kOwn.end(), lower) != kOwn.end();
}

ContentLayout mm2ContentLayout() {
    ContentLayout layout;
    layout.game = "Midtown Madness 2";
    // The top folders of the retail archives' members (formats/ar.md).
    layout.folders = {"anim", "aud", "bound", "city", "geometry", "jpg", "race", "scene", "texture", "tune"};
    layout.files = {"*.ar"};
    return layout;
}

std::vector<std::filesystem::path> addOnArchivesIn(const std::filesystem::path &install) {
    auto archives = archivesIn(install);
    std::erase_if(archives, [](const auto &path) { return ownArchive(path.filename().string()); });
    return archives;
}

Error openGameFolder(const std::filesystem::path &dir, bool modFolder, std::vector<std::string> &warnings,
                     std::vector<ContentLayerArchive> &out) {
    return openFolder(dir, archivesIn(dir), modFolder, warnings, out);
}

Error mountGame(SearchSet &set, const std::filesystem::path &install, std::vector<std::string> &warnings) {
    SearchSet next;
    if (Error err = mountInstall(next, install, true, warnings))
        return err;
    set = std::move(next);
    return Error::success();
}

namespace {

constexpr int kScriptRank = kPrioritiesPerFolder - 1;

// The session's files as the game reads them, its mods' scripts' files
// each just above its mod; with `top`, only the layers up to that one.
Error mountUpTo(SearchSet &set, const std::filesystem::path &install, const ContentSession &session,
                std::vector<std::string> &warnings, const ScriptFolders &scripts, const std::string *top) {
    std::set<std::string> shown;
    for (const ContentSearchLayer &layer : contentSearchLayers(session)) {
        shown.insert(layer.id);
        if (top && layer.id == *top)
            break;
    }
    if (top && !shown.contains(*top))
        return Error::fail(*top + " isn't in the profile");
    SearchSet next;
    if (Error err = mountInstall(next, install, false, warnings))
        return err;
    // The game has no mod mechanism of its own: every layer, a mod's or an
    // official one, is a folder the game reads as it reads its own.
    const auto open = [&](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
        if (layer.kind == ContentKind::kNativeMod || layer.kind == ContentKind::kEnhancement)
            return Error::fail("Midtown Madness 2 can't play " + layer.id + " as its own kind of mod");
        if (!shown.contains(layer.id))
            return Error::success();
        if (Error err = openGameFolder(layer.folder, layer.mod != nullptr, warnings, out))
            return err;
        if (const auto it = scripts.find(layer.id); it != scripts.end()) {
            auto written = std::make_unique<ModDirectoryArchive>();
            if (Error err = written->open(it->second))
                return err;
            out.push_back({std::move(written), kScriptRank});
        }
        return Error::success();
    };
    if (Error err = mountContentSession(session, next, kPrioritiesPerFolder, kPrioritiesPerFolder, open, &warnings))
        return err;
    set = std::move(next);
    return Error::success();
}

// A file from `view`, at most `limit` bytes of it.
Error readUpTo(const SearchSet &view, const std::string &name, uint64_t limit,
               std::optional<std::vector<uint8_t>> &out) {
    const Archive *archive = view.find(name);
    if (!archive) {
        out.reset();
        return Error::success();
    }
    std::vector<uint8_t> bytes;
    std::unique_ptr<ContentReader> reader;
    const uint64_t budget = limit == UINT64_MAX ? limit : limit + 1;
    if (!archive->openReader(name, {budget, budget}, reader)) {
        if (reader->size() > limit)
            return Error::fail(name + " is larger than a script may read");
        if (Error err = reader->read(reader->size(), bytes))
            return err;
    } else {
        // An archive's members are read whole; the largest is about 4 MB.
        if (Error err = archive->read(name, bytes))
            return err;
        if (bytes.size() > limit)
            return Error::fail(name + " is larger than a script may read");
    }
    out = std::move(bytes);
    return Error::success();
}

// What's in `folder` ("" or ending in '/') of `view`: files, and folders ending in '/'.
std::vector<std::string> listIn(const SearchSet &view, const std::string &folder) {
    std::set<std::string> names;
    for (const std::string &file : view.list()) {
        const std::string name = normalizeArchiveName(file);
        if (!name.starts_with(folder))
            continue;
        const std::string rest = name.substr(folder.size());
        const auto slash = rest.find('/');
        names.insert(slash == std::string::npos ? rest : rest.substr(0, slash + 1));
    }
    return {names.begin(), names.end()};
}

} // namespace

Error mountContentGame(SearchSet &set, const std::filesystem::path &install, const ContentSession &session,
                       std::vector<std::string> &warnings, const ScriptFolders &scripts) {
    return mountUpTo(set, install, session, warnings, scripts, nullptr);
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
        // Kept as files on the player's disk, Windows' included, which keeps
        // none of these characters.
        if (name.size() > 200 || name.find_first_of("<>:\"|?*\\") != std::string_view::npos)
            return false;
        for (size_t start = 0; start <= name.size();) {
            const size_t end = (std::min)(name.find('/', start), name.size());
            const std::string_view part = name.substr(start, end - start);
            if (part.ends_with('.') || part.ends_with(' '))
                return false;
            start = end + 1;
        }
        for (const char c : name)
            if (static_cast<unsigned char>(c) < 0x20)
                return false;
        // What runs as code, which only the player's agreement may add.
        return !name.ends_with(".exe") && !name.ends_with(".dll") && !name.ends_with(kContentPatchSuffix) &&
               !name.ends_with(".lua");
    };
    return limits;
}

Error runContentScripts(const ContentSession &session, const std::filesystem::path &install,
                        const std::filesystem::path &savePath, const std::filesystem::path &cache, ScriptFolders &out,
                        std::vector<std::string> &log) {
    const ContentScriptLimits limits = scriptLimits();
    ScriptFolders written;
    std::vector<std::string> lines;
    for (const ContentApprovedScript &script : session.approvedScripts()) {
        const std::string layer = "mod:" + script.localId;
        std::vector<std::string> warnings;
        auto view = std::make_shared<SearchSet>();
        if (Error e = mountUpTo(*view, install, session, warnings, written, &layer))
            return Error::fail(script.mod + "'s script: " + e.message);
        const ContentScriptFiles files{
            [view](const std::string &name, uint64_t limit, std::optional<std::vector<uint8_t>> &bytes) {
                return readUpTo(*view, name, limit, bytes);
            },
            [view](const std::string &folder) { return listIn(*view, folder); }};
        const auto dataFile = contentScriptDataPath(savePath, script.localId);
        ContentScriptRun run{script.level, limits, &files, {}};
        if (Error e = loadContentScriptData(dataFile, 4 * limits.storedBytes + 64 * 1024, run.data))
            return Error::fail(script.mod + "'s script: " + e.message);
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
        const ContentCacheDescriptor descriptor{"age", "as installed", "1", "script", "1", "files", script.digest, {}};
        std::filesystem::path kept;
        if (Error e = keepContentFiles(descriptor, result.files, cache, kept))
            return Error::fail(script.mod + "'s script: " + e.message);
        written[layer] = kept;
    }
    out = std::move(written);
    log.insert(log.end(), lines.begin(), lines.end());
    return Error::success();
}

} // namespace reluva::age
