// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/directx/directx.h"
#include "emulation/x86/time_split.h"
#include "emulation/x86/win32.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::nightfire {

/**
 * The hosted game's counts at one moment, for what the gate records
 * (docs/engines/nightfire/PLAN.md, The gate): two of them make a window,
 * whose differences are what it took.
 */
struct GateSnapshot {
    uint64_t nanoseconds = 0; // on the steady clock
    uint64_t instructions = 0;
    std::vector<std::pair<std::string, uint64_t>> byModule; // instructions, by module
    // Where the wall clock's time went (x86::TimeSplit), by part.
    std::array<uint64_t, x86::TimeSplit::kParts> split{};
    // The other stand-ins' part of it, by the one called (TimeSplit::labelled()).
    std::vector<uint64_t> standIns;
    uint64_t drawThreadNanoseconds = 0; // added up over the draw threads
    uint64_t mixNanoseconds = 0;        // the sound's mixing, on its own thread
    uint64_t draws = 0;
    uint64_t pixelShaderDraws = 0;
    uint64_t cubeDraws = 0;
    uint64_t cubeTargetDraws = 0;
    uint64_t underruns = 0;            // x86::DirectSound::Freshness's
    uint64_t staleAudible = 0;         // the same
    x86::Win32Process::FileWork files; // what the file stand-ins asked of the host's file system
    uint64_t blockFits = 0;            // RenderD3D.dll's block fits stood in for natively (TextureBlocks)
    uint64_t nativeCalls = 0;          // x86::Cpu::nativeCalls()
};

/** What one run of the gate was: its scene and settings, as said in the report. */
struct GateRun {
    std::string map;
    uint32_t width = 640;
    uint32_t height = 480;
    x86::DirectX::Direct3D8Caps caps = x86::DirectX::Direct3D8Caps::kAll;
    x86::DirectX::DrawThreads drawThreads = x86::DirectX::DrawThreads::kAuto;
    bool nativeBlocks = true;
    bool nativeBlockFits = true; // RenderD3D.dll's, natively (-texture-blocks native)
    bool nativeVorbis = false;   // the music decoded natively (-vorbis native)
    bool closesBehind = false;   // files written closed on a thread of their own (-closes behind)
    bool sound = false;
    bool presentLate = false; // each Present showing the frame before
};

/** What a run measured: the load, and the frames of its window. */
struct GateResult {
    // The map command and the first frame drawn after it (by its number).
    std::optional<GateSnapshot> mapCommand;
    std::optional<GateSnapshot> firstDrawn;
    uint32_t firstDrawnFrame = 0;
    // The window: as its first frame was presented, and its last.
    std::optional<GateSnapshot> from;
    std::optional<GateSnapshot> to;
    uint32_t fromFrame = 0;
    std::vector<double> frameMs; // each of its frames, on the wall clock
    // Each of its frames as it was presented, after `from`: frameMs's, in turn.
    std::vector<GateSnapshot> frames;
    bool sound = false; // whether underruns were counted
    // The last frame's size, and where the triangles were drawn in the end.
    int frameWidth = 0;
    int frameHeight = 0;
    x86::DirectX::DrawThreads drewOn = x86::DirectX::DrawThreads::kAuto;
    // The stand-ins' names, by GateSnapshot::standIns's index.
    std::vector<std::string> standInNames;
    // Nanoseconds a read of the steady clock takes (clockRead()): a split
    // reads it twice a timed native call.
    double clockRead = 0;
};

/** Nanoseconds a read of the steady clock takes here, on average over many. */
double clockRead();

/**
 * The value under which `fraction` (0 to 1) of `values` lie, by the
 * nearest rank: the smallest at 0, the largest at 1; 0 for none.
 */
double percentile(std::vector<double> values, double fraction);

/** `-mode`'s "<width>x<height>"; nothing unless both are 1 to 4096. */
std::optional<std::pair<uint32_t, uint32_t>> parseMode(const std::string &text);
/** `-caps`'s all, no-pixel-shaders and one-texture. */
std::optional<x86::DirectX::Direct3D8Caps> parseCaps(const std::string &text);
/** `-draw`'s one, auto and gpu. */
std::optional<x86::DirectX::DrawThreads> parseDrawThreads(const std::string &text);
/** The names those take, for the report. */
///@{
const char *capsName(x86::DirectX::Direct3D8Caps caps);
const char *drawThreadsName(x86::DirectX::DrawThreads threads);
///@}

/**
 * The gate's report of a run, in lines of text: its settings; the load,
 * on both clocks, where its wall clock went (the parts of a hundredth of
 * a second or more, and the 8 other stand-ins that took the most, a
 * twentieth or more), what the file stand-ins asked of the host's file
 * system, the block fits stood in for, the native calls and the clock's
 * read; its window's frames a second, frame times and where a
 * frame's time went, with the other stand-ins that took the most; the
 * draws only the processor draws; and the sound's underruns. Nothing of the install or the CD key is in it.
 */
std::string gateReport(const GateRun &run, const GateResult &result);
/**
 * The window's `count` slowest frames, the slowest first, each on a line
 * of its own: its number and time, where its wall clock went (the parts of
 * a millisecond or more, and the 6 other stand-ins that took the most,
 * half a millisecond or more, by name), what the file stand-ins asked of the
 * host's file system, the draw threads' time, its draws, and its guest
 * instructions, by the modules with a tenth of them or more.
 */
std::string slowestReport(const GateResult &result, size_t count);
/** Direct3D's methods refused (DirectX::Measures::refused), a line each, or that none was. */
std::string refusalsReport(const std::map<std::string, uint64_t> &refused);
/** How the draws were made (DirectX::Measures::techniques), a line each, the most first. */
std::string techniquesReport(const std::map<std::string, uint64_t> &techniques);

} // namespace reluva::nightfire
