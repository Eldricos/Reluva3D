// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/windows_needs.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reluva::windows {

/**
 * A first look at a Windows game Reluva doesn't list, for a developer
 * (docs/engines/windows/drafting.md): its programs and which of them are
 * hosted, the one that's likely the game, what the windows-needs scan
 * says of it, the files that would tell its release, and what a short run
 * showed. A developer's tool only: players see listed games, each
 * detected, documented and tested.
 */
struct Draft {
    struct Program {
        std::string path;    // in the folder, Windows' way: "System\GAME.EXE"
        std::string refusal; // why it isn't a program Reluva hosts; empty if it is
        x86::WindowsNeeds::Verdict verdict = x86::WindowsNeeds::Verdict::kNotHosted;
    };
    struct Signature {
        std::string name; // in the folder, with forward slashes, as a record's files are
        std::string md5;  // of the first kDetectionHashBytes bytes
        uint64_t size = 0;
    };
    /** What the game's program did in its run. */
    struct Run {
        bool ran = false;
        double seconds = 0; // of real time
        bool ended = false; // it stopped by itself
        std::string error;  // why it stopped, when it didn't end by itself
        uint64_t frames = 0;
        int width = 0; // the last frame's; 0, none shown
        int height = 0;
        std::vector<uint32_t> pixels; // the last frame's, 0xRRGGBB
        std::string said;             // what it wrote to the debugger's output
    };

    std::string id;    // a game id drafted from the program's name
    std::string title; // and a title, guessed
    std::vector<Program> programs;
    std::string program; // the one taken to be the game; empty if none is hosted
    x86::WindowsNeeds needs;
    uint32_t parts = 0;             // Part, or'd: what the scan says a host turns on
    std::vector<std::string> extra; // parts the scan names that a record has no Part for
    std::string cpu;                // a processor whose instructions the game's code reaches; empty, any
    std::vector<Signature> signatures;
    std::vector<std::filesystem::path> discImages;
    Run run;
};

struct DraftOptions {
    std::string program;          // the game's program, in the folder; empty to choose one
    double seconds = 10;          // of real time to run it; 0 not to
    std::filesystem::path writes; // where what it writes goes, never the game's folder; empty, not run
};

/** Looks at the game in `folder`, and runs its program a while if `options` say so. */
Error draftGame(const std::filesystem::path &folder, const DraftOptions &options, Draft &draft);

/** The draft's GameRecord, as records.cpp has them, to finish. */
std::string draftRecord(const Draft &draft);
/** Its `metadata/<id>.ini`, every fact still to find and source. */
std::string draftMetadata(const Draft &draft);
/** What was found, the scan's verdict, what the run showed, and what's left: Markdown. */
std::string draftReport(const Draft &draft);

} // namespace reluva::windows
