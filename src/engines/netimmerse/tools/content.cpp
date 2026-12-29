// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's netimmerse content-check and capture-check: LEGO Alpha
// Team under mod profiles of a content system of its own, as the
// launcher starts them, checked with the real game against the content
// system's adapter obligations (docs/common/content-system.md): its files
// as its program finds them, its archives rebuilt from a mod's members,
// and a run of the program.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/folder_content_check.h"
#include "devtools/tool.h"
#include "engines/netimmerse/alphateam/content.h"
#include "engines/netimmerse/alphateam/game_process.h"
#include "engines/netimmerse/formats/pac_archive.h"
#include "engines/registry.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>

using namespace reluva;
using namespace reluva::netimmerse;
using namespace reluva::netimmerse::alphateam;

namespace {

namespace stdfs = std::filesystem;

bool findGame(const stdfs::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("netimmerse");
    std::vector<DetectedGame> found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    std::erase_if(found, [](const DetectedGame &game) { return game.gameId != kGameId; });
    if (found.empty()) {
        std::fprintf(stderr, "No LEGO Alpha Team in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    out = {
        "LEGO Alpha Team (" + purpose + ")", "netimmerse", found[0].gameId, found[0].description, folder, {}, {}, {}};
    return true;
}

// The program for `target` as the engine's player sets it up.
void setUp(GameProcess &game, const GameTarget &target, const ContentFolderStart &content) {
    game.setSaveFolder(target.savePath);
    game.setLayers(content.layers);
    game.setPatches(content.patches);
}

// Whether a run opened an archive from one of `layers` (one rebuilt over
// them) named as `member`'s ("Etc.pac/GUI.TGA"), whose member it is `bytes`.
bool readMember(const tool::FolderRun &run, const std::vector<ContentFolderLayer> &layers, const std::string &member,
                const std::string &bytes) {
    const size_t slash = member.find('/');
    const std::string archive = fs::toLower(member.substr(0, slash));
    for (const stdfs::path &file : run.opened) {
        if (fs::toLower(file.filename().string()) != archive)
            continue;
        const bool layered = std::any_of(layers.begin(), layers.end(), [&](const ContentFolderLayer &layer) {
            const auto rest = file.lexically_relative(layer.folder);
            return !rest.empty() && *rest.begin() != "..";
        });
        PacArchive pac;
        std::vector<uint8_t> data;
        if (layered && !pac.open(file) && !pac.read(member.substr(slash + 1), data) &&
            std::string(data.begin(), data.end()) == bytes)
            return true;
    }
    return false;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool netimmerse content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 4 ? stdfs::path(argv[3]) : stdfs::temp_directory_path() / "reluva-netimmerse-content";
    tool::FolderContentGame game;
    game.meta = findEngine("netimmerse");
    if (!findGame(argv[2], "content check", game.base))
        return 1;
    game.program = "LEGOATeam.exe";
    // It shows its first frames within seconds; the frames after are its intro.
    game.frames = 300;
    game.start = [](const GameTarget &target, ContentFolderStart &content, std::vector<std::string> &log) {
        return startContent(target, content, nullptr, &log);
    };
    game.find = [](const GameTarget &target, const ContentFolderStart &content, const std::set<std::string> &names) {
        GameProcess process(target.path, 64);
        setUp(process, target, content);
        std::map<std::string, stdfs::path> out;
        for (const std::string &name : names) {
            std::string windows = name;
            std::replace(windows.begin(), windows.end(), '/', '\\');
            if (const auto file = process.process().mapPath(GameProcess::kInstallFolder + windows, false))
                out.emplace(name, *file);
        }
        return out;
    };
    game.loadedByte = [](const GameTarget &target, const ContentFolderStart &content, uint32_t address, uint8_t &out) {
        GameProcess process(target.path);
        setUp(process, target, content);
        if (Error e = process.load())
            return e;
        out = process.cpu().read8(address);
        return Error::success();
    };
    game.run = [](const GameTarget &target, const ContentFolderStart &content, uint64_t frames) {
        tool::FolderRun out;
        GameProcess process(target.path);
        setUp(process, target, content);
        process.process().output = [&out](const std::string &line) { out.said.push_back(line); };
        // The intro is looked for by the movie player, not opened as a file.
        process.process().mapPath = [&out, map = process.process().mapPath](const std::string &path, bool writing) {
            auto host = map(path, writing);
            if (!host && !writing)
                out.missing.push_back(path);
            return host;
        };
        std::set<stdfs::path> seen;
        process.process().fileOpened = [&](const std::string &path, bool found) {
            if (!found)
                return;
            if (const auto file = process.process().mapPath(path, false); file && seen.insert(*file).second)
                out.opened.push_back(*file);
        };
        uint64_t shown = 0;
        process.directX().presented = [&](const x86::DirectX::Frame &) {
            if (++shown == frames)
                process.cpu().requestStop();
        };
        process.cpu().setInstructionLimit(20'000'000'000ull);
        uint32_t exitCode = 0;
        if (Error e = process.load(); !e && !(e = process.attach()))
            e = process.run(exitCode);
        out.passed = shown >= frames;
        return out;
    };
    // The interface behaviour's intro, named in it as "lmiintro.avi"
    // (0x1007acbb, its first o), is asked for as "lmiintrz.avi": shown in
    // a trace (P9.5d), not under a relocation.
    game.belowPatch = [release = game.base.path](tool::FolderBelowPatch &out) {
        const auto file = fs::findFile(release, "Bhvr.pac");
        PacArchive pac;
        if (!file || pac.open(*file))
            return Error::fail("No Bhvr.pac in " + release.string());
        out = {"pe0300.dll", {}, 0x1007acbb, 'o', 'z'};
        return pac.read("PE0300.DLL", out.file);
    };
    game.belowShown = [](const tool::FolderRun &run) {
        return std::any_of(run.missing.begin(), run.missing.end(),
                           [](const std::string &name) { return fs::toLower(name).ends_with("lmiintrz.avi"); });
    };
    // Two members of the first archive it reads that a mod may change (not
    // Bhvr.pac's, which is code): the test mod's copy of the first in a
    // folder named as the archive, the rival's marker for the second.
    game.copies = [release = game.base.path](const std::vector<std::string> &read, tool::FolderCopies &out) {
        for (const std::string &name : read) {
            if (!name.ends_with(".pac") || name.find('/') != std::string::npos || isCode(name))
                continue;
            const auto file = fs::findFile(release, name);
            PacArchive pac;
            if (!file || pac.open(*file))
                continue;
            // Not the empty entry named as the archive that two of them list.
            std::vector<const PacArchive::Entry *> members;
            for (const PacArchive::Entry &entry : pac.entries())
                if (entry.size != 0 && fs::toLower(entry.name) != name)
                    members.push_back(&entry);
            if (members.size() < 2)
                continue;
            std::vector<uint8_t> bytes;
            if (Error e = pac.read(*members[0], bytes))
                return e;
            const std::string archive = file->filename().string();
            out = {archive + "/" + members[0]->name, std::string(bytes.begin(), bytes.end()),
                   archive + "/" + members[1]->name, fs::toLower(archive + "/" + members[1]->name)};
            return Error::success();
        }
        return Error::fail("The game read none of its archives a mod may change");
    };
    // The program reads only whole archives: the copy and the marker are
    // read, or not, as members of the archives rebuilt in the profile's folder.
    game.readCopy = [](const tool::FolderRun &run, const tool::ContentCheck &, const tool::FolderCopies &copies,
                       const ContentFolderStart &content) {
        return readMember(run, content.layers, copies.copied, copies.copiedBytes);
    };
    game.readRival = [](const tool::FolderRun &run, const tool::ContentCheck &, const tool::FolderCopies &copies,
                        const ContentFolderStart &content) {
        return readMember(run, content.layers, copies.rivalled, "RELUVA-UNUSED-MOD-MARKER");
    };
    return tool::folderContentCheck(game, scratch);
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fputs("usage: reluva-tool netimmerse capture-check <release folder> <changed copy> [scratch folder]\n",
                   stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 5 ? stdfs::path(argv[4]) : stdfs::temp_directory_path() / "reluva-netimmerse-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("netimmerse"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "netimmerse",
    {
        {"content-check", "<game folder> [scratch folder]",
         "LEGO Alpha Team under mod profiles of a scratch content system, started as the launcher starts them: the "
         "files its program finds with an empty profile and a test mod (a copy of an archive's member, a patch to "
         "LEGOATeam.exe and a script) against none, a rival's member taken from the release, the program run with "
         "the archive rebuilt from the mod's member, safe mode, and the game's folder and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of LEGO Alpha Team changed outside Reluva against a release: what is the same, what is kept as a "
         "mod, the official files still missing and the programs and the player's own files left out; the mod kept, "
         "and both folders unchanged after",
         cmdCaptureCheck},
    });

} // namespace
