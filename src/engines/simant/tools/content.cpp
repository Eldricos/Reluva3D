// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's simant content-check and capture-check: SimAnt under mod
// profiles of a content system of its own, as the launcher starts them,
// checked with the real game against the content system's adapter
// obligations (docs/common/content-system.md): its files as its program
// finds them in C:\GAME, a patch to SIMANTW.EXE, and a run of the
// program.

#include "common/fs.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/folder_content_check.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "engines/simant/content.h"
#include "engines/simant/game_folders.h"
#include "engines/simant/host.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>

using namespace reluva;
using namespace reluva::simant;

namespace {

namespace stdfs = std::filesystem;

// "Do capture debug?" (10:03c3), a debugging question the game doesn't ask
// as it starts: the test patch makes its first letter small.
constexpr uint32_t kTestPatchAt = 0x000a03c3;
constexpr uint8_t kTestPatchBefore = 'D';
// The clock moves by a millisecond for each so many looks at it, as the
// play tool's does, so a run repeats.
constexpr int kLooksInAMillisecond = 8;

// No window, its own clock, and the player leaving at `until`.
class RunSystem : public HeadlessSystem {
public:
    explicit RunSystem(uint64_t until) : _until(until) {}

    uint64_t getMillis() const override { return HeadlessSystem::getMillis() + _looks++ / kLooksInAMillisecond; }
    bool pollEvent(Event &event) override {
        if (getMillis() < _until || _left)
            return false;
        _left = true;
        event = {};
        event.type = EventType::kQuit;
        return true;
    }
    bool left() const { return _left; }

private:
    uint64_t _until;
    mutable uint64_t _looks = 0;
    bool _left = false;
};

bool findGame(const stdfs::path &folder, const std::string &purpose, GameTarget &out) {
    const MetaEngine *meta = findEngine("simant");
    const auto found = meta ? meta->detect(folder) : std::vector<DetectedGame>{};
    if (found.empty()) {
        std::fprintf(stderr, "No SimAnt in %s\n", folder.string().c_str());
        return false;
    }
    std::printf("the game: %s\n", found[0].description.c_str());
    out = {"SimAnt (" + purpose + ")", "simant", found[0].gameId, found[0].description, folder, {}, {}, {}};
    return true;
}

HostOptions optionsFor(const GameTarget &target, const ContentFolderStart &content) {
    HostOptions options;
    options.game = target.path;
    options.saves = target.savePath;
    options.content = content;
    return options;
}

int cmdContentCheck(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fputs("usage: reluva-tool simant content-check <game folder> [scratch folder]\n", stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 4 ? stdfs::path(argv[3]) : stdfs::temp_directory_path() / "reluva-simant-content";
    tool::FolderContentGame game;
    game.meta = findEngine("simant");
    if (!findGame(argv[2], "content check", game.base))
        return 1;
    game.program = kProgram;
    game.start = [](const GameTarget &target, ContentFolderStart &content, std::vector<std::string> &log) {
        return startContent(target, content, nullptr, &log);
    };
    game.find = [](const GameTarget &target, const ContentFolderStart &content, const std::set<std::string> &names) {
        const GameFolders folders(target.path, target.savePath, content.layers);
        std::map<std::string, stdfs::path> out;
        for (const std::string &name : names) {
            std::string path = std::string(kGameFolder) + "\\" + name;
            std::ranges::replace(path, '/', '\\');
            std::ranges::transform(path, path.begin(), [](char c) { return char(std::toupper(uint8_t(c))); });
            std::error_code ec;
            if (const auto file = folders.find(path, false); file && stdfs::is_regular_file(*file, ec))
                out.emplace(name, *file);
        }
        return out;
    };
    game.testPatch = [](uint32_t &address, uint8_t &before, uint8_t &after) {
        address = kTestPatchAt;
        before = kTestPatchBefore;
        after = uint8_t(kTestPatchBefore ^ 0x20);
        return Error::success();
    };
    game.loadedByte = [](const GameTarget &target, const ContentFolderStart &content, uint32_t address, uint8_t &out) {
        HeadlessSystem system;
        return loadedByte(system, optionsFor(target, content), address, out);
    };
    // The program as the engine plays it, to its title, until `frames`
    // thirtieths of a second have gone by on its clock.
    game.run = [](const GameTarget &target, const ContentFolderStart &content, uint64_t frames) {
        tool::FolderRun out;
        std::set<stdfs::path> seen;
        HostOptions options = optionsFor(target, content);
        options.opened = [&](const stdfs::path &file) {
            if (seen.insert(file).second)
                out.opened.push_back(file);
        };
        RunSystem system(frames * 1000 / 30);
        const Error error = runGame(system, options);
        if (error)
            std::printf("  ran: %s\n", error.message.c_str());
        out.passed = !error && system.left();
        return out;
    };
    // The first of its data files it reads, copied into the test mod; the
    // next, a rival's.
    game.copies = [release = game.base.path](const std::vector<std::string> &read, tool::FolderCopies &out) {
        std::vector<std::string> data;
        for (const std::string &name : read)
            if (name.ends_with(".dat") || name.ends_with(".ndx"))
                data.push_back(name);
        if (data.size() < 2)
            return Error::fail("The program read fewer than two of its data files");
        std::vector<uint8_t> bytes;
        const auto file = fs::findFile(release, data[0]);
        if (!file || !readFile(*file, bytes))
            return Error::fail("Can't read " + data[0]);
        const auto rival = fs::findFile(release, data[1]);
        if (!rival)
            return Error::fail("Can't find " + data[1]);
        // As the release spells them, so the mod has one file of each name.
        out.copied = file->lexically_relative(release).generic_string();
        out.copiedBytes = std::string(bytes.begin(), bytes.end());
        out.rivalled = rival->lexically_relative(release).generic_string();
        out.rivalChoice = data[1];
        return Error::success();
    };
    game.frames = 360;
    return tool::folderContentCheck(game, scratch);
}

int cmdCaptureCheck(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fputs("usage: reluva-tool simant capture-check <release folder> <changed copy> [scratch folder]\n",
                   stderr);
        return 2;
    }
    const stdfs::path scratch =
        argc == 5 ? stdfs::path(argv[4]) : stdfs::temp_directory_path() / "reluva-simant-capture";
    GameTarget base;
    if (!findGame(argv[2], "capture check", base))
        return 1;
    return tool::captureCheck(*findEngine("simant"), base, argv[3], scratch);
}

const tool::Commands kCommands(
    "simant",
    {
        {"content-check", "<game folder> [scratch folder]",
         "the game under mod profiles of a scratch content system, started as the launcher starts them: the files "
         "its program finds in its folder with an empty profile and a test mod (a copy of a data file it reads, "
         "a patch to SIMANTW.EXE and a script) against none, a rival's file taken from the release, the program "
         "run to its title, safe mode, and the game's folder and mods unchanged after",
         cmdContentCheck},
        {"capture-check", "<release folder> <changed copy> [scratch folder]",
         "a copy of the game changed outside Reluva against a release: what is the same, what is kept as a mod, "
         "the official files still missing and the programs and the player's own files left out; the mod kept, "
         "and both folders unchanged after",
         cmdCaptureCheck},
    });

} // namespace
