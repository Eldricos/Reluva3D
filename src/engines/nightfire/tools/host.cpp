// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's James Bond 007: Nightfire command for the hosted game
// (docs/engines/nightfire/systems/hosting.md): its modules loaded and its
// engine started in the x86 emulator, as far as the host goes so far.

#include "common/stream.h"
#include "devtools/tool.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"
#include "engines/nightfire/host/game_host.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::nightfire::GameHost;

// FNV-1a, 64 bits, over the frames' pixels: the same run gives the same.
constexpr uint64_t kFnvBasis = 0xcbf29ce484222325ull;
constexpr uint64_t kFnvPrime = 0x100000001b3ull;

std::string frameName(uint32_t number) {
    char name[32];
    std::snprintf(name, sizeof name, "frame_%05u.tga", number);
    return name;
}

void saveFrame(const std::filesystem::path &path, const reluva::x86::DirectX::Frame &frame) {
    if (frame.width <= 0 || frame.height <= 0)
        return;
    reluva::image::Image picture;
    picture.w = frame.width;
    picture.h = frame.height;
    picture.rgba.resize(size_t(frame.width) * size_t(frame.height) * 4);
    for (size_t i = 0; i < frame.pixels.size() && i * 4 + 3 < picture.rgba.size(); ++i) {
        const uint32_t argb = frame.pixels[i];
        picture.rgba[i * 4] = uint8_t(argb >> 16);
        picture.rgba[i * 4 + 1] = uint8_t(argb >> 8);
        picture.rgba[i * 4 + 2] = uint8_t(argb);
        picture.rgba[i * 4 + 3] = 255;
    }
    reluva::writeFile(path, reluva::image::encodeTga(picture));
}

