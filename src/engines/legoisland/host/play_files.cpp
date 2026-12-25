// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legoisland/host/play_files.h"

#include "common/fs.h"
#include "common/md5.h"
#include "engines/legoisland/detection.h"

#include <map>
#include <optional>
#include <string>
#include <system_error>

namespace reluva::legoisland {

namespace {

constexpr const char *kWorldsFolder = "lego/data";

using FilesByName = std::map<std::string, std::filesystem::path>; // names in lower case

PlayFiles digested(const char *what, const FilesByName &files) {
    Md5 md5;
    for (const auto &[name, file] : files) {
        // One that can't be read has no digest, and is no release's.
        const std::string line = name + " " + fs::md5File(file, 0).value_or("") + "\n";
        md5.update(line.data(), line.size());
    }
    return {what, files.size(), md5.hexDigest()};
}

} // namespace

std::vector<PlayFiles> playFiles(const std::filesystem::path &game, const std::filesystem::path &save) {
    // Reluva loads the programs itself, from the game's folder alone.
    FilesByName programs;
    for (const char *name : {"isle.exe", "lego1.dll"})
        if (const auto file = fs::findFile(game, name))
            programs.emplace(name, *file);

    FilesByName worlds;
    FilesByName scripts;
    for (const std::filesystem::path &folder : {save, game}) {
        if (folder.empty())
            continue;
        // The game asks for a world's animations by the world's name, so one it came without could be added.
        if (const auto data = fs::findDirectory(folder, kWorldsFolder)) {
            std::error_code ec;
            for (std::filesystem::directory_iterator it(*data, ec), end; !ec && it != end; it.increment(ec)) {
                const std::filesystem::path name = fs::toLower(it->path().filename().string());
                if (it->is_regular_file(ec) && (name.extension() == ".dta" || name.extension() == ".wdb"))
                    worlds.emplace(name.string(), it->path());
            }
        }
        for (const std::string &name : cdScripts())
            if (const auto file = fs::findFile(folder, "lego/scripts/" + name))
                scripts.emplace(fs::toLower(name), *file);
    }
    return {digested("programs", programs), digested("worlds", worlds), digested("scripts", scripts)};
}

const std::vector<PlayRelease> &playReleases() {
    static const std::vector<PlayRelease> kReleases = {
        {"English 1.0",
         {"e935228a2f4ae6856d00977380ca0a60", "ec5b7ada8c63404264d635d9b12415bd", "603d66a3c502170678e6c2a3c7852ee8"}},
    };
    return kReleases;
}

} // namespace reluva::legoisland
