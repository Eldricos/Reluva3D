// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Sparkal command for running Streets.exe in the x86
// emulator: how far it gets, and what it asks for that nothing stands in
// for (docs/engines/sparkal/games/streets/systems/hosting.md).

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/sparkal/host/game_process.h"
#include "image/image.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using reluva::sparkal::GameProcess;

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

// The frame as a PNG.
bool writeFrame(const x86::DirectX::Frame &f, const std::filesystem::path &file) {
    image::Image picture;
    picture.w = f.width;
    picture.h = f.height;
    picture.rgba.resize(size_t(f.width) * size_t(f.height) * 4);
    for (size_t i = 0; i < f.pixels.size() && i * 4 + 3 < picture.rgba.size(); ++i) {
        const uint32_t argb = f.pixels[i];
        picture.rgba[i * 4] = uint8_t(argb >> 16);
        picture.rgba[i * 4 + 1] = uint8_t(argb >> 8);
        picture.rgba[i * 4 + 2] = uint8_t(argb);
        picture.rgba[i * 4 + 3] = 255;
    }
    return writeFile(file, image::encodePng(picture));
}

// Loads the program and runs it for up to the seconds given, saying what it
// opened, what nothing stands in for, the frames it showed, and where it
// stopped.
int cmdHost(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool sparkal host <game folder> [-seconds N] [-args \"...\"] [-files] "
                             "[-calls] [-trace count] [-shots folder] [-every frames] [-save folder]\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    double seconds = 30;
    std::string args;
    bool files = false;
    bool calls = false;
    size_t traceCount = 0;
    std::filesystem::path shots;
    uint64_t every = 30;
    std::filesystem::path save = std::filesystem::temp_directory_path() / "reluva-sparkal-host";
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-seconds" && a + 1 < argc)
            seconds = std::atof(argv[++a]);
        else if (arg == "-args" && a + 1 < argc)
            args = argv[++a];
        else if (arg == "-files")
            files = true;
        else if (arg == "-calls")
            calls = true;
        else if (arg == "-trace" && a + 1 < argc)
            traceCount = size_t(std::max(1, std::atoi(argv[++a])));
        else if (arg == "-shots" && a + 1 < argc)
            shots = argv[++a];
        else if (arg == "-every" && a + 1 < argc)
            every = std::max<uint64_t>(1, std::strtoull(argv[++a], nullptr, 0));
        else if (arg == "-save" && a + 1 < argc)
            save = argv[++a];
    }
    GameProcess game(dir, save, args);
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    // A line at a time: a long run is often stopped, and what it said so far is wanted.
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    process.output = [](const std::string &text) { std::printf("[program] %s", text.c_str()); };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("[message box] %s: %s\n", caption.c_str(), text.c_str());
    };
    if (files)
        process.fileOpened = [](const std::string &path, bool found) {
            std::printf("[file] %s%s\n", path.c_str(), found ? "" : "  (not found)");
        };
    std::atomic<uint64_t> frames{0};
    if (!shots.empty())
        std::filesystem::create_directories(shots);
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        const uint64_t n = ++frames;
        if (n == 1)
            std::printf("[frame] the first, %dx%d, after %llu instructions\n", f.width, f.height,
                        static_cast<unsigned long long>(cpu.executed()));
        if (shots.empty() || (n - 1) % every != 0 || f.width <= 0 || f.height <= 0)
            return;
        char name[32];
        std::snprintf(name, sizeof name, "frame_%05llu.png", static_cast<unsigned long long>(n));
        writeFrame(f, shots / name);
    };
    std::deque<std::string> recentCalls;
    std::mutex callsMutex;
    cpu.nativeTrace = [&](x86::Cpu &, const std::string &name) {
        std::lock_guard<std::mutex> lock(callsMutex);
        recentCalls.push_back(name);
        if (recentCalls.size() > 24)
            recentCalls.pop_front();
        if (calls)
            std::printf("[call] %s\n", name.c_str());
    };
    std::vector<uint32_t> recent(std::max<size_t>(traceCount, 1));
    size_t recentAt = 0;
    if (traceCount)
        cpu.trace = [&](x86::Cpu &c) { recent[recentAt++ % recent.size()] = c.eip; };

    if (Error e = game.load()) {
        std::printf("loading: %s\n", e.message.c_str());
        return 1;
    }
    for (const auto *m : process.modules())
        if (m->size)
            std::printf("%-12s at 0x%08x, %u bytes\n", m->name.c_str(), m->base, m->size);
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

    // Stopped after `seconds` of this machine's time.
    std::mutex doneMutex;
    std::condition_variable doneSignal;
    bool done = false;
    bool timedOut = false;
    std::thread timer([&] {
        std::unique_lock<std::mutex> lock(doneMutex);
        if (!doneSignal.wait_for(lock, std::chrono::duration<double>(seconds), [&] { return done; })) {
            timedOut = true;
            cpu.requestStop();
        }
    });
    const auto start = std::chrono::steady_clock::now();
    uint32_t exitCode = 0;
    const Error e = game.run(exitCode);
    {
        std::lock_guard<std::mutex> lock(doneMutex);
        done = true;
    }
    doneSignal.notify_all();
    timer.join();
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    if (e && !timedOut) {
        std::printf("the program failed after %llu instructions: %s\nlast stand-ins called:",
                    static_cast<unsigned long long>(cpu.executed()), e.message.c_str());
        for (const std::string &c : recentCalls)
            std::printf(" %s", c.c_str());
        std::printf("\nwhere: %s", where(game, cpu.faultEip ? cpu.faultEip : cpu.eip).c_str());
        if (traceCount) {
            std::printf("\nlast instructions:");
            for (size_t i = recentAt > recent.size() ? recentAt - recent.size() : 0; i < recentAt; ++i)
                std::printf(" %s", where(game, recent[i % recent.size()]).c_str());
        }
        std::printf("\n");
    } else if (timedOut) {
        std::printf("stopped after %.0f seconds", seconds);
    } else {
        std::printf("the program exited with %u", exitCode);
    }
    std::printf("; %llu frames shown, %llu instructions, %.1f million a second\n",
                static_cast<unsigned long long>(frames.load()), static_cast<unsigned long long>(cpu.executed()),
                double(cpu.executed()) / 1e6 / std::max(took, 1e-6));
    if (game.directX().frame().width > 0)
        writeFrame(game.directX().frame(), save / "last-frame.png");
    return e && !timedOut ? 1 : 0;
}

const Commands kCommands("sparkal", {
                                        {"host",
                                         "<game folder> [-seconds N] [-args \"...\"] [-files] [-calls] [-trace count] "
                                         "[-shots folder] [-every frames] [-save folder]",
                                         "runs Streets.exe in the x86 emulator, and says how far it gets", cmdHost},
                                    });

} // namespace
