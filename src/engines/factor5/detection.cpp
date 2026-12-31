// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/detection.h"

#include "common/fs.h"

#include <algorithm>
#include <system_error>

namespace reluva::factor5 {

namespace {

namespace stdfs = std::filesystem;

constexpr const char *kEngineId = "factor5";

// The folders in `dir`, sorted, so the first match is the same everywhere.
std::vector<stdfs::path> subfolders(const stdfs::path &dir) {
    std::vector<stdfs::path> out;
    std::error_code ec;
    for (const auto &e : stdfs::directory_iterator(dir, ec))
        if (e.is_directory(ec))
            out.push_back(e.path());
    std::stable_sort(out.begin(), out.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    return out;
}

std::vector<DetectedGame> detectIn(const FileLookup &files) {
    std::vector<DetectedGame> found = detectFromTable(kEngineId, detectionTable(), files);
    return found.empty() ? detectFromTable(kEngineId, fallbackTable(), files) : found;
}

stdfs::path cdDataIn(const stdfs::path &dir) {
    const std::string folder = cdDataFolder(folderLookup(dir));
    return folder.empty() ? stdfs::path() : fs::findDirectory(dir, folder).value_or(stdfs::path());
}

} // namespace

const std::vector<GameVariant> &detectionTable() {
    static const std::vector<GameVariant> kTable = {
        // The version is the readme's: the program calls itself 1.000. It
        // was linked on 28 June 1999.
        {kRogue,
         "Star Wars: Rogue Squadron 3D (English 1.3)",
         "en",
         "windows",
         {{kRogueProgram, "e8ca13d7e99b0ea4874c72563f470e98", 2492928},
          {"DATA/OUT/DATA.HDR", "c9472903de434457413a4bde4eb9871e", 96}}},
    };
    return kTable;
}

const std::vector<GameVariant> &fallbackTable() {
    static const std::vector<GameVariant> kTable = {
        {kRogue,
         "Star Wars: Rogue Squadron 3D (unknown release)",
         "",
         "windows",
         {{kRogueProgram, "", -1}, {"DATA/OUT/DATA.HDR", "", -1}}},
    };
    return kTable;
}

std::vector<DetectedGame> detectGames(const stdfs::path &dir) {
    return detectIn(folderLookup(dir));
}

// The installer copies the CD's ROGUE folder unchanged, but for the two bundles.
std::vector<DetectedGame> detectCd(const FileLookup &files) {
    return detectIn([&files](const std::string &name) { return files("ROGUE/" + name); });
}

std::string cdDataFolder(const FileLookup &files) {
    for (const char *folder : {kCdData, "DATA"})
        if (files(std::string(folder) + "/BUNDLE.000") && files(std::string(folder) + "/BUNDLE.001"))
            return folder;
    return {};
}

stdfs::path findCdData(const stdfs::path &install, const std::map<std::string, std::string> &settings) {
    const auto setting = settings.find("cdpath");
    if (setting != settings.end() && !setting->second.empty())
        return cdDataIn(install / setting->second);
    if (stdfs::path own = cdDataIn(install); !own.empty())
        return own;

    std::error_code ec;
    stdfs::path self = stdfs::absolute(install, ec).lexically_normal();
    if (!self.has_filename())
        self = self.parent_path();
    for (const stdfs::path &where : {install, self.parent_path()})
        for (const stdfs::path &dir : subfolders(where))
            if (stdfs::path found = cdDataIn(dir); !found.empty())
                return found;
    return {};
}

} // namespace reluva::factor5
