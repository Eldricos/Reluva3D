// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/unreal/game/play_files.h"

#include "common/fs.h"
#include "common/md5.h"

#include <map>
#include <system_error>

namespace reluva::unreal {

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

} // namespace

std::vector<PlayFiles> playFiles(const PackageSet &packages) {
    FilesByName scripts;
    FilesByName levels;
    for (const std::string &name : packages.names()) {
        const std::string extension = packages.extension(name);
        if (extension == ".u")
            scripts.emplace(fs::toLower(name), packages.file(name));
        else if (packages.isMap(name))
            levels.emplace(fs::toLower(name), packages.file(name));
    }
    FilesByName settings;
    for (const char *name : {"System/Default.ini", "System/DefUser.ini"})
        if (const auto file = fs::findFile(packages.gameDir(), name))
            settings.emplace(fs::toLower(name), *file);
    FilesByName texts;
    if (const auto folder = fs::findDirectory(packages.gameDir(), "int")) {
        std::error_code ec;
        for (std::filesystem::directory_iterator it(*folder, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_regular_file(ec) && fs::toLower(it->path().extension().string()) == ".int")
                texts.emplace(fs::toLower(it->path().filename().string()), it->path());
    }
    return {digested("scripts", scripts), digested("levels", levels), digested("settings", settings),
            digested("objectives", texts)};
}

const std::vector<PlayRelease> &playReleases() {
    static const std::vector<PlayRelease> kReleases = {
        {"The Fallen, English",
         {"f671c131ee3d1dd40ce8100e8f86a648", "daa2e5a6f7c16152784e7bb731132cd7", "204186ac8d657741a2f4a3d5f558196b",
          "2112bebfaf9649a0d72303be0283e85f"}},
    };
    return kReleases;
}

} // namespace reluva::unreal
