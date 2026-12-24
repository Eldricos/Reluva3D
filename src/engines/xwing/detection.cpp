// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/detection.h"

#include "common/fs.h"

#include <algorithm>
#include <system_error>

namespace reluva::xwing {

namespace {

namespace stdfs = std::filesystem;

constexpr const char *kEngineId = "xwing";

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

} // namespace

const std::vector<GameVariant> &detectionTable() {
    static const std::vector<GameVariant> kTable = {
        // The program was linked on 4 March 1999; it shows "v 1.0".
        {kXwa,
         "Star Wars: X-Wing Alliance (English 1.0)",
         "en",
         "windows",
         {{kXwaProgram, "e85e7b143cb6993242e02b5b9a2aeaac", 2066944},
          {"TGSMUSH.DLL", "64f96f2361423d75ac22a490924e97d4", 147456}}},
    };
    return kTable;
}

const std::vector<GameVariant> &fallbackTable() {
    static const std::vector<GameVariant> kTable = {
        {kXwa,
         "Star Wars: X-Wing Alliance (unknown release)",
         "",
         "windows",
         {{kXwaProgram, "", -1}, {"TGSMUSH.DLL", "", -1}}},
    };
    return kTable;
}

std::vector<DetectedGame> detectGames(const stdfs::path &dir) {
    return detectIn(folderLookup(dir));
}

// The installer copies CD 1's ALLIANCE folder unchanged.
std::vector<DetectedGame> detectCd(const FileLookup &files) {
    return detectIn([&files](const std::string &name) { return files("ALLIANCE/" + name); });
}

// The install has a copy of DISK1.ID, so a CD is told by a movie only it
// has, too.
int cdNumber(const FileLookup &files) {
    if (files("DISK1.ID") && files("MOVIES/PROLOGUE.SNM"))
        return 1;
    if (files("DISK2.ID") && files("MOVIES/BATTLE1.SNM"))
        return 2;
    return 0;
}

std::array<stdfs::path, size_t(kCdCount)> findCds(const stdfs::path &install,
                                                  const std::map<std::string, std::string> &settings) {
    std::array<stdfs::path, size_t(kCdCount)> cds;
    std::array<bool, size_t(kCdCount)> settled{};
    for (int i = 0; i < kCdCount; ++i) {
        const auto setting = settings.find("cd" + std::to_string(i + 1) + "path");
        if (setting == settings.end() || setting->second.empty())
            continue;
        const stdfs::path cd = install / setting->second;
        settled[size_t(i)] = true;
        if (cdNumber(folderLookup(cd)) == i + 1)
            cds[size_t(i)] = cd;
    }
    const auto consider = [&](const stdfs::path &dir) {
        const int number = cdNumber(folderLookup(dir));
        if (number == 0 || settled[size_t(number - 1)])
            return;
        settled[size_t(number - 1)] = true;
        cds[size_t(number - 1)] = dir;
    };
    for (const stdfs::path &dir : subfolders(install))
        consider(dir);

    std::error_code ec;
    stdfs::path self = stdfs::absolute(install, ec).lexically_normal();
    if (!self.has_filename())
        self = self.parent_path();
    for (const stdfs::path &dir : subfolders(self.parent_path()))
        consider(dir);
    return cds;
}

std::string missingDiscs(const std::array<stdfs::path, size_t(kCdCount)> &cds) {
    if (!cds[0].empty() && !cds[1].empty())
        return {};
    const std::string what = cds[0].empty() && cds[1].empty() ? "Copies of CD 1 and CD 2 aren't"
                             : cds[0].empty()                 ? "A copy of CD 1 isn't"
                                                              : "A copy of CD 2 isn't";
    return "X-Wing Alliance reads its speech and movies from its CDs as it plays: CD 1 for the prologue, CD 2 for "
           "battles 1 to 7. " +
           what + " in this folder or beside it.";
}

} // namespace reluva::xwing
