// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's command for running Wheel3.exe in the x86 interpreter,
// without a window: how far it gets, what it draws, and what it asks for
// that nothing stands in for
// (docs/engines/artech/games/wof2003/systems/hosting.md).

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/artech/host/game_process.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <string>

namespace {

using namespace reluva::tool;

constexpr const char *kUsage =
    "usage: reluva-tool artech run <game folder> <save folder> [-seconds N] [-frames <folder>] [-calls N]\n";

int cmdRun(int argc, char **argv) {
    if (argc < 4) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    double seconds = 30;
    std::filesystem::path frames;
    long calls = 0;
    for (int i = 4; i < argc; ++i) {
        if (std::strcmp(argv[i], "-seconds") == 0 && i + 1 < argc) {
            seconds = std::atof(argv[++i]);
        } else if (std::strcmp(argv[i], "-frames") == 0 && i + 1 < argc) {
            frames = argv[++i];
        } else if (std::strcmp(argv[i], "-calls") == 0 && i + 1 < argc) {
            calls = std::atol(argv[++i]);
        } else {
            std::fputs(kUsage, stderr);
            return 2;
        }
    }
    reluva::artech::GameProcess game(argv[2], argv[3]);
    auto &process = game.process();
    process.output = [](const std::string &text) { std::fputs(text.c_str(), stderr); };
    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };
    uint64_t shown = 0;
    uint64_t saved = 0;
    double nextSave = 0;
    if (!frames.empty())
        std::filesystem::create_directories(frames);
    // The frames shown, one a second at most, as PNGs: what it got to.
    game.directX().presented = [&](const reluva::x86::DirectX::Frame &frame) {
        ++shown;
        if (frames.empty() || elapsed() < nextSave)
            return;
        nextSave = elapsed() + 1;
        reluva::image::Image picture{frame.width, frame.height,
                                     std::vector<uint8_t>(size_t(frame.width) * frame.height * 4)};
        for (size_t i = 0; i < frame.pixels.size(); ++i) {
            const uint32_t argb = frame.pixels[i];
            uint8_t *rgba = picture.rgba.data() + i * 4;
            rgba[0] = uint8_t(argb >> 16);
            rgba[1] = uint8_t(argb >> 8);
            rgba[2] = uint8_t(argb);
            rgba[3] = 255;
        }
        char name[32];
        std::snprintf(name, sizeof(name), "%04llu.png", static_cast<unsigned long long>(saved++));
        reluva::writeFile(frames / name, reluva::image::encodePng(picture));
    };
    // The last calls to the stand-ins, with their first arguments and where
    // from, printed when the run stops: what led up to it. A call the same
    // as one of the last few is counted there instead, so a thread polling
    // doesn't push the rest out.
    struct Call {
        std::string line;
        uint64_t times = 1;
    };
    std::deque<Call> recent;
    constexpr size_t kFolded = 4;
    if (calls > 0)
        game.cpu().nativeTrace = [&](reluva::x86::Cpu &cpu, const std::string &name) {
            const uint32_t esp = cpu.reg[reluva::x86::Cpu::ESP];
            const auto word = [&](uint32_t at) { return cpu.valid(esp + at, 4) ? cpu.read32(esp + at) : 0u; };
            char line[256];
            std::snprintf(line, sizeof(line), "  %08x  %s(%08x, %08x, %08x, %08x)", word(0), name.c_str(), word(4),
                          word(8), word(12), word(16));
            for (size_t i = 0; i < std::min(kFolded, recent.size()); ++i) {
                Call &call = recent[recent.size() - 1 - i];
                if (call.line == line) {
                    ++call.times;
                    return;
                }
            }
            recent.push_back({line});
            if (recent.size() > size_t(calls))
                recent.pop_front();
        };
    process.onSlice = [&](reluva::x86::Cpu &) {
        if (elapsed() >= seconds)
            process.requestExit();
    };
    process.idleTick = [&] {
        if (elapsed() >= seconds)
            process.requestExit();
    };
    if (reluva::Error err = game.load()) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    uint32_t exitCode = 0;
    const reluva::Error err = game.run(exitCode);
    const double took = elapsed();
    std::printf("ran %.1f s, %llu instructions (%.1f million a second), %llu frames shown\n", took,
                static_cast<unsigned long long>(game.cpu().executed()), double(game.cpu().executed()) / took / 1e6,
                static_cast<unsigned long long>(shown));
    if (!recent.empty()) {
        std::printf("the last %zu calls to stand-ins (returning to, name, arguments):\n", recent.size());
        for (const Call &call : recent) {
            if (call.times > 1)
                std::printf("%s x%llu\n", call.line.c_str(), static_cast<unsigned long long>(call.times));
            else
                std::printf("%s\n", call.line.c_str());
        }
    }
    if (err)
        std::printf("stopped: %s\n", err.message.c_str());
    else
        std::printf("ended, exit code %u\n", exitCode);
    return err ? 1 : 0;
}

const Commands kCommands("artech", {
                                       {"run", "<game folder> <save folder> [-seconds N] [-frames <folder>] [-calls N]",
                                        "run Wheel3.exe in the x86 interpreter and say how far it gets", cmdRun},
                                   });

} // namespace
