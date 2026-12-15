// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/filesystem.h"

#include "common/fs.h"
#include "common/mod_directory_archive.h"
#include "engines/age/formats/ar_archive.h"

#include <algorithm>
#include <array>
#include <memory>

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
    if (archives.size() >= kPrioritiesPerFolder - 1)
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

Error mountContentGame(SearchSet &set, const std::filesystem::path &install, const ContentSession &session,
                       std::vector<std::string> &warnings) {
    SearchSet next;
    if (Error err = mountInstall(next, install, false, warnings))
        return err;
    // The game has no mod mechanism of its own: every layer, a mod's or an
    // official one, is a folder the game reads as it reads its own.
    const auto open = [&](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
        if (layer.kind == ContentKind::kNativeMod || layer.kind == ContentKind::kEnhancement)
            return Error::fail("Midtown Madness 2 can't play " + layer.id + " as its own kind of mod");
        return openGameFolder(layer.folder, layer.mod != nullptr, warnings, out);
    };
    if (Error err = mountContentSession(session, next, kPrioritiesPerFolder, kPrioritiesPerFolder, open, &warnings))
        return err;
    set = std::move(next);
    return Error::success();
}

} // namespace reluva::age
