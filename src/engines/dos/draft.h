// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/dos_program.h"
#include "common/types.h"
#include "emulation/pc/vga.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::dos {

/**
 * A first look at a DOS game Reluva doesn't list, for a developer
 * (docs/engines/dos/drafting.md): its programs and what they are, the one
 * that's likely the game, the files that would tell its release, its disc
 * images, and what the machine made of it in a short run. A developer's
 * tool only: players see listed games, each detected, documented and tested.
 */
struct Draft {
    struct Program {
        std::string path; // in the folder, DOS's way: "GAME\GAME.EXE"
        DosProgram kind;
        bool runs = false; // an LE or LX program the machine can load
    };
    struct Signature {
        std::string name; // in the folder, with forward slashes, as a variant's files are
        std::string md5;  // of the first kDetectionHashBytes bytes
        uint64_t size = 0;
    };
    /** What the machine made of the program in its run. */
    struct Run {
        bool ran = false;
        double seconds = 0;          // of the machine's time
        std::string error;           // loading or running it failed
        std::optional<uint8_t> code; // its exit code, if it ended
        std::string crashReport;
        std::map<std::string, int> asked; // what it asked for that isn't supported, and how often
        uint64_t frames = 0;              // the VGA's
        pc::Vga::Frame screen;            // the screen at the end
        int bits = 8;                     // its mode's bits a pixel
        size_t soundFrames = 0;           // of the machine's sound that wasn't silent
        std::string said;                 // what it wrote to the console
    };

    std::string id;    // a game id drafted from the program's name
    std::string title; // and a title, guessed
    std::vector<Program> programs;
    std::string program; // the one taken to be the game; empty if none runs
    std::vector<Signature> signatures;
    std::vector<std::filesystem::path> discImages;
    bool cdFolder = false; // a `CD` folder, the disc's files, as an import keeps them
    std::string label;     // the disc's volume label the run had; empty, none
    Run run;
};

struct DraftOptions {
    std::string program;          // the game's program, in the folder; empty to choose one
    std::string label;            // a `CD` folder's volume label, which a game may check
    double seconds = 10;          // of the machine's time to run it; 0 not to
    std::filesystem::path writes; // where what it writes goes, never the game's folder; empty, not run
};

/** Looks at the game in `folder`, and runs its program a while if `options` say so. */
Error draftGame(const std::filesystem::path &folder, const DraftOptions &options, Draft &draft);

/** The draft's variant table and its machine's drives, as the engine's C++ takes them, to finish. */
std::string draftRecord(const Draft &draft);
/** Its `metadata/<id>.ini`, every fact still to find and source. */
std::string draftMetadata(const Draft &draft);
/** What was found, what the run showed, and the launcher checklist's items left: Markdown. */
std::string draftReport(const Draft &draft);

} // namespace reluva::dos
