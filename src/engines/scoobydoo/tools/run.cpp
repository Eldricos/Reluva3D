// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo command for running Jinx at the Sphinx's own
// program in the x86 interpreter
// (docs/engines/scoobydoo/games/jinx/systems/running.md).

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/host/game_process.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::scoobydoo;

// An address as module+offset, or a stand-in's name.
std::string where(GameProcess &game, uint32_t a) {
    if (const std::string *n = game.cpu().nativeName(a))
        return "[" + *n + "]";
    char buf[96];
    for (const auto *m : game.process().modules())
        if (a >= m->base && a < m->base + m->size) {
            std::snprintf(buf, sizeof buf, "%s+0x%x", m->name.c_str(), a - m->base);
            return buf;
        }
    std::snprintf(buf, sizeof buf, "0x%08x", a);
    return buf;
}

// Loads Scooby.exe, runs it, and says how far it got: what nothing stands
// in for, the stand-ins called, the frames drawn, and where a failure was.
int cmdRun(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool scoobydoo run <game folder> [-log] [-files] [-limit instructions] "
            "[-trace count] [-calls count] [-save folder] [-shots folder] [-every frames] "
            "[-cpu ID] [-mhz N] [-windows ID] [-ram ID] [-card ID] [-video-filter on|off] [-voodoo none|voodoo1|voodoo2]\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    bool log = false;
    bool files = false;
    uint64_t limit = 2000000000ull;
    size_t traceCount = 0;
    size_t callCount = 40;
    std::string saveDir;
    std::string shotsDir;
    uint64_t every = 25;
    // -cpu, -mhz, -windows, -ram, -card, -video-filter and -voodoo: the machine the program is told of, as
    // the cpu, cpu_mhz, windows_version, memory, graphics_card and card_video_filter settings give it.
    HostedMachine machine;
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        if (std::string error; hostedMachineArgument(argc, argv, a, machine, error)) {
            if (!error.empty()) {
                std::fprintf(stderr, "%s\n", error.c_str());
                return 2;
            }
        } else if (arg == "-log")
            log = true;
        else if (arg == "-files")
            files = true;
        else if (arg == "-limit" && a + 1 < argc)
            limit = std::strtoull(argv[++a], nullptr, 0);
        else if (arg == "-trace" && a + 1 < argc)
            traceCount = size_t(std::max(1, std::atoi(argv[++a])));
        else if (arg == "-calls" && a + 1 < argc)
            callCount = size_t(std::max(1, std::atoi(argv[++a])));
        else if (arg == "-save" && a + 1 < argc)
            saveDir = argv[++a];
        else if (arg == "-shots" && a + 1 < argc)
            shotsDir = argv[++a];
        else if (arg == "-every" && a + 1 < argc)
            every = std::max<uint64_t>(1, std::strtoull(argv[++a], nullptr, 0));
    }

    GameProcess game(argv[2], saveDir, GameProcess::kMemoryMb, machine);
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    cpu.setInstructionLimit(limit);
    process.output = [](const std::string &text) { std::printf("[program] %s\n", text.c_str()); };
    if (files)
        process.fileOpened = [](const std::string &path, bool found) {
            std::printf("[file] %s%s\n", path.c_str(), found ? "" : "  (not found)");
        };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("[message box] %s: %s\n", caption.c_str(), text.c_str());
    };
    if (!shotsDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(shotsDir, ec);
    }
    // A frame: each blit to the window through GDI (-shots: every `every`th, as frame_NNNNN.tga).
    uint64_t frames = 0;
    process.windowDrawn = [&](uint32_t, const uint32_t *pixels, int width, int height) {
        frames++;
        if (shotsDir.empty() || (frames - 1) % every != 0 || width <= 0 || height <= 0)
            return;
        image::Image picture;
        picture.w = width;
        picture.h = height;
        picture.rgba.resize(size_t(width) * size_t(height) * 4);
        for (size_t i = 0; i < size_t(width) * size_t(height); ++i) {
            picture.rgba[i * 4] = uint8_t(pixels[i] >> 16);
            picture.rgba[i * 4 + 1] = uint8_t(pixels[i] >> 8);
            picture.rgba[i * 4 + 2] = uint8_t(pixels[i]);
            picture.rgba[i * 4 + 3] = 255;
        }
        char name[32];
        std::snprintf(name, sizeof name, "frame_%05llu.tga", static_cast<unsigned long long>(frames));
        writeFile(std::filesystem::path(shotsDir) / name, image::encodeTga(picture));
    };

    std::vector<uint32_t> recent(std::max<size_t>(traceCount, 1));
    size_t recentAt = 0;
    if (traceCount)
        cpu.trace = [&](x86::Cpu &c) { recent[recentAt++ % recent.size()] = c.eip; };
    std::deque<std::string> calls;
    std::string last;
    unsigned repeats = 0;
    cpu.nativeTrace = [&](x86::Cpu &, const std::string &name) {
        calls.push_back(name);
        if (calls.size() > callCount)
            calls.pop_front();
        if (!log)
            return;
        if (name == last) {
            repeats++;
            return;
        }
        if (repeats > 1)
            std::printf("  (x%u)\n", repeats);
        std::printf("[call] %s\n", name.c_str());
        last = name;
        repeats = 1;
    };
    auto report = [&](const Error &e) {
        std::printf("The program failed after %llu instructions: %s\nlast stand-ins called:",
                    static_cast<unsigned long long>(cpu.executed()), e.message.c_str());
        for (const std::string &c : calls)
            std::printf(" %s", c.c_str());
        std::printf("\nwhere: %s", where(game, cpu.faultEip ? cpu.faultEip : cpu.eip).c_str());
        if (traceCount) {
            std::printf("\nlast instructions:");
            for (size_t i = recentAt > recent.size() ? recentAt - recent.size() : 0; i < recentAt; ++i)
                std::printf(" %s", where(game, recent[i % recent.size()]).c_str());
        }
        std::printf("\nframes drawn: %llu\nthreads:\n%s", static_cast<unsigned long long>(frames),
                    process.describeThreads().c_str());
        return 1;
    };

    if (Error e = game.load()) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    std::map<std::string, std::vector<std::string>> missing;
    for (const std::string &m : process.missingImports()) {
        const size_t bang = m.find('!');
        missing[m.substr(0, bang)].push_back(m.substr(bang + 1));
    }
    std::printf("not stood in for: %zu functions\n", process.missingImports().size());
    for (const auto &[dll, names] : missing) {
        std::printf("  %s (%zu):", dll.c_str(), names.size());
        for (const std::string &n : names)
            std::printf(" %s", n.c_str());
        std::printf("\n");
    }
    uint32_t exitCode = 0;
    if (Error e = game.run(exitCode))
        return report(e);
    std::printf("the program exited with %u after %llu instructions, %llu frames drawn\n", exitCode,
                static_cast<unsigned long long>(cpu.executed()), static_cast<unsigned long long>(frames));
    return 0;
}

const reluva::tool::Commands
    kCommands("scoobydoo",
              {
                  {"run",
                   "<game folder> [-log] [-files] [-limit instructions] [-trace count] [-calls count] [-save folder] "
                   "[-shots folder] [-every frames]",
                   "run Scooby.exe in the x86 interpreter, and say how far it gets: what nothing stands in for, the "
                   "stand-ins called, the frames drawn, where a failure was",
                   cmdRun},
              });

} // namespace
