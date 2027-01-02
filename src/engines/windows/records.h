// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/replaced_functions.h"
#include "engines/engine.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::windows {

/**
 * What a host turns on for a game, by the names `reluva-tool windows-needs`
 * gives them (docs/common/x86/windows-needs.md), so its verdict says which
 * a record needs; kPalettized aside.
 */
enum Part : uint32_t {
    kHostThreads = 1u << 0, // useHostThreads()
    kEraGdi = 1u << 1,      // useEraGdi()
    kXpCalls = 1u << 2,     // provideXpCalls()
    kMsvcr70 = 1u << 3,     // addMsvcr70()
    kMsvcr71 = 1u << 4,     // addMsvcr71()
    kMsvcp60 = 1u << 5,     // loadMsvcp60()
    kDirectX8 = 1u << 6,    // Machine::directX8
    kA3d = 1u << 7,         // Machine::a3d
    kDirectMusic = 1u << 8, // Machine::directMusicMixer
    kDirectShow = 1u << 9,  // Machine::directShowMixer
    // DirectX::offerPalettized(): the 8-bit modes first, as a game of
    // 8-bit colour looks for; not an import, so the scan can't say.
    kPalettized = 1u << 10,
    kMsvcr80 = 1u << 11,        // addMsvcr80()
    kUnicodeWindows = 1u << 12, // useUnicodeWindows()
    kRaiseFaults = 1u << 13,    // raiseFaults()
    // Winsock's sockets reaching only the machine itself (net::LocalSockets),
    // for a game that won't start without a network; not an import's
    // question, so the scan can't say.
    kLocalNetwork = 1u << 14,
    // Win32Process::useFineCounter(): the scan can't say either.
    kFineCounter = 1u << 15,
    // Machine::voodooOpenGl: Reluva's MiniGL in place of the game's own
    // 3dfxgl.dll, and a Voodoo with Glide whose video filter its frames go
    // through; the scan sees only a library the game loads by name.
    kVoodooOpenGl = 1u << 16,
    kMsvcp71 = 1u << 17, // loadMsvcp71(), with addMsvcr71()
};

/** A Part, by the name `reluva-tool windows-needs` gives it and by its constant's. */
struct PartName {
    const char *scan;     // "useHostThreads()", "Machine::directX8"
    const char *constant; // "kHostThreads"
    uint32_t part;
};
/** Every Part, in its bits' order. */
std::span<const PartName> partNames();
/** The Part the scan calls `scan`; 0 if it names none. */
uint32_t partNamed(std::string_view scan);

/** One release of a game the engine plays, and how it's played (docs/engines/windows/records.md). */
struct GameRecord {
    std::string gameId;
    std::string name;    // the game's own, as the launcher shows it
    std::string release; // the release's, "Demo 1.0"
    std::string language;
    std::vector<FileSignature> files; // every one must match, as detection's table has them
    std::string program;              // its program, from the game's folder: "FLIGHT.EXE", "System\\UT2003.exe"
    // The game's folder is drive C:, the program at its root, what it
    // writes kept in the saves; the drive's label.
    std::string driveLabel;
    uint32_t parts = 0;         // Part, or'd
    std::string windowsVersion; // a windows_version setting's id; empty, Reluva's usual
    std::string cpu;            // a cpu setting's id, where the player's gives none; empty, none
    uint32_t memoryMb = 64;     // the program's memory
    // Room for native functions (Cpu's maxNatives): more moves every
    // native's address, so only for a game that needs it.
    uint32_t natives = x86::Cpu::kUsualNatives;
    // Registry values set before the program starts, as its installer
    // leaves them: key, name, text.
    std::vector<std::pair<std::string, std::pair<std::string, std::string>>> registry;
    // Where the program's exit function calls its list of what to do at
    // exit (a CALL through a pointer, FF 15): one called again while that
    // list runs ends the program there, as ExitProcess would, as the list
    // run twice calls through its empty entries. 0: none.
    uint32_t exitListCall = 0;
    // The program's functions run by host functions, where their bytes are
    // those named: the commonest, for speed.
    std::vector<x86::FunctionReplacement> replacedFunctions;

    // For the launcher (docs/launcher-integration.md).
    std::vector<std::string> icons; // iconCandidates
    std::vector<GameDocument> documents;
    NativeControls nativeControls = NativeControls::kUnreviewed;
    std::string nativeControlsNotice; // kLimited: what the game's own controls still change
    std::string resumeRestriction;
    std::string pauseRestriction;
    std::string fpsRestriction;
};

/** Every release the engine knows. */
const std::vector<GameRecord> &gameRecords();
/** The record for a game id and the release found in `dir`; null if none matches. */
const GameRecord *findRecord(const std::string &gameId, const std::filesystem::path &dir);
/** Detection's table, made from the records. */
std::vector<GameVariant> detectionTable();

} // namespace reluva::windows