int cmdHost(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool nightfire host <install> [-cdkey key] [-map name] [-frames N] "
            "[-from N] [-shots dir] [-save dir] [-args \"...\"] [-heap MB] [-membank MB] [-clock instructionsPerMs] "
            "[-limit instructions] [-count] [-log]\n");
        return 2;
    }
    GameHost::Options options;
    options.install = argv[2];
    options.saveFolder = std::filesystem::temp_directory_path() / "reluva_nightfire_save";
    bool count = false;
    uint32_t from = 0; // the frame the measurement starts at (-from)
    std::filesystem::path shots;
    uint64_t checksum = kFnvBasis; // of every frame presented, its pixels in order
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        const bool more = a + 1 < argc;
        if (arg == "-save" && more)
            options.saveFolder = argv[++a];
        else if (arg == "-map" && more)
            options.map = argv[++a];
        else if (arg == "-frames" && more)
            options.frames = uint32_t(std::strtoul(argv[++a], nullptr, 10));
        else if (arg == "-from" && more)
            from = uint32_t(std::strtoul(argv[++a], nullptr, 10));
        else if (arg == "-shots" && more)
            shots = argv[++a];
        else if (arg == "-cdkey" && more)
            options.cdKey = argv[++a];
        else if (arg == "-args" && more)
            options.commandLine = argv[++a];
        else if (arg == "-heap" && more)
            options.heapMb = uint32_t(std::strtoul(argv[++a], nullptr, 10));
        else if (arg == "-membank" && more)
            options.membankMb = uint32_t(std::strtoul(argv[++a], nullptr, 10));
        else if (arg == "-clock" && more)
            options.instructionsPerMs = uint32_t(std::strtoul(argv[++a], nullptr, 10));
        else if (arg == "-limit" && more)
            options.instructionLimit = std::strtoull(argv[++a], nullptr, 0);
        else if (arg == "-count")
            count = true;
        else if (arg == "-log")
            options.log = [](const std::string &line) {
                std::printf("  %s%s", line.c_str(), !line.empty() && line.back() == '\n' ? "" : "\n");
            };
        else {
            std::fprintf(stderr, "unknown option %s\n", arg.c_str());
            return 2;
        }
    }
    if (!shots.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(shots, ec);
    }
    uint32_t number = 0;
    uint32_t plain = 0; // frames of one colour: cleared, with nothing drawn
    // As frame `from` is presented: the instructions by module so far, and the time.
    std::vector<std::pair<std::string, uint64_t>> atFrom;
    std::chrono::steady_clock::time_point fromTime;
    GameHost *running = nullptr;
    options.presented = [&](const reluva::x86::DirectX::Frame &frame) {
        ++number;
        if (from && number == from && running) {
            atFrom = running->instructionsByModule();
            fromTime = std::chrono::steady_clock::now();
        }
        bool one = true;
        for (uint32_t pixel : frame.pixels) {
            checksum = (checksum ^ (pixel & 0xffffffu)) * kFnvPrime;
            one = one && ((pixel ^ frame.pixels.front()) & 0xffffffu) == 0;
        }
        plain += one ? 1 : 0;
        if (!shots.empty())
            saveFrame(shots / frameName(number), frame);
    };
    GameHost host(options);
    running = &host;
    if (Error e = host.load()) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    const GameHost::Stop stop = host.start();
    std::printf("modules:\n");
    for (const auto &[name, base] : host.modules())
        std::printf("  0x%08x %s\n", base, name.c_str());
    const auto [heapBase, heapSize] = host.heap();
    std::printf("engine heap: 0x%08x, %u bytes\n", heapBase, heapSize);
    std::printf("main thread's stack: below 0x%08x\n", host.process().stackTop());
    std::printf("memory bank: %u bytes\n", std::min(options.membankMb, reluva::nightfire::Layout::kMembankMbMost)
                                               << 20);
    std::printf("stopped: %s: %s\n", stop.code.c_str(), stop.detail.c_str());
    std::printf("datagrams sent, all lost: %zu\n", host.datagramsLost());
    std::printf("frames: %u presented, %llu of the engine's\n", host.framesPresented(),
                static_cast<unsigned long long>(host.engineFrames()));
    if (host.framesPresented()) {
        std::printf("frames' checksum: %016llx\n", static_cast<unsigned long long>(checksum));
        std::printf("frames of one colour: %u\n", plain);
    }
    if (count) {
        std::printf("instructions by module:\n");
        for (const auto &[module, instructions] : host.instructionsByModule())
            std::printf("  %12llu %s\n", static_cast<unsigned long long>(instructions),
                        module.empty() ? "(no module)" : module.c_str());
    }
    std::printf("instructions: %llu\n", static_cast<unsigned long long>(host.instructions()));
    if (from && number > from) {
        // Wall time: this machine's alone, so not for a record.
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - fromTime).count();
        const uint32_t frames = number - from;
        uint64_t all = 0;
        std::printf("from frame %u, %u frames:\n", from, frames);
        const auto now = host.instructionsByModule();
        for (const auto &[module, instructions] : now) {
            uint64_t before = 0;
            for (const auto &[m, n] : atFrom)
                if (m == module)
                    before = n;
            all += instructions - before;
            if (instructions > before)
                std::printf("  %12llu a frame %s\n", static_cast<unsigned long long>((instructions - before) / frames),
                            module.empty() ? "(no module)" : module.c_str());
        }
        std::printf("  %12llu a frame in all\n", static_cast<unsigned long long>(all / frames));
        std::printf("  %.2f seconds, %.1f frames a second, %.0f million instructions a second\n", seconds,
                    seconds > 0 ? frames / seconds : 0.0, seconds > 0 ? double(all) / seconds / 1e6 : 0.0);
    }
    return 0;
}

const Commands kCommands(
    "nightfire",
    {
        {"host",
         "<install> [-cdkey key] [-map name] [-frames N] [-from N] [-shots dir] [-save dir] [-args \"...\"] [-heap MB] "
         "[-membank MB] [-clock N] [-limit N] [-count] [-log]",
         "load the game's modules in the x86 emulator and start its engine with the CD key -cdkey (never "
         "printed; tests use an obviously made-up one), with -map a map, "
         "running -frames frames (saved to -shots as TGA; -from: what those from the Nth on took): the modules and their bases, where it "
         "stopped and why, the frames presented and their checksum, and with -count the "
         "instructions run in each module",
         cmdHost},
    });

} // namespace
