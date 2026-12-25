// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/netimmerse/alphateam/play_files.h"

#include "common/fs.h"
#include "common/md5.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <functional>
#include <map>
#include <system_error>

namespace reluva::netimmerse::alphateam {

namespace {

using FilesByName = std::map<std::string, std::filesystem::path>; // names in lower case

// The files right in the two folders whose name `wanted` picks, the save folder's before the game's.
FilesByName filesOf(const std::filesystem::path &game, const std::filesystem::path &save,
                    const std::function<bool(const std::filesystem::path &name)> &wanted) {
    FilesByName files;
    for (const std::filesystem::path &folder : {save, game}) {
        std::error_code ec;
        for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = fs::toLower(it->path().filename().string());
            if (it->is_regular_file(ec) && wanted(name))
                files.emplace(name, it->path());
        }
    }
    return files;
}

PlayFiles digested(const char *what, const FilesByName &files) {
    Md5 md5;
    for (const auto &[name, file] : files) {
        // One that can't be read has no digest, and is no release's.
        const std::string line = name + " " + fs::md5File(file, 0).value_or("") + "\n";
        md5.update(line.data(), line.size());
    }
    return {what, files.size(), md5.hexDigest()};
}

// The installer writes the first three and the rest only turn a device off or on.
constexpr std::array<const char *, 6> kOrdinarySettings = {"discpath",     "displaydescription", "displayguid",
                                                           "mousesupport", "musicsupport",       "soundsupport"};

} // namespace

std::vector<PlayFiles> playFiles(const std::filesystem::path &game, const std::filesystem::path &save) {
    return {digested("program", filesOf(game, save,
                                        [](const std::filesystem::path &name) {
                                            return name == "legoateam.exe" || name.extension() == ".dll";
                                        })),
            digested("archives", filesOf(game, save, [](const std::filesystem::path &name) {
                         return name.extension() == ".pac";
                     }))};
}

const std::vector<PlayRelease> &playReleases() {
    static const std::vector<PlayRelease> kReleases = {
        {"English", {"31c474048a2c487b9bb32057c301f6c0", "a81eca9427a278d875f562a3c703f451"}},
    };
    return kReleases;
}

std::vector<std::string> looseFiles(const std::filesystem::path &game, const std::filesystem::path &save) {
    const auto found = filesOf(game, save, [](const std::filesystem::path &name) {
        return name.extension() == ".puz" || name.extension() == ".fin" || name.extension() == ".nif" ||
               name == "uilayout.txt" || name == "categoryunits.txt";
    });
    std::vector<std::string> names;
    names.reserve(found.size());
    for (const auto &[name, file] : found)
        names.push_back(file.filename().string());
    return names;
}

std::vector<std::string> makersSettings(const std::filesystem::path &game, const std::filesystem::path &save) {
    auto file = save.empty() ? std::nullopt : fs::findFile(save, "Config.txt");
    if (!file)
        file = fs::findFile(game, "Config.txt");
    std::vector<std::string> names;
    if (!file)
        return names;
    // A line is a name, spaces or tabs, and what it's set to; one starting with # is a comment (0x10044400 in
    // LoadComp.dll).
    std::ifstream in(*file, std::ios::binary);
    for (std::string line; std::getline(in, line);) {
        const size_t start = line.find_first_not_of(" \t\r");
        if (start == std::string::npos || line[start] == '#')
            continue;
        const std::string name = line.substr(start, line.find_first_of(" \t\r", start) - start);
        if (std::find(kOrdinarySettings.begin(), kOrdinarySettings.end(), fs::toLower(name)) == kOrdinarySettings.end())
            names.push_back(name);
    }
    return names;
}

} // namespace reluva::netimmerse::alphateam
