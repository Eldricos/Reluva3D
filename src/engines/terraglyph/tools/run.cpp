// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's TerraGlyph command for running Phantom of the Knight's own
// program in the x86 interpreter (docs/engines/terraglyph/systems/running.md).

#include "common/events.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "emulation/x86/com.h"
#include "engines/terraglyph/host/game_process.h"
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
using namespace reluva::terraglyph;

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

void saveFrame(const x86::DirectX::Frame &f, const std::filesystem::path &file) {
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
    writeFile(file, image::encodeTga(picture));
}

// Loads binkw32.dll and Scooby.exe, runs the library's start-up and the
// program, and says how far they got: what nothing stands in for, the
// stand-ins called, the files opened, the frames shown, and where a
// failure was.
int cmdRun(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool terraglyph run <game folder> [-log] [-files] [-limit instructions] "
                             "[-calls count] [-save folder] [-shots folder] [-every frames] [-until frame] "
                             "[-click frame@x,y]... [-key frame@key]... [-at address]...\n");
        return 2;
    }
    // A line at a time: a long run is often stopped, and what it said so far is wanted.
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    bool log = false;
    bool files = false;
    uint64_t limit = 4000000000ull;
    size_t callCount = 40;
    std::string saveDir;
    std::string shotsDir;
    uint64_t every = 25;
    uint64_t untilFrame = 0;
    // -click: at a frame, a left click at a point of the picture, let go at
    // the next frame; -key: a key pressed at a frame, let go at the next.
    struct Click {
        uint64_t frame;
        int x;
        int y;
    };
    std::vector<Click> clicks;
    struct KeyPress {
        uint64_t frame;
        uint32_t vk;
        uint32_t scan;
        std::string name;
    };
    std::vector<KeyPress> keys;
    std::vector<uint32_t> at;
    auto keyNamed = [](const std::string &n) -> uint32_t {
        static const std::map<std::string, uint32_t> kNames = {
            {"space", key::kSpace}, {"return", key::kReturn}, {"escape", key::kEscape}};
        if (const auto it = kNames.find(n); it != kNames.end())
            return it->second;
        return n.size() == 1 ? uint32_t(uint8_t(n[0])) : 0;
    };
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-log")
            log = true;
        else if (arg == "-files")
            files = true;
        else if (arg == "-limit" && a + 1 < argc)
            limit = std::strtoull(argv[++a], nullptr, 0);
        else if (arg == "-calls" && a + 1 < argc)
            callCount = size_t(std::max(1, std::atoi(argv[++a])));
        else if (arg == "-save" && a + 1 < argc)
            saveDir = argv[++a];
        else if (arg == "-shots" && a + 1 < argc)
            shotsDir = argv[++a];
        else if (arg == "-every" && a + 1 < argc)
            every = std::max<uint64_t>(1, std::strtoull(argv[++a], nullptr, 0));
        else if (arg == "-at" && a + 1 < argc)
            at.push_back(uint32_t(std::strtoul(argv[++a], nullptr, 0)));
        else if (arg == "-until" && a + 1 < argc)
            untilFrame = std::strtoull(argv[++a], nullptr, 0);
        else if (arg == "-click" && a + 1 < argc) {
            unsigned long long frame = 0;
            Click k{};
            if (std::sscanf(argv[++a], "%llu@%d,%d", &frame, &k.x, &k.y) == 3) {
                k.frame = frame;
                clicks.push_back(k);
            }
        } else if (arg == "-key" && a + 1 < argc) {
            unsigned long long frame = 0;
            char name[16] = {};
            if (std::sscanf(argv[++a], "%llu@%15s", &frame, name) == 2) {
                KeyPress k{frame, 0, 0, name};
                if (x86::windowsKey(keyNamed(name), k.vk, k.scan))
                    keys.push_back(k);
                else
                    std::fprintf(stderr, "-key: no key %s\n", name);
            }
        }
    }

    GameProcess game(argv[2], saveDir);
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    cpu.setInstructionLimit(limit);
    process.output = [](const std::string &text) { std::printf("[program] %s\n", text.c_str()); };
    uint64_t frames = 0;
    if (files)
        process.fileOpened = [&frames](const std::string &path, bool found) {
            std::printf("[file] %s%s, frame %llu\n", path.c_str(), found ? "" : "  (not found)",
                        static_cast<unsigned long long>(frames));
        };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("[message box] %s: %s\n", caption.c_str(), text.c_str());
    };
    if (!shotsDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(shotsDir, ec);
    }
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        frames++;
        if (untilFrame && frames == untilFrame)
            cpu.requestStop();
        for (const Click &k : clicks)
            if (frames == k.frame || frames == k.frame + 1) {
                game.pointTo(k.x, k.y);
                process.mouseButton(0, frames == k.frame);
                std::printf("[click] %s at %d,%d, frame %llu\n", frames == k.frame ? "down" : "up", k.x, k.y,
                            static_cast<unsigned long long>(frames));
            }
        for (const KeyPress &k : keys)
            if (frames == k.frame || frames == k.frame + 1) {
                process.key(k.vk, k.scan, frames == k.frame);
                std::printf("[key] %s %s, frame %llu\n", k.name.c_str(), frames == k.frame ? "down" : "up",
                            static_cast<unsigned long long>(frames));
            }
        if (shotsDir.empty() || (frames - 1) % every != 0 || f.width <= 0 || f.height <= 0)
            return;
        char name[32];
        std::snprintf(name, sizeof name, "frame_%05llu.tga", static_cast<unsigned long long>(frames));
        saveFrame(f, std::filesystem::path(shotsDir) / name);
    };

    // The last stand-ins, to show where a failure was; with -log, every
    // stand-in called, repeats counted.
    std::deque<std::string> calls;
    std::string last;
    unsigned repeats = 0;
    cpu.nativeTrace = [&](x86::Cpu &c, const std::string &name) {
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
        std::printf("[call] %s", name.c_str());
        if (name.size() > 16 && name.compare(name.size() - 16, 16, "::QueryInterface") == 0)
            std::printf(" %s", x86::ComHost::guid(c, c.arg(1)).c_str());
        std::printf("\n");
        last = name;
        repeats = 1;
    };
    // -at: the registers and the stack's top each time the code gets to an
    // address that starts a block (a function's, a jump's target).
    if (!at.empty())
        cpu.transferTrace = [&](x86::Cpu &c, uint32_t) {
            if (std::find(at.begin(), at.end(), c.eip) == at.end())
                return;
            std::printf("[at] %s, frame %llu:", where(game, c.eip).c_str(), static_cast<unsigned long long>(frames));
            const char *names[] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
            for (int r = 0; r < 8; ++r)
                std::printf(" %s=%08x", names[r], c.reg[r]);
            std::printf("\n     stack:");
            for (uint32_t i = 0; i < 6; ++i)
                if (c.valid(c.reg[x86::Cpu::ESP] + 4 * i, 4))
                    std::printf(" %08x", c.read32(c.reg[x86::Cpu::ESP] + 4 * i));
            std::printf("\n");
        };
    auto report = [&](const char *stage, const Error &e) {
        std::printf("%s failed after %llu instructions: %s\nlast stand-ins called:", stage,
                    static_cast<unsigned long long>(cpu.executed()), e.message.c_str());
        for (const std::string &c : calls)
            std::printf(" %s", c.c_str());
        std::printf("\nwhere: %s\nframes shown: %llu\n", where(game, cpu.faultEip ? cpu.faultEip : cpu.eip).c_str(),
                    static_cast<unsigned long long>(frames));
        return 1;
    };

    if (Error e = game.load()) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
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
    if (Error e = game.attach())
        return report("binkw32.dll's start-up", e);
    uint32_t exitCode = 0;
    const Error e = game.run(exitCode);
    const bool reached = untilFrame && frames >= untilFrame;
    if (e && !reached)
        return report("The program", e);
    if (reached)
        std::printf("stopped at frame %llu", static_cast<unsigned long long>(frames));
    else
        std::printf("the program exited with %u, %llu frames", exitCode, static_cast<unsigned long long>(frames));
    std::printf(" after %llu instructions\n", static_cast<unsigned long long>(cpu.executed()));
    return 0;
}

const reluva::tool::Commands kCommands(
    "terraglyph",
    {
        {"run",
         "<game folder> [-log] [-files] [-limit instructions] [-calls count] [-save folder] [-shots folder] "
         "[-every frames] [-until frame] [-click frame@x,y]... [-key frame@key]... [-at address]...",
         "run Scooby.exe and binkw32.dll in the x86 interpreter, and say how far they get: what nothing stands "
         "in for, the stand-ins called, the frames shown, where a failure was",
         cmdRun},
    });

} // namespace
