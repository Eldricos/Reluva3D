// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// James Bond 007: Nightfire's gate measurements, without the game: the
// frame times' percentiles, the options' values, and the report's text
// from made-up counts.
//
//   reluva-tests nightfire.unit.gate

#include "engines/nightfire/host/gate.h"
#include "tests/support/test.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using Caps = x86::DirectX::Direct3D8Caps;
using Threads = x86::DirectX::DrawThreads;
using Split = x86::TimeSplit;

namespace {

void testPercentile() {
    const std::vector<double> five = {5, 1, 4, 2, 3};
    CHECK(nightfire::percentile(five, 0) == 1 && nightfire::percentile(five, 0.2) == 1);
    CHECK(nightfire::percentile(five, 0.21) == 2 && nightfire::percentile(five, 0.5) == 3);
    CHECK(nightfire::percentile(five, 0.95) == 5 && nightfire::percentile(five, 1) == 5);
    CHECK(nightfire::percentile(five, 2) == 5 && nightfire::percentile(five, -1) == 1);
    CHECK(nightfire::percentile({}, 0.5) == 0);
    CHECK(nightfire::percentile({7}, 0.99) == 7);
}

void testOptions() {
    CHECK((nightfire::parseMode("1024x768") == std::pair<uint32_t, uint32_t>{1024, 768}));
    CHECK((nightfire::parseMode("4096x1") == std::pair<uint32_t, uint32_t>{4096, 1}));
    for (const char *bad : {"1024x", "x768", "0x480", "640x0", "4097x480", "10a4x768", "1024X768", "1024x768x32", "",
                            "+640x480", "00640x480"})
        CHECK(!nightfire::parseMode(bad));
    for (const Caps caps : {Caps::kAll, Caps::kNoPixelShaders, Caps::kOneTexture})
        CHECK(nightfire::parseCaps(nightfire::capsName(caps)) == caps);
    CHECK(std::string(nightfire::capsName(Caps::kNoPixelShaders)) == "no-pixel-shaders");
    CHECK(!nightfire::parseCaps("none") && !nightfire::parseCaps("All"));
    for (const Threads threads : {Threads::kOne, Threads::kAuto, Threads::kGpu})
        CHECK(nightfire::parseDrawThreads(nightfire::drawThreadsName(threads)) == threads);
    CHECK(std::string(nightfire::drawThreadsName(Threads::kAlways)) == "auto");
    CHECK(!nightfire::parseDrawThreads("two"));
}

void testReport() {
    nightfire::GateRun run;
    run.map = "made_up";
    run.caps = Caps::kNoPixelShaders;
    run.drawThreads = Threads::kOne;
    run.nativeBlocks = false;
    run.sound = true;
    nightfire::GateResult result;
    // Only the settings, before anything has run.
    CHECK(nightfire::gateReport(run, result) ==
          "made_up, 640x480, capabilities no-pixel-shaders, draw threads one, native code for the blocks off, the "
          "renderer's block fits native, the music decoded emulated, files closed inline, sound on\n");
    nightfire::GateSnapshot map;
    map.nanoseconds = 1'000'000'000;
    map.instructions = 1000;
    result.mapCommand = map;
    CHECK(nightfire::gateReport(run, result).ends_with("  load: no frame drawn\n"));
    nightfire::GateSnapshot drawn = map;
    drawn.nanoseconds += 2'500'000'000;
    drawn.instructions += 2'500'000'000;
    result.firstDrawn = drawn;
    result.firstDrawnFrame = 7;
    nightfire::GateSnapshot from;
    from.nanoseconds = 10'000'000'000;
    from.instructions = 10'000'000'000;
    from.byModule = {{"a.dll", 100}, {"b.dll", 50}};
    from.underruns = 1;
    from.staleAudible = 1;
    from.split[Split::kGuest] = 3'000'000'000;
    from.draws = 100;
    nightfire::GateSnapshot to = from;
    to.nanoseconds += 2'000'000'000;
    to.instructions += 400'000'000;
    to.byModule = {{"a.dll", 500}, {"b.dll", 50}, {"", 4}};
    to.split[Split::kGuest] += 1'000'000'000;
    to.split[Split::kDrawing] = 400'000'000;
    to.drawThreadNanoseconds = 600'000'000;
    to.mixNanoseconds = 20'000'000;
    to.draws += 800;
    to.nativeCalls = 240;
    to.pixelShaderDraws = 4;
    to.cubeTargetDraws = 2;
    to.underruns = 3;
    to.staleAudible = 5;
    result.from = from;
    result.to = to;
    result.fromFrame = 9;
    result.frameMs = {10, 30, 20, 40};
    result.sound = true;
    result.frameWidth = 640;
    result.frameHeight = 480;
    const std::string want =
        "made_up, 640x480, capabilities no-pixel-shaders, draw threads one, native code for the blocks off, the "
        "renderer's block fits native, the music decoded emulated, files closed inline, sound on\n"
        "  load, from the map command to the first frame drawn (frame 7): 2.50 seconds, 2.50 billion instructions\n"
        "  the load's wall clock, seconds:\n"
        "  the load's files opened 0, paths asked about 0, folders read for names 0, folders searched 0, folders made "
        "0; block fits stood in for 0; native calls 0, the steady clock read in 0 ns\n"
        "  4 frames from frame 9: 2.00 seconds, 2.0 frames a second, 200 million instructions a second, "
        "100000000 a frame\n"
        "  frames presented at 640x480\n"
        "  frame times, ms: median 20.0, 95th 40.0, 99th 40.0, worst 40.0\n"
        "  a frame's wall clock, ms:\n"
        "       0.00 the host\n"
        "     250.00 the program's code\n"
        "       0.00 other stand-ins\n"
        "       0.00 Direct3D, the rest\n"
        "       0.00 vertices\n"
        "     100.00 drawing\n"
        "       0.00 waiting for drawing\n"
        "       0.00 presenting\n"
        "       0.00 sound\n"
        "       0.00 every thread waiting\n"
        "  beside it, ms a frame: the draw threads 150.00, added up; the sound's mixing 5.00\n"
        "  native calls a frame: 60.0\n"
        "  draws a frame: 200.0; drawn only by the processor: 1.0 with a pixel shader, 0.0 from a cube, "
        "0.5 into a cube\n"
        "  sound underruns: 2 (stale blocks heard: 4)\n"
        "  guest instructions a frame, by module:\n"
        "             100 a.dll\n"
        "               1 (no module)\n";
    CHECK(nightfire::gateReport(run, result) == want);
    result.sound = false;
    CHECK(nightfire::gateReport(run, result).find("  sound underruns: not counted, the sound off\n") !=
          std::string::npos);
    // A GPU asked for and not found.
    run.drawThreads = Threads::kGpu;
    CHECK(
        nightfire::gateReport(run, result)
            .find(
                "draw threads gpu, native code for the blocks off, the renderer's block fits native, the music decoded emulated, files closed inline, sound on\n"
                "  no GPU: drawn on the draw threads (auto)\n") != std::string::npos);
    result.drewOn = Threads::kGpu;
    CHECK(nightfire::gateReport(run, result).find("no GPU") == std::string::npos);
    // Frames shown a Present late, said.
    run.presentLate = true;
    CHECK(nightfire::gateReport(run, result).find("sound on, frames shown a Present late\n") != std::string::npos);
    // The renderer's own block fits run.
    run.nativeBlockFits = false;
    CHECK(
        nightfire::gateReport(run, result)
            .find(", the renderer's block fits emulated, the music decoded emulated, files closed inline, sound on") !=
        std::string::npos);
    run.nativeVorbis = true;
    CHECK(nightfire::gateReport(run, result).find(", the music decoded native, files closed inline, sound on") !=
          std::string::npos);
}

void testLists() {
    CHECK(nightfire::refusalsReport({}) == "  DirectX's methods refused: none\n");
    CHECK(nightfire::refusalsReport({{"IDirect3DDevice8::CreateTexture 0x8876086c", 3}, {"IDirect3D8::B 0x1", 1}}) ==
          "  DirectX's methods refused, and how often:\n"
          "           1 IDirect3D8::B 0x1\n"
          "           3 IDirect3DDevice8::CreateTexture 0x8876086c\n");
    CHECK(nightfire::techniquesReport({{"FVF 0x144, 1 stage", 2}, {"FVF 0x152, pixel shader 3", 9}, {"b", 2}}) ==
          "  the run's draws, loading's too, by how they were made (Direct3D 8's states):\n"
          "             9 FVF 0x152, pixel shader 3\n"
          "             2 FVF 0x144, 1 stage\n"
          "             2 b\n");
}

void testSlowest() {
    nightfire::GateResult result;
    CHECK(nightfire::slowestReport(result, 2).empty());
    nightfire::GateSnapshot at;
    at.nanoseconds = 1'000'000'000;
    at.byModule = {{"a.dll", 0}, {"b.dll", 0}};
    result.from = at;
    result.fromFrame = 40;
    // Three frames of 10, 30 and 20 ms, the second the game's own code.
    const std::vector<std::pair<uint64_t, uint64_t>> each = {{1'000'000, 100}, {25'000'000, 0}, {500'000, 5}};
    for (size_t i = 0; i < each.size(); ++i) {
        at.nanoseconds += uint64_t(result.frameMs.size() + 1) * 10'000'000;
        at.split[Split::kGuest] += each[i].first;
        at.split[Split::kDrawWait] += 2'000'000;
        at.drawThreadNanoseconds += 7'000'000;
        at.draws += 10 * (i + 1);
        at.instructions += 3'000'000 + each[i].second * 1'000'000;
        at.byModule[0].second += 3'000'000;
        at.byModule[1].second += each[i].second * 1'000'000;
        if (i == 1) // the file stand-ins' work, in that frame alone
            at.files = {40, 1, 2, 0, 3};
        result.frames.push_back(at);
    }
    result.frameMs = {10, 30, 20};
    CHECK(nightfire::slowestReport(result, 0).empty());
    CHECK(nightfire::slowestReport(result, 2) ==
          "  the slowest frames, ms:\n"
          "    frame 42, 30.0: the program's code 25.0; waiting for drawing 2.0; files opened 3, paths asked about "
          "40, folders read for names 1, folders searched 2, folders made 0; the draw threads 7.0; 20 draws; 3.00 "
          "million instructions, a.dll 3.00\n"
          "    frame 43, 20.0: waiting for drawing 2.0; the draw threads 7.0; 30 draws; 8.00 million instructions, "
          "a.dll 3.00, b.dll 5.00\n");
    CHECK(nightfire::slowestReport(result, 9).find("    frame 41, 10.0: the program's code 1.0;") != std::string::npos);
    // Frames that don't match their times aren't listed.
    result.frames.pop_back();
    CHECK(nightfire::slowestReport(result, 2).empty());
}

// The other stand-ins by name: the most first, in the report those of a
// twentieth of a millisecond a frame or more, in a slow frame's line
// those of half a millisecond or more.
void testStandIns() {
    nightfire::GateResult result;
    result.standInNames = {"", "K!Sleep", "K!Tiny", "K!CreateFileA", "K!None"};
    nightfire::GateSnapshot from;
    from.standIns = {0, 1'000'000};
    nightfire::GateSnapshot to = from;
    to.nanoseconds = 20'000'000;
    to.split[Split::kNative] = 5'000'000;
    to.standIns = {7'000'000, 4'000'000, 400'000, 1'600'000, 10'000};
    result.from = from;
    result.to = to;
    result.frames = {to};
    result.frameMs = {20};
    result.fromFrame = 60;
    // The load's: a hundredth of a second a part or more, a twentieth a
    // stand-in; the files asked about, and the block fits, over it.
    nightfire::GateSnapshot map;
    map.split[Split::kGuest] = 1'000'000'000;
    map.standIns = {0, 0, 0, 100'000'000};
    map.files = {10, 1, 0, 2, 0};
    map.blockFits = 5;
    nightfire::GateSnapshot drawn = map;
    drawn.split[Split::kGuest] += 2'500'000'000;
    drawn.split[Split::kNative] = 400'000'000;
    drawn.split[Split::kSound] = 9'999'999;
    drawn.split[Split::kPresent] = 10'000'000;
    drawn.standIns = {0, 250'000'000, 49'999'999, 150'000'000, 50'000'000};
    drawn.files = {110, 4, 1, 3, 2};
    drawn.blockFits = 805;
    map.nativeCalls = 10;
    drawn.nativeCalls = 1010;
    result.clockRead = 24.6;
    result.mapCommand = map;
    result.firstDrawn = drawn;
    CHECK(nightfire::gateReport({}, result)
              .find("  the load's wall clock, seconds:\n"
                    "       2.50 the program's code\n"
                    "       0.40 other stand-ins\n"
                    "              0.25 K!Sleep\n"
                    "              0.05 K!CreateFileA\n"
                    "              0.05 K!None\n"
                    "       0.01 presenting\n"
                    "  the load's files opened 2, paths asked about 100, folders read for names 3, folders searched 1, "
                    "folders made 1; block fits stood in for 800; native calls 1000, the steady clock read in 25 "
                    "ns\n") != std::string::npos);
    CHECK(nightfire::slowestReport(result, 1).starts_with(
        "  the slowest frames, ms:\n"
        "    frame 61, 20.0: other stand-ins 5.0 (K!Sleep 3.0, K!CreateFileA 1.6); the draw threads 0.0;"));
    CHECK(nightfire::gateReport({}, result)
              .find("       5.00 other stand-ins\n"
                    "              3.00 K!Sleep\n"
                    "              1.60 K!CreateFileA\n"
                    "              0.40 K!Tiny\n"
                    "       0.00 Direct3D, the rest\n") != std::string::npos);
}

const test::Suite kSuite("nightfire.unit.gate",
                         {
                             {"percentile", [](const std::filesystem::path &) { testPercentile(); }},
                             {"stand-ins", [](const std::filesystem::path &) { testStandIns(); }},
                             {"options", [](const std::filesystem::path &) { testOptions(); }},
                             {"report", [](const std::filesystem::path &) { testReport(); }},
                             {"lists", [](const std::filesystem::path &) { testLists(); }},
                             {"slowest", [](const std::filesystem::path &) { testSlowest(); }},
                         });

} // namespace
