// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/eliteforce/play_files.h"

#include "common/fs.h"
#include "common/md5.h"
#include "engines/idtech3/games.h"

#include <algorithm>
#include <map>
#include <set>
#include <system_error>

namespace reluva::idtech3::eliteforce {

namespace {

using FilesByName = std::map<std::string, std::filesystem::path>;

PlayFiles digested(const char *what, const FilesByName &files) {
    Md5 md5;
    for (const auto &[name, file] : files) {
        // One that can't be read has no digest, and is no release's.
        const std::string line = name + " " + fs::md5File(file, 0).value_or("") + "\n";
        md5.update(line.data(), line.size());
    }
    return {what, files.size(), md5.hexDigest()};
}

const GameInfo &game() {
    return *findGame("stvef");
}

} // namespace

std::vector<PlayFiles> playFiles(const std::filesystem::path &install, const std::filesystem::path &save,
                                 bool expansion) {
    FilesByName code;
    const std::filesystem::path dir = singlePlayerDir(install, game(), expansion);
    if (!dir.empty())
        for (const std::string &name : {game().spGameDll, game().spUiDll})
            if (const auto file = fs::findFile(dir, name))
                code.emplace(name, *file);
    FilesByName paks;
    for (const bool saved : {false, true}) {
        const auto folder = saved && save.empty() ? std::nullopt : fs::findDirectory(saved ? save : install, "baseEF");
        if (!folder)
            continue;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(*folder, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = fs::toLower(it->path().filename().string());
            if (!it->is_regular_file(ec) || fs::toLower(it->path().extension().string()) != ".pk3" ||
                (!saved && !expansion && name == kExpansionPak))
                continue;
            paks.emplace((saved ? "saved/" : "") + name, it->path());
        }
    }
    return {digested("game code", code), digested("paks", paks)};
}

const std::vector<PlayRelease> &playReleases() {
    // The Expansion Pack brings pak1 and pak2 as patch 1.2 does.
    static const std::vector<PlayRelease> kReleases = {
        {"Elite Force 1.2", {"6398be5ea57f968bcabe03024a8c2bc5", "0cfc75ca72b724522d7671ee96d2a043"}},
        {"Elite Force 1.2 with the Expansion Pack",
         {"8c2902ce1286744f57e21974ebef04e6", "be49c730c376b8267b1d915ffdb4a15a"}},
    };
    return kReleases;
}

std::vector<std::string> looseData(const std::filesystem::path &install, const std::filesystem::path &save) {
    // The paks' own top folders, but for those of pictures and sounds
    // alone: a loose file is read before any pak's.
    static const std::set<std::string> kData = {"ext_data", "maps",    "models", "real_scripts",
                                                "scripts",  "sprites", "vm"};
    std::vector<std::string> found;
    for (const std::filesystem::path &root : {install, save}) {
        const auto folder = root.empty() ? std::nullopt : fs::findDirectory(root, "baseEF");
        if (!folder)
            continue;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(*folder, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = it->path().filename().string();
            if (!it->is_directory(ec) || !kData.count(fs::toLower(name)))
                continue;
            std::error_code inner;
            for (std::filesystem::recursive_directory_iterator file(it->path(), inner), last; !inner && file != last;
                 file.increment(inner))
                if (file->is_regular_file(inner)) {
                    found.push_back("baseEF/" + name);
                    break;
                }
        }
    }
    std::sort(found.begin(), found.end());
    found.erase(std::unique(found.begin(), found.end()), found.end());
    return found;
}

} // namespace reluva::idtech3::eliteforce
