// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/filesystem.h"

#include "common/fs.h"
#include "common/mod_directory_archive.h"
#include "engines/age/formats/ar_archive.h"

#include <algorithm>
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

Error mountInstall(SearchSet &set, const std::filesystem::path &install, std::vector<std::string> &warnings) {
    if (archivesIn(install).empty())
        return Error::fail("No .ar archives in " + install.string());
    std::vector<ContentLayerArchive> opened;
    if (Error err = openGameFolder(install, false, warnings, opened))
        return err;
    for (auto &entry : opened)
        set.add(std::move(entry.archive), entry.rank);
    return Error::success();
}

} // namespace

Error openGameFolder(const std::filesystem::path &dir, bool modFolder, std::vector<std::string> &warnings,
                     std::vector<ContentLayerArchive> &out) {
    const auto archives = archivesIn(dir);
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

Error mountGame(SearchSet &set, const std::filesystem::path &install, std::vector<std::string> &warnings) {
    SearchSet next;
    if (Error err = mountInstall(next, install, warnings))
        return err;
    set = std::move(next);
    return Error::success();
}

Error mountContentGame(SearchSet &set, const std::filesystem::path &install, const ContentSession &session,
                       std::vector<std::string> &warnings) {
    SearchSet next;
    if (Error err = mountInstall(next, install, warnings))
        return err;
    // The game has no mod mechanism of its own: every layer, a mod's or an
    // official one, is a folder the game reads as it reads its own.
    const auto open = [&](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
        if (layer.kind == ContentKind::kNativeMod || layer.kind == ContentKind::kEnhancement)
            return Error::fail("Midtown Madness 2 can't play " + layer.id + " as its own kind of mod");
        return openGameFolder(layer.folder, layer.mod != nullptr, warnings, out);
    };
    if (Error err = mountContentSession(session, next, kPrioritiesPerFolder, kPrioritiesPerFolder, open))
        return err;
    set = std::move(next);
    return Error::success();
}

} // namespace reluva::age
