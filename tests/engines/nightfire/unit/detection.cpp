// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// James Bond 007: Nightfire's unit tests: detection, on made-up installs,
// and the files the library takes the game's icon from.
// Add a file (and its topic, in the engine's CMakeLists.txt) for each part
// of the engine as it grows.

#include "engines/registry.h"

#include "tests/support/test.h"

#include <fstream>
#include <string>
#include <vector>

using namespace reluva;

namespace {

// The files detection keys on, as the game installs them.
const char *const kKeyFiles[] = {"engine.dll", "bond/dlls/game.dll", "bond/cl_dlls/client.dll", "bond/assets.007"};

void touch(const std::filesystem::path &file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << "not the game's";
}

std::vector<DetectedGame> detect(const std::filesystem::path &dir) {
    const MetaEngine *engine = findEngine("nightfire");
    return engine ? engine->detect(dir) : std::vector<DetectedGame>{};
}

void testRegistered() {
    const MetaEngine *engine = findEngine("nightfire");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("nightfire");
    CHECK(engine && engine->detect(tmp).empty());
}

// The release's files, but not its contents: the 1.0 entry doesn't take
// them, and the fallback finds them by name, without Bond.exe, as a release
// not supported, its language unknown.
void testUnknownRelease(const std::filesystem::path &tmp) {
    for (const char *name : kKeyFiles)
        touch(tmp / name);
    const std::vector<DetectedGame> found = detect(tmp);
    CHECK(found.size() == 1);
    CHECK(!found.empty() && found[0].engineId == "nightfire" && found[0].gameId == "nightfire" &&
          found[0].description == "James Bond 007: Nightfire (unknown release)" && found[0].language.empty() &&
          found[0].platform == "windows");
}

// Without any one of its key files it isn't the game, even with Bond.exe there.
void testKeyFileMissing(const std::filesystem::path &tmp) {
    int install = 0;
    for (const char *missing : kKeyFiles) {
        const std::filesystem::path dir = tmp / std::to_string(install++);
        for (const char *name : kKeyFiles)
            if (std::string(name) != missing)
                touch(dir / name);
        touch(dir / "Bond.exe");
        if (!detect(dir).empty())
            test::fail(std::string("found without ") + missing);
    }
}

// The game's files one folder down (its installer's parent folder, say),
// or bond/'s files at the top, aren't a folder to run it from.
void testWrongPlace(const std::filesystem::path &tmp) {
    for (const char *name : kKeyFiles)
        touch(tmp / "parent" / "Nightfire" / name);
    CHECK(detect(tmp / "parent").empty());
    for (const char *name : {"engine.dll", "dlls/game.dll", "cl_dlls/client.dll", "assets.007"})
        touch(tmp / "flat" / name);
    CHECK(detect(tmp / "flat").empty());
}

// Names are matched whatever their case, folders too, as on Windows.
void testNamesCase(const std::filesystem::path &tmp) {
    for (const char *name : {"Engine.DLL", "BOND/DLLS/Game.dll", "BOND/Cl_Dlls/CLIENT.DLL", "BOND/Assets.007"})
        touch(tmp / name);
    const std::vector<DetectedGame> found = detect(tmp);
    CHECK(found.size() == 1 && found[0].gameId == "nightfire");
}

// The library's icon: Bond.exe's, else engine.dll's, for a copy without Bond.exe.
void testIconCandidates() {
    const MetaEngine *engine = findEngine("nightfire");
    const std::vector<std::string> icons = {"Bond.exe", "engine.dll"};
    CHECK(engine && engine->iconCandidates("nightfire") == icons && engine->iconCandidates("other").empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("nightfire.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"key file missing", [](const std::filesystem::path &tmp) { testKeyFileMissing(tmp); }},
               {"wrong place", [](const std::filesystem::path &tmp) { testWrongPlace(tmp); }},
               {"names in any case", [](const std::filesystem::path &tmp) { testNamesCase(tmp); }},
               {"icon candidates", [](const std::filesystem::path &) { testIconCandidates(); }},
           });
