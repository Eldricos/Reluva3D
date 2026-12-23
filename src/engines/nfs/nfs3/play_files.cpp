// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/nfs3/play_files.h"

#include "common/fs.h"
#include "common/md5.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <string_view>

namespace reluva::nfs::nfs3 {

namespace {

// Gathers a group's files by name, and digests them in that order.
class Group {
public:
    explicit Group(std::string what) : _what(std::move(what)) {}

    void add(const std::string &name, const std::filesystem::path &file) { _files[fs::toLower(name)] = file; }

    PlayFiles digest() const {
        Md5 md5;
        for (const auto &[name, file] : _files) {
            // One that can't be read has no digest, and is no release's.
            const std::string line = name + " " + fs::md5File(file, 0).value_or("") + "\n";
            md5.update(line.data(), line.size());
        }
        return {_what, _files.size(), md5.hexDigest()};
    }

private:
    std::string _what;
    std::map<std::string, std::filesystem::path> _files;
};

Group named(const std::filesystem::path &install, const char *what, std::initializer_list<const char *> names) {
    Group group(what);
    for (const char *name : names)
        if (const auto file = fs::findFile(install, name))
            group.add(name, *file);
    return group;
}

// Cars and tracks as the game reads them: all but pictures (.qfs, .fsh),
// skies (.hrz) and sounds (.bnk, and the cars' speech, ipspch*.viv).
bool decidesPlay(const std::filesystem::path &file) {
    constexpr std::string_view kExtensions[] = {".viv", ".fce", ".txt", ".frd", ".col", ".bin", ".dat", ".can", ".ccm"};
    const std::string name = fs::toLower(file.filename().string());
    return !name.starts_with("ipspch") && std::any_of(std::begin(kExtensions), std::end(kExtensions),
                                                      [&](std::string_view e) { return name.ends_with(e); });
}

Group inFolders(const std::filesystem::path &install, const char *what, std::initializer_list<const char *> folders) {
    Group group(what);
    for (const char *folder : folders) {
        const auto root = fs::findDirectory(install, folder);
        if (!root)
            continue;
        std::error_code ec;
        for (std::filesystem::recursive_directory_iterator it(*root, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_regular_file(ec) && decidesPlay(it->path()))
                group.add(folder + ("/" + it->path().lexically_relative(*root).generic_string()), it->path());
    }
    return group;
}

// install.win's folders, by their places in it; its first two lines are
// the language's. The sounds, the music and the movies may be on the CD.
PlayFiles folderList(const std::filesystem::path &install) {
    constexpr int kLanguageLines = 2;
    PlayFiles list{"list of folders", 0, ""};
    Md5 md5;
    if (const auto file = fs::findFile(install, "install.win")) {
        list.count = 1;
        std::ifstream in(*file, std::ios::binary);
        std::string line;
        for (int n = 0; std::getline(in, line); ++n) {
            if (n < kLanguageLines)
                continue;
            line = fs::toLower(line);
            line.erase(std::find_if(line.begin(), line.end(), [](char c) { return c == '\r' || c == '\0'; }),
                       line.end());
            if (line.find("\\audio\\") != std::string::npos || line.find("\\movies\\") != std::string::npos)
                line.erase(0, line.find('\\'));
            md5.update(line.data(), line.size());
            md5.update("\n", 1);
        }
    }
    list.digest = md5.hexDigest();
    return list;
}

} // namespace

std::vector<PlayFiles> playFiles(const std::filesystem::path &install) {
    return {named(install, "programs", {"nfs3.exe", "eacsnd.dll"}).digest(),
            named(install, "renderers", {"voodooa.dll", "voodoo2a.dll"}).digest(),
            inFolders(install, "tracks", {"GameData/Tracks"}).digest(),
            inFolders(install, "cars", {"GameData/CarModel", "FeData/plac"}).digest(), folderList(install)};
}

const std::vector<PlayRelease> &playReleases() {
    // As `reluva-tool nfs play-files` prints them.
    const std::string programs = "4b1df4600458873903178927a0bf15bf";
    const std::string tracks = "4dbf1fdeb4e7effc459abe3ba39b4117";
    const std::string cars = "45650c7585adf6431f159da0501c7885";
    const std::string folders = "decfafe6ae4b4f2731e653cd09b23c69";
    static const std::vector<PlayRelease> kReleases = {
        {"Classics", {programs, "1b54d7234a03e0ce0fe2b51015b39dfb", tracks, cars, folders}},
        {"Classics, with the Voodoo3 patch", {programs, "bfbba2e37ecada2a22bdfe4415670d7c", tracks, cars, folders}},
    };
    return kReleases;
}

std::vector<std::string> earlierProgress(const std::filesystem::path &install) {
    constexpr std::string_view kOwnRecords = "131224f1f360fa00dd0913f6110a9b13"; // the Classics'
    std::vector<std::string> paths = {"fedata\\config\\config.dat", "fedata\\save"};
    if (const auto records = fs::findFile(install, "FeData/stats/records.dat");
        records && fs::md5File(*records, 0) != kOwnRecords)
        paths.push_back("fedata\\stats\\records.dat");
    return paths;
}

} // namespace reluva::nfs::nfs3
