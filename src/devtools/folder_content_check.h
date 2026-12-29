// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The content-check that games whose files are found by name in a mod
// profile's folders over the game folder share (P7.8e): the hosted games,
// whose own program finds them (GameProcess::mapPath, findLayeredPath),
// and Clue's GameData. A test mod's copy of a file the game reads, a patch
// to the program and a script, a rival's file the profile takes from the
// release, the game run, safe mode, and the game's folder and the mods
// unchanged after.

#pragma once

#include "common/content_folder_layer.h"
#include "common/content_folders.h"
#include "common/types.h"
#include "devtools/content_check.h"
#include "engines/engine.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::tool {

/** A run of the game's program, as the engine sets it up for a target. */
struct FolderRun {
    bool passed = false;
    /** Each file the program opened, as the host found it, in order, once each. */
    std::vector<std::filesystem::path> opened;
    /** What the host said as it ran (the patches it applied, say), a line each. */
    std::vector<std::string> said;
    /** Each file the program asked for and wasn't given, as it named it. */
    std::vector<std::string> missing;
};

/** One byte changed in a program the game loads from below its top, where its own loader or a library loads it. */
struct FolderBelowPatch {
    /** By the name at its own top, as a patch names it ("pe0300.dll"). */
    std::string program;
    std::vector<uint8_t> file;
    uint32_t address = 0; ///< as a disassembler shows the program
    uint8_t before = 0;
    uint8_t after = 0;
};

/** What a test mod takes from the release: a copy of what the game reads, and a rival's file chosen against. */
struct FolderCopies {
    /** The test mod's copy of a file the game reads, by its name in the mod, and its bytes. */
    std::string copied;
    std::string copiedBytes;
    /** A rival's marker by its name in the mod, and the resource its choice names (the release's). */
    std::string rivalled;
    std::string rivalChoice;
};

/** One hosted game, as its engine plays it. */
struct FolderContentGame {
    const MetaEngine *meta = nullptr;
    GameTarget base;
    /** The program, as its name in the game folder ("isle.exe"), for the patch; none for a game none of whose code runs. */
    std::string program;
    /**
     * The engine's start: the folders over the game folder for `target`
     * and the patches agreed to, as its run takes them; the scripts'
     * printing in `log`. Each of the others is given what it gave.
     */
    std::function<Error(const GameTarget &target, ContentFolderStart &content, std::vector<std::string> &log)> start;
    /**
     * Where the program finds each of `names` of the game folder's ('/'),
     * as the engine sets it up for `target`; a name it doesn't find left out.
     */
    std::function<std::map<std::string, std::filesystem::path>(
        const GameTarget &target, const ContentFolderStart &content, const std::set<std::string> &names)>
        find;
    /** The program loaded for `target`, patches applied: its byte at `address`. */
    std::function<Error(const GameTarget &target, const ContentFolderStart &content, uint32_t address, uint8_t &out)>
        loadedByte;
    /** The program run for `target` until it shows `frames` frames. */
    std::function<FolderRun(const GameTarget &target, const ContentFolderStart &content, uint64_t frames)> run;
    /** What the test and rival mods take, from the files a run without a profile read ('/' from the game folder). */
    std::function<Error(const std::vector<std::string> &read, FolderCopies &out)> copies;
    /** Whether a run read the test mod's copy; by default, opened from its mod's folder. */
    std::function<bool(const FolderRun &run, const ContentCheck &check, const FolderCopies &copies,
                       const ContentFolderStart &content)>
        readCopy;
    /** Whether a run read the rival's marker; by default, opened from its mod's folder. */
    std::function<bool(const FolderRun &run, const ContentCheck &check, const FolderCopies &copies,
                       const ContentFolderStart &content)>
        readRival;
    /**
     * The byte the test mod's patch to `program` changes, where its header
     * isn't in its memory as a PE program's is (stampPatch): its address as
     * the patch gives it, and its bytes before and after. Without it, the
     * header's time stamp.
     */
    std::function<Error(uint32_t &address, uint8_t &before, uint8_t &after)> testPatch;
    /** A patch below the top for the test mod; none if not given. */
    std::function<Error(FolderBelowPatch &out)> belowPatch;
    /** Whether a run shows that patch's effect, as well as the host saying it was applied. */
    std::function<bool(const FolderRun &run)> belowShown;
    /** How long each run is. */
    uint64_t frames = 600;
};

/**
 * The game with the real files under mod profiles of a content system of
 * its own in `scratch`: the files the program finds by each name with an
 * empty profile and with the test mod against none; the patch applied as
 * the program loads, and one below the top as the game loads that, its
 * effect seen; a run without a profile and with the mods, the test
 * mod's copy read and the rival's not, every write in the profile's
 * folder; safe mode; the game's folder and the mods unchanged. Prints what
 * it finds; the number of problems, or 1 if it couldn't run.
 */
int folderContentCheck(const FolderContentGame &game, const std::filesystem::path &scratch);

} // namespace reluva::tool
