// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's scoobydoo content-check and capture-check: Jinx at the
// Sphinx under mod profiles of a content system of its own, as the
// launcher starts them, checked with the real game against the content
// system's adapter obligations (docs/common/content-system.md): its files
// as its program finds them on C: and D:, a patch to Scooby.exe, and a
// run of the program.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/folder_content_check.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "engines/scoobydoo/content.h"
#include "engines/scoobydoo/detection.h"
#include "engines/scoobydoo/host/game_process.h"
#include "engines/scoobydoo/host/player.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <mutex>
#include <set>
#include <thread>

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

namespace stdfs = std::filesystem;

// The game-files steps' clock: 20,000 instructions a millisecond.
constexpr uint64_t kInstructionsPerMs = 20000;

bool findGame(const stdfs::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("scoobydoo");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No Jinx at the Sphinx in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    out = {
        "Jinx at the Sphinx (" + purpose + ")", "scoobydoo", found[0].gameId, found[0].description, folder, {}, {}, {}};
    return true;
}

// A name of the game folder's ('/') as the program asks for it: the CD's
// on D:, the others on C:.
std::string windowsPath(const std::string &name) {
    std::string out = name.starts_with(kCdFolder) ? "D:\\" + name.substr(std::string(kCdFolder).size()) : "C:\\" + name;
    std::replace(out.begin(), out.end(), '/', '\\');
    return out;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool scoobydoo content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 4 ? stdfs::path(argv[3]) : stdfs::temp_directory_path() / "reluva-scoobydoo-content";
    tool::FolderContentGame game;
    game.meta = findEngine("scoobydoo");
    if (!findGame(argv[2], "content check", game.base))
        return 1;
    game.program = "Scooby.exe";
    game.start = [](const GameTarget &target, ContentFolderStart &content, std::vector<std::string> &log) {
        return startContent(target, content, nullptr, &log);
    };
    game.find = [](const GameTarget &target, const ContentFolderStart &content, const std::set<std::string> &names) {
        GameProcess process(target.path, target.savePath, content, 16);
        std::map<std::string, stdfs::path> out;
        for (const std::string &name : names) {
            const stdfs::path file = process.process().hostPath(windowsPath(name), false);
            std::error_code ec;
            if (!file.empty() && stdfs::is_regular_file(file, ec))
                out.emplace(name, file);
        }
        return out;
    };
    game.loadedByte = [](const GameTarget &target, const ContentFolderStart &content, uint32_t address, uint8_t &out) {
        GameProcess process(target.path, target.savePath, content);
        if (Error e = process.load())
            return e;
        out = process.cpu().read8(address);
        return Error::success();
    };
    // The program as the engine plays it, until `frames` turns of its
    // 30 a second (running.md) have gone by on the fixed clock.
    game.run = [](const GameTarget &target, const ContentFolderStart &content, uint64_t frames) {
        tool::FolderRun out;
        std::mutex mutex;
        std::set<stdfs::path> seen;
        Player player(target.path, target.savePath);
        player.setContent(content);
        player.setFixedClock(kInstructionsPerMs);
        const uint32_t until = uint32_t(frames * 1000 / 30);
        bool reached = false;
        player.setOnTurn([&](uint32_t ms, const std::vector<uint32_t> &) {
            if (ms >= until)
                reached = true;
            return !reached;
        });
        player.setSetup([&](GameProcess &process) {
            process.process().output = [](const std::string &) {};
            process.process().fileOpened = [&, &p = process.process()](const std::string &path, bool found) {
                if (!found)
                    return;
                const stdfs::path file = p.hostPath(path, false);
                std::lock_guard<std::mutex> lock(mutex);
                if (!file.empty() && seen.insert(file).second)
                    out.opened.push_back(file);
            };
        });
        player.start();
        bool ended = false;
        std::string error;
        while (!player.finished(ended, error))
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        if (!error.empty())
            std::printf("  ran: %s\n", error.c_str());
        out.passed = reached;
        return out;
    };
    // The first of its resource files it reads, copied into the test mod;
    // the next, a rival's.
    game.copies = [release = game.base.path](const std::vector<std::string> &read, tool::FolderCopies &out) {
        std::vector<std::string> resources;
        for (const std::string &name : read)
            if (name.ends_with(".mms") || name.ends_with(".mmp") || name.ends_with(".mma"))
                resources.push_back(name);
        if (resources.size() < 2)
            return Error::fail("The program read fewer than two of its resource files");
        std::vector<uint8_t> bytes;
        const auto file = fs::findFile(release, resources[0]);
        if (!file || !readFile(*file, bytes))
            return Error::fail("Can't read " + resources[0]);
        const auto rival = fs::findFile(release, resources[1]);
        if (!rival)
            return Error::fail("Can't find " + resources[1]);
        // As the release spells them, so the mod has one file of each name.
        out.copied = file->lexically_relative(release).generic_string();
        out.copiedBytes = std::string(bytes.begin(), bytes.end());
        out.rivalled = rival->lexically_relative(release).generic_string();
        out.rivalChoice = resources[1];
        return Error::success();
    };
    return tool::folderContentCheck(game, scratch);
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fputs("usage: reluva-tool scoobydoo capture-check <release folder> <changed copy> [scratch folder]\n",
                   stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 5 ? stdfs::path(argv[4]) : stdfs::temp_directory_path() / "reluva-scoobydoo-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("scoobydoo"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "scoobydoo",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "its program finds on C: and D: with an empty profile and a test mod (a copy of a resource file it reads, "
         "a patch to Scooby.exe and a script) against none, a rival's file taken from the release, the program "
         "run, safe mode, and the game's folder and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing and the programs and the player's own files left out; the mod kept, "
         "and both folders unchanged after",
         cmdCaptureCheck},
    });

} // namespace
