// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sith/host/play_files.h"

#include "common/fs.h"
#include "common/md5.h"
#include "engines/sith/games.h"

#include <algorithm>
#include <map>
#include <set>
#include <system_error>

namespace reluva::sith {

namespace {

using FilesByName = std::map<std::string, std::filesystem::path>; // names in lower case

// The archives in a folder of the game's, the save folder's before the install's.
FilesByName archives(const std::filesystem::path &game, const std::filesystem::path &save, const char *name) {
    FilesByName files;
    for (const std::filesystem::path &root : {save, game}) {
        const auto folder = root.empty() ? std::nullopt : fs::findDirectory(root, name);
        if (!folder)
            continue;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(*folder, ec), end; !ec && it != end; it.increment(ec)) {
            const std::filesystem::path file = fs::toLower(it->path().filename().string());
            if (it->is_regular_file(ec) && (file.extension() == ".goo" || file.extension() == ".gob"))
                files.emplace(file.string(), it->path());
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

bool holdsFiles(const std::filesystem::path &folder) {
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec))
            return true;
    return false;
}

// The folders in `parent` that are among `names` in lower case, or all of them where it's empty, and hold files.
void addFolders(std::vector<std::string> &found, const std::filesystem::path &parent, const std::string &shown,
                const std::set<std::string> &names) {
    std::error_code ec;
    for (std::filesystem::directory_iterator it(parent, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = it->path().filename().string();
        if (it->is_directory(ec) && (names.empty() || names.count(fs::toLower(name))) && holdsFiles(it->path()))
            found.push_back(shown + name);
    }
}

} // namespace

std::vector<PlayFiles> playFiles(const GameFolders &folders, const std::filesystem::path &save) {
    // Reluva loads the programs itself, from the install alone.
    FilesByName program;
    if (folders.game)
        for (const char *name : {folders.game->program, "SMACKW32.DLL"})
            if (const auto file = fs::findFile(folders.install, name))
                program.emplace(fs::toLower(name), *file);
    // Whatever their names: the game offers every episode, and adds every archive in Resource (0x40f220 in
    // Jedi Knight, 0x411440 in Mysteries of the Sith).
    return {digested("program", program), digested("episodes", archives(folders.install, save, "Episode")),
            digested("archives", archives(folders.install, save, "Resource"))};
}

const std::vector<PlayRelease> &playReleases() {
    static const std::vector<PlayRelease> kReleases = {
        {"Jedi Knight: Dark Forces II, US 1.0",
         {"214c1d91ecc792782e40e01be8b5996b", "b703d8151b94ca16b0e3d1575b5c4c00", "c8950234f9d7117336c982603e9ab2b1"}},
        {"Mysteries of the Sith, US 1.0",
         {"6ae4e2a30a443710a97737e7058a3df3", "4605e6816effb27a40fa527d66ae2e04", "94e08e82ddf2b84be10cfe32d7e4b9c2"}},
    };
    return kReleases;
}

std::vector<std::string> looseData(const GameFolders &folders, const std::filesystem::path &save) {
    // The archives' own top folders. The game looks for a file beside its program, in Resource, then in the archives,
    // and last in the CD's resource folder.
    static const std::set<std::string> kData = {"3do", "cog", "jkl", "mat", "misc", "sound", "ui", "voice", "voiceuu"};
    std::vector<std::string> found;
    for (const std::filesystem::path &root : {save, folders.install}) {
        if (root.empty())
            continue;
        addFolders(found, root, "", kData);
        if (fs::findFile(root, "episode.jk"))
            found.emplace_back("episode.jk");
        if (const auto resource = fs::findDirectory(root, "Resource"))
            addFolders(found, *resource, "Resource/", kData);
        // An episode's own folder, beside its archive.
        if (const auto episode = fs::findDirectory(root, "Episode"))
            addFolders(found, *episode, "Episode/", {});
    }
    for (const std::filesystem::path &cd : folders.cds)
        if (!cd.empty())
            if (const auto resource = fs::findDirectory(cd, "gamedata/resource"))
                addFolders(found, *resource, "GAMEDATA/RESOURCE/", kData);
    std::sort(found.begin(), found.end());
    found.erase(std::unique(found.begin(), found.end()), found.end());
    return found;
}

} // namespace reluva::sith
