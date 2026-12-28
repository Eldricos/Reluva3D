// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sith/folders.h"

#include "common/fs.h"
#include "emulation/x86/cdaudio.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <vector>

namespace reluva::sith {

namespace {

namespace stdfs = std::filesystem;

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

} // namespace

int cdNumber(const GameInfo &game, const std::vector<uint8_t> &mark) {
    if (mark.size() != 4)
        return 0;
    for (int i = 0; i < kCdCount; ++i)
        if (std::equal(game.cdMarks[size_t(i)].begin(), game.cdMarks[size_t(i)].end(), mark.begin()))
            return i + 1;
    return 0;
}

int cdNumber(const GameInfo &game, const stdfs::path &dir) {
    const auto mark = fs::findFile(dir, "GAMEDATA/RESOURCE/JK_.CD");
    if (!mark)
        return 0;
    std::ifstream in(*mark, std::ios::binary);
    std::vector<uint8_t> bytes(5);
    in.read(reinterpret_cast<char *>(bytes.data()), std::streamsize(bytes.size()));
    bytes.resize(size_t(in.gcount()));
    return cdNumber(game, bytes);
}

GameFolders findFolders(const stdfs::path &install, const std::map<std::string, std::string> &settings) {
    GameFolders out;
    out.game = gameInstalled(install);
    if (!out.game)
        out.game = &games().front();
    out.install = install;
    const GameInfo &game = *out.game;

    std::array<bool, kCdCount> settled{};
    for (int i = 0; i < kCdCount; ++i) {
        auto setting = settings.find("cd" + std::to_string(i + 1) + "path");
        if (setting == settings.end() || setting->second.empty())
            continue;
        stdfs::path cd = setting->second;
        if (cd.is_relative())
            cd = install / cd;
        // A setting naming something else isn't used, but neither is a
        // folder found otherwise: the user asked for that one.
        settled[i] = true;
        if (cdNumber(game, cd) == i + 1) {
            out.cds[i] = cd;
            out.cdSources[i] = "cd" + std::to_string(i + 1) + "path setting";
        }
    }

    auto consider = [&](const stdfs::path &dir, const char *source) {
        const int n = cdNumber(game, dir);
        if (n == 0 || settled[n - 1])
            return;
        out.cds[n - 1] = dir;
        out.cdSources[n - 1] = source;
        settled[n - 1] = true;
    };

    consider(install, "install folder");
    for (const stdfs::path &dir : subfolders(install))
        consider(dir, "folder in the install");

    // The parent as the install's own path names it, so a relative install
    // finds its CDs by relative paths too; only a path ending in "." or ".."
    // needs absolute().
    std::error_code ec;
    auto tidy = [](stdfs::path p) {
        p = p.lexically_normal();
        return p.has_filename() ? p : p.parent_path();
    };
    stdfs::path self = tidy(install);
    if (self.empty() || self == "." || self.filename() == "..")
        self = tidy(stdfs::absolute(self.empty() ? stdfs::path(".") : self, ec));
    const stdfs::path parent = self.has_parent_path() ? self.parent_path() : stdfs::path(".");
    for (const stdfs::path &dir : subfolders(parent))
        if (!stdfs::equivalent(dir, install, ec))
            consider(dir, "folder beside the install");
    return out;
}

namespace {

bool isMots(const GameFolders &folders) {
    return folders.game && std::string(folders.game->gameId) == "mots";
}

// "a", "a and b".
std::string joined(const std::vector<std::string> &parts) {
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i)
        out += (i == 0 ? "" : i + 1 == parts.size() ? " and " : ", ") + parts[i];
    return out;
}

} // namespace

// Jedi Knight checks for a CD before its opening and each step of its
// episode, and asks for it until it's in (formats/jk-cd.md); Mysteries of
// the Sith checks for its own the same way, and for Jedi Knight's CD 2 on
// its first start (games/mots/README.md).
std::string missingDiscs(const GameFolders &folders) {
    const bool mots = isMots(folders);
    std::vector<std::string> missing;
    if (folders.cds[0].empty())
        missing.push_back(mots ? "its own CD" : "CD 1");
    if (folders.cds[1].empty())
        missing.push_back(mots ? "Jedi Knight's CD 2" : "CD 2");
    if (missing.empty())
        return {};
    const std::string what = (missing.size() == 1 ? "A copy of " : "Copies of ") + joined(missing) +
                             (missing.size() == 1 ? " isn't" : " aren't") + " in this folder or beside it.";
    if (mots)
        return "Mysteries of the Sith reads its cut scenes from its CD as it plays, and asks once for Jedi Knight's "
               "CD 2 to show you have Jedi Knight. " +
               what;
    return "Jedi Knight asks for its CDs as it plays: CD 1 for levels 1 to 8, CD 2 for 9 to 21, each with its cut "
           "scenes. " +
           what;
}

// Mysteries of the Sith plays its own CD's tracks only; Jedi Knight each
// CD's while it's in (systems/hosting.md, the CD's music).
std::string missingMusic(const GameFolders &folders) {
    const bool mots = isMots(folders);
    std::vector<std::string> silent;
    for (int i = 0; i < (mots ? 1 : kCdCount); ++i)
        // Track 1 is the data track: a disc of 2 or more has music.
        if (!folders.cds[size_t(i)].empty() && x86::CdAudio::discIn(folders.cds[size_t(i)]).tracks < 2)
            silent.push_back(mots ? "its CD" : "CD " + std::to_string(i + 1));
    if (silent.empty())
        return {};
    return "Its music is the audio tracks of its CDs, and the copy of " + joined(silent) +
           (silent.size() == 1 ? " has" : " have") +
           " none, so it plays without music. Import the game again from an image of the CD (its cue sheet and "
           "tracks), or put the tracks ripped as track02.wav and on (or .mp3, .ogg, .flac) beside the CD's files.";
}

std::vector<CutScene> findCutScenes(const GameFolders &folders) {
    std::vector<CutScene> out;
    for (int i = 0; i < kCdCount; ++i) {
        if (folders.cds[i].empty())
            continue;
        const auto video = fs::findDirectory(folders.cds[i], "GAMEDATA/RESOURCE/VIDEO");
        if (!video)
            continue;
        std::vector<CutScene> found;
        std::error_code ec;
        for (const auto &e : stdfs::directory_iterator(*video, ec))
            if (const std::string ext = fs::toLower(e.path().extension().string());
                e.is_regular_file(ec) && (ext == ".smk" || ext == ".san"))
                found.push_back({e.path().filename().string(), i + 1, e.path()});
        std::stable_sort(found.begin(), found.end(),
                         [](const CutScene &a, const CutScene &b) { return fs::windowsNameLess(a.name, b.name); });
        out.insert(out.end(), found.begin(), found.end());
    }
    return out;
}

} // namespace reluva::sith
