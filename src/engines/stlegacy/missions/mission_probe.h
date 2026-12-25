// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/stlegacy/missions/fake_game.h"

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/** What a probe of a mission asks for (reluva-tool stlegacy mission). */
struct MissionOptions {
    // How many of ScriptInit's calls into the game are answered before it
    // is stopped at the next; -1, it isn't stopped: it runs to its end.
    int initCalls = 0;
    // After ScriptInit: each rule's condition, each action (the script's
    // exports `void f(void)`), each step added by then, and the save and
    // load callbacks, called once each, in that order.
    bool trial = false;
    // Then the DLLs' DllMain for DLL_PROCESS_DETACH, the rules' first.
    bool unload = false;
    // For each call into the mission's code; 0, none.
    uint64_t instructionLimit = 50000000;
    // How many of each stage's calls the report keeps; the rest are counted.
    size_t keptCalls = 1000000;
    // Told of each call into the game's objects as it's made: the stage, then
    // the call (MissionReport::Stage).
    std::function<void(const std::string &stage, const std::string &call)> log;
};

/**
 * What a probe of a mission found: its two DLLs loaded in the x86
 * interpreter as Legacy.exe loads them, against the game's objects made up
 * (FakeGame), and every call they made into them. Code addresses are given
 * as the DLL's file has them (its image base), whatever the DLL was loaded
 * at; objects by name, texts quoted, other values as numbers (floats
 * guessed by their bits: "2.5f").
 */
struct MissionReport {
    std::string name;    // "STL13"
    std::string release; // "English 1.0", or "an unknown release"
    /** One of the mission's DLLs. */
    struct Dll {
        std::string file; // relative to the game's folder
        uint32_t base = 0;
        uint32_t imageBase = 0; // where it asks to be, which its addresses here are given at
    };
    Dll script; // <name>S.dsl
    Dll rules;  // <name>R.drl
    // Their imports that nothing stands in for ("KERNEL32.dll!TlsAlloc").
    std::vector<std::string> missing;
    // Why the probe stopped short of what it was asked; empty if it didn't.
    std::string failure;

    bool hasExtend = false; // the script exports ScriptExtendInterface
    uint32_t handshake = 0; // what it returned, given kScriptInterfaceVersion

    /**
     * The calls made in one stage: "extend" (ScriptExtendInterface), "rules"
     * (the rules' DllMain), "init" (ScriptInit), "trial", "unload"; each
     * "<object> +0x<offset>(<arguments>) = <result>, from <DLL> <address>".
     */
    struct Stage {
        std::string name;
        std::vector<std::string> calls; // the first MissionOptions::keptCalls
        size_t count = 0;               // in all
        uint64_t instructions = 0;
    };
    std::vector<Stage> stages;
    // As things were once the rules' DllMain had run, and at the end.
    FakeGame::Counts loaded;
    FakeGame::Counts end;

    // ScriptInit: whether it was run, returned, or was stopped at a call
    // (MissionOptions::initCalls), and after how many.
    bool initRun = false;
    bool initReturned = false;
    bool initStopped = false;
    size_t initCalls = 0;   // answered
    std::string initFirst;  // its first call into the game, "" if none
    std::string initStopAt; // the call it was stopped at

    /** What MissionOptions::trial called, and what came of it. */
    struct Trial {
        bool run = false;
        int conditions = 0;
        int conditionsTrue = 0;
        int actions = 0;
        int actionScripts = 0; // what the actions made: scripts, and steps in them
        int actionSteps = 0;
        int steps = 0;       // run: those the actions added
        int stepScripts = 0; // what the steps made
        int stepSteps = 0;
        int failed = 0;
        int saveStreamCalls = -1; // -1: no callback
        int loadStreamCalls = -1;
        std::vector<std::string> failures; // what failed, and how
    };
    Trial trial;
    bool unloaded = false; // both DllMains ran for DLL_PROCESS_DETACH, and said yes

    // Calls into the mission's code that left ESP or the x87 stack where
    // they shouldn't be: a method that pops what the game's doesn't, or
    // returns on the x87 stack what it doesn't.
    std::vector<std::string> unbalanced;

    /** Whether everything asked for was done, the handshake right, every call balanced. */
    bool ok() const {
        return failure.empty() && hasExtend && handshake == kScriptInterfaceVersion && unbalanced.empty() &&
               trial.failed == 0;
    }
};

/**
 * The missions in the game's folder: each `missions/<name>S.dsl` with its
 * `<name>R.drl`, by name in Windows' order.
 * @return An error if there's no missions folder.
 */
Error missionNames(const std::filesystem::path &gameDir, std::vector<std::string> &names);

/**
 * Loads a mission's script and rules in the x86 interpreter, the process
 * set up as Legacy.exe's is for them (KERNEL32 stood in for, with host
 * threads and Windows XP's calls; no folder to open files in, no network),
 * and runs it against the game's objects made up: the script's start-up,
 * its ScriptExtendInterface given the interface and kScriptInterfaceVersion,
 * the rules' start-up, which registers them, then ScriptInit, and what
 * MissionOptions asks for after. Nothing is written anywhere.
 */
MissionReport probeMission(const std::filesystem::path &gameDir, const std::string &name,
                           const MissionOptions &options);

/**
 * The report as reluva-tool prints it: the DLLs, the handshake and each
 * stage, with at most `shown` of its calls (the summary line last).
 */
std::string describe(const MissionReport &report, size_t shown);

/** The report in a line: "STL13: handshake 0x54, made 67 (hot_int 37, timer_int 30), ...". */
std::string summary(const MissionReport &report);

/** The reports added up, in a line: "19 missions: handshake 0x54 in 19, ...". */
std::string totals(const std::vector<MissionReport> &reports);

} // namespace reluva::stlegacy
