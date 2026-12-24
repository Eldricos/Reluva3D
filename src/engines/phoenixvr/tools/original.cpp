// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's phoenixvr command for running the player's own game.exe in the x86
// emulator, with no window: to see what the original does where the code alone
// doesn't settle it (docs/engines/phoenixvr/games/shmummy/research/running.md).

#include "devtools/tool.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/win32.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cctype>
#include <numbers>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace x86 = reluva::x86;
using reluva::Error;

// One step of a run's moves file, done when the game has shown `frame` frames.
struct Move {
    uint64_t frame = 0;
    std::string verb;
    std::vector<std::string> words;
};

bool readMoves(const std::string &file, std::vector<Move> &out) {
    std::ifstream in(file);
    if (!in)
        return false;
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        Move m;
        if (!(words >> m.frame >> m.verb) || m.verb[0] == '#')
            continue;
        for (std::string w; words >> w;)
            m.words.push_back(w);
        out.push_back(m);
    }
    return true;
}

bool writePng(const x86::DirectX::Frame &frame, const std::string &file) {
    reluva::image::Image picture{frame.width, frame.height, {}};
    picture.rgba.resize(size_t(frame.width) * size_t(frame.height) * 4);
    for (size_t i = 0; i < frame.pixels.size() && i * 4 < picture.rgba.size(); ++i) {
        const uint32_t p = frame.pixels[i];
        picture.rgba[i * 4] = uint8_t(p >> 16);
        picture.rgba[i * 4 + 1] = uint8_t(p >> 8);
        picture.rgba[i * 4 + 2] = uint8_t(p);
        picture.rgba[i * 4 + 3] = 255;
    }
    const std::vector<uint8_t> png = reluva::image::encodePng(picture);
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    return bool(out);
}

// The virtual keys a moves file names: a letter or digit, or one of these.
uint32_t virtualKey(const std::string &name) {
    static const std::map<std::string, uint32_t> kNames = {
        {"esc", 0x1b},   {"enter", 0x0d}, {"space", 0x20}, {"left", 0x25}, {"up", 0x26},
        {"right", 0x27}, {"down", 0x28},  {"pgup", 0x21},  {"pgdn", 0x22}, {"pad4", 0x64}};
    if (auto it = kNames.find(name); it != kNames.end())
        return it->second;
    if (name.size() == 1 && std::isalnum(uint8_t(name[0])))
        return uint32_t(std::toupper(uint8_t(name[0])));
    return 0;
}

int cmdOriginal(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr original <game folder> <writes folder> [moves file] "
                             "[-frames N] [-mhz N] [-files] [-calls] [-at hex,...]\n");
        return 2;
    }
    const std::filesystem::path game = argv[2];
    const std::filesystem::path writes = argv[3];
    std::vector<Move> moves;
    uint64_t lastFrame = 600;
    uint64_t perMillisecond = 100000; // -mhz: the instructions a millisecond of the game's clock takes
    bool listFiles = false;
    bool listCalls = false;
    std::vector<uint32_t> watched; // -at: addresses said when run
    std::string word;
    for (int i = 4; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-frames" && i + 1 < argc)
            lastFrame = std::strtoull(argv[++i], nullptr, 10);
        else if (a == "-mhz" && i + 1 < argc)
            perMillisecond = std::max<uint64_t>(1, std::strtoull(argv[++i], nullptr, 10)) * 1000;
        else if (a == "-files")
            listFiles = true;
        else if (a == "-calls")
            listCalls = true;
        else if (a == "-at" && i + 1 < argc)
            for (std::istringstream list(argv[++i]); std::getline(list, word, ',');)
                watched.push_back(uint32_t(std::strtoul(word.c_str(), nullptr, 16)));
        else if (!readMoves(a, moves)) {
            std::fprintf(stderr, "can't read %s\n", a.c_str());
            return 1;
        }
    }
    std::vector<uint8_t> exeBytes;
    {
        std::ifstream in(game / "game.exe", std::ios::binary);
        if (!in) {
            std::fprintf(stderr, "no game.exe in %s\n", game.generic_string().c_str());
            return 1;
        }
        exeBytes.assign(std::istreambuf_iterator<char>(in), {});
    }
    std::filesystem::create_directories(writes);

    x86::Cpu cpu(256u << 20);
    cpu.readableFirstPage = true;
    x86::Win32Process process(cpu, "game.exe", true);
    process.useHostThreads();
    process.screenWidth = 640;
    process.screenHeight = 480;
    process.screenBits = 16;
    // The game as installed at C:\Mummy, its CD in D: as sh.ini names it.
    process.addDrive({'C', game.parent_path(), writes / "c", 3, "C"});
    // Windows' temporary folder, where the game writes its boxes' pictures to load them (0x436654).
    std::filesystem::create_directories(writes / "c" / "WINDOWS" / "TEMP");
    // The CD is looked for by its label (0x40a4c0, 0x47dbb4); sh.ini's folder on it is the game's.
    const std::filesystem::path cd = writes / "cd";
    std::filesystem::create_directories(cd);
    std::error_code ignored;
    std::filesystem::create_directory_symlink(std::filesystem::absolute(game), cd / "The Mystery of the Mummy",
                                              ignored);
    process.addDrive({'D', cd, {}, 5, "TMOTM_CD"});
    process.setProgram("game.exe", "C:\\" + game.filename().string() + "\\");
    process.output = [](const std::string &text) { std::printf("debug output: %s", text.c_str()); };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("message box: %s: %s\n", caption.c_str(), text.c_str());
    };
    if (listFiles)
        process.fileOpened = [](const std::string &path, bool found) {
            std::printf("%s %s\n", found ? "opened" : "missing", path.c_str());
        };
    if (listCalls)
        cpu.nativeTrace = [](x86::Cpu &c, const std::string &name) {
            std::printf("%s (%08x, %08x, %08x) from %08x\n", name.c_str(), c.arg(0), c.arg(1), c.arg(2),
                        c.read32(c.reg[x86::Cpu::ESP]));
        };
    // A clock of the instructions run, so that a run is the same each time: a 100 MHz machine's unless
    // -mhz says, a faster one giving a frame less of the game's time (its gauges, its timers).
    process.milliseconds = [&cpu, &process, perMillisecond] {
        return uint32_t(cpu.executed() / perMillisecond + process.slept());
    };

    x86::addMsvcrt(process);
    x86::DirectX directX(process);
    // Checked with these alone; what it would choose among them all isn't known.
    directX.formats = x86::DirectX::Formats::kPlain;
    directX.modes = {{640, 480, 16}};
    x86::DirectSound sound(process);
    // A picture of the screen (a save's, 0x40b910) is of the display, the game's last frame,
    // each 5-6-5 channel widened as Windows' copy widens it: its top bits repeated after it
    // (docs/engines/phoenixvr/games/shmummy/systems/saves.md). The stand-in's frame has it
    // scaled, so it's taken back to 5-6-5 first.
    process.desktopPixels = [&directX](std::vector<uint32_t> &pixels, int &width, int &height) {
        const x86::DirectX::Frame &shown = directX.frame();
        pixels = shown.pixels;
        const auto widen = [](uint32_t c, int bits) {
            const uint32_t top = (1u << bits) - 1;
            const uint32_t v = (c * top + 127) / 255;
            return (v << (8 - bits) | v >> (2 * bits - 8)) & 0xff;
        };
        for (uint32_t &p : pixels)
            p = widen(p >> 16 & 0xff, 5) << 16 | widen(p >> 8 & 0xff, 6) << 8 | widen(p & 0xff, 5);
        width = shown.width;
        height = shown.height;
        return width > 0;
    };

    uint64_t shown = 0;
    size_t next = 0;
    if (!watched.empty())
        cpu.transferTrace = [&](x86::Cpu &c, uint32_t) {
            if (std::find(watched.begin(), watched.end(), c.eip) != watched.end())
                std::printf("frame %llu: at %08x, from %08x (%08x, %08x, %08x, %08x) ecx %08x\n",
                            static_cast<unsigned long long>(shown), c.eip, c.read32(c.reg[x86::Cpu::ESP]),
                            c.read32(c.reg[x86::Cpu::ESP] + 4), c.read32(c.reg[x86::Cpu::ESP] + 8),
                            c.read32(c.reg[x86::Cpu::ESP] + 12), c.read32(c.reg[x86::Cpu::ESP] + 16),
                            c.reg[x86::Cpu::ECX]);
        };
    // Where the game has its pointer: the engine's (0x48c048) place, -1 to 1 each way
    // (+0x94a4, +0x94a8), in pixels as it gives them to the panels (0x43e150).
    const auto pointer = [&cpu] {
        const uint32_t engine = cpu.read32(0x48c048);
        const auto real = [&cpu](uint32_t at) { return std::bit_cast<float>(cpu.read32(at)); };
        const int half[2] = {int32_t(cpu.read32(engine + 0x38)) >> 1, int32_t(cpu.read32(engine + 0x3c)) >> 1};
        return std::array<int, 2>{int(std::lround((real(engine + 0x94a4) + 1.0f) * float(half[0]))),
                                  int(std::lround((real(engine + 0x94a8) + 1.0f) * float(half[1])))};
    };
    // A move put among those still to come (from `from` on), by its frame.
    const auto later = [&](size_t from, Move m) {
        const auto at = std::find_if(moves.begin() + std::ptrdiff_t(std::min(from, moves.size())), moves.end(),
                                     [&](const Move &other) { return other.frame > m.frame; });
        moves.insert(at, std::move(m));
    };
    // The pointer taken to a place: the game moves it by each mouse message's
    // change from the one before, the cursor put back at the screen's middle
    // each time (0x43f862), 1.6 times across and 1.2 times down as seen
    // here; the change shows a frame or two on. A click there is pressed once
    // it's there, and let go a few frames on: the panels' buttons click on a
    // release after a press seen over them (0x404240).
    std::optional<std::array<int, 2>> target;
    std::array<int, 3> nudge{}; // dx, dy, frames left
    int watching = 0;
    bool clickThere = false;
    int steered = 0;
    const auto steer = [&] {
        if (!target || ++steered % 3 != 1)
            return;
        const auto at = pointer();
        const int dx = (*target)[0] - at[0];
        const int dy = (*target)[1] - at[1];
        if (std::abs(dx) <= 1 && std::abs(dy) <= 1) {
            target.reset();
            if (clickThere) {
                process.mouseButton(0, true);
                later(next, Move{shown + 3, "release", {}});
            }
            return;
        }
        const auto toward = [](int d, double scale) {
            const int step = int(std::lround(double(d) / scale));
            return step ? step : d > 0 ? 1 : -1;
        };
        process.mouseMoveTo(320 + toward(dx, 1.6), 240 + toward(dy, 1.2));
    };
    directX.presented = [&](const x86::DirectX::Frame &frame) {
        ++shown;
        for (; next < moves.size() && moves[next].frame <= shown; ++next) {
            const Move m = moves[next]; // a copy: a click adds its release to the list
            const auto num = [&](size_t i) { return i < m.words.size() ? std::atoi(m.words[i].c_str()) : 0; };
            std::printf("frame %llu: %s", static_cast<unsigned long long>(shown), m.verb.c_str());
            for (const std::string &w : m.words)
                std::printf(" %s", w.c_str());
            std::printf("\n");
            if (m.verb == "move" || m.verb == "click") {
                target = {num(0), num(1)};
                clickThere = m.verb == "click";
                steered = 0;
            } else if (m.verb == "press" || m.verb == "release") {
                process.mouseButton(0, m.verb == "press");
            } else if (m.verb == "key" || m.verb == "keydown" || m.verb == "keyup") {
                const uint32_t vk = m.words.empty() ? 0 : virtualKey(m.words[0]);
                process.key(vk, 0, m.verb != "keyup");
                // A key let go a few frames on: the game reads its keys' state each frame (0x43ecb0).
                if (m.verb == "key")
                    later(next + 1, Move{shown + 3, "keyup", m.words});
            } else if (m.verb == "shot" && !m.words.empty()) {
                if (!writePng(frame, m.words[0]))
                    std::printf("  ! couldn't write %s\n", m.words[0].c_str());
            } else if (m.verb == "where") {
                const auto at = pointer();
                // Its own place too, -1 to 1 each way (+0x94a4, +0x94a8): the pixel alone hides where in it.
                const uint32_t engine = cpu.read32(0x48c048);
                std::printf("  the pointer at (%d, %d) (%.6f, %.6f), the cursor at (%d, %d)\n", at[0], at[1],
                            double(std::bit_cast<float>(cpu.read32(engine + 0x94a4))),
                            double(std::bit_cast<float>(cpu.read32(engine + 0x94a8))), process.cursorX,
                            process.cursorY);
            } else if (m.verb == "peek") {
                for (const std::string &w : m.words) {
                    const uint32_t at = uint32_t(std::strtoul(w.c_str(), nullptr, 16));
                    std::printf("  %08x: %08x\n", at, cpu.read32(at));
                }
            } else if (m.verb == "face" && m.words.size() == 2) {
                // The view's yaw and pitch, the engine's +0x48 and +0x4c (0x438d1f), given in degrees.
                const uint32_t engine = cpu.read32(0x48c048);
                for (size_t n = 0; n < 2; n++) {
                    const float radians = std::strtof(m.words[n].c_str(), nullptr) * float(std::numbers::pi) / 180;
                    cpu.write32(engine + 0x48 + uint32_t(n) * 4, std::bit_cast<uint32_t>(radians));
                }
            } else if (m.verb == "nudge" && m.words.size() == 3) {
                // The same move of the mouse from the screen's middle, each of n frames.
                target.reset();
                nudge = {num(0), num(1), num(2)};
            } else if (m.verb == "watch") {
                watching = num(0);
            } else if (m.verb == "end") {
                process.requestExit();
            }
        }
        steer();
        if (nudge[2] > 0) {
            --nudge[2];
            process.mouseMoveTo(320 + nudge[0], 240 + nudge[1]);
        }
        if (watching > 0) {
            --watching;
            // The view (+0x48, +0x4c), the pointer (+0x94a4, +0x94a8) and mode 2's speeds (+0x54, +0x58).
            const uint32_t engine = cpu.read32(0x48c048);
            const auto real = [&cpu, engine](uint32_t at) { return std::bit_cast<float>(cpu.read32(engine + at)); };
            std::printf("frame %llu: view %.6f %.6f pointer %.6f %.6f speeds %.6f %.6f mode %u\n",
                        static_cast<unsigned long long>(shown), real(0x48), real(0x4c), real(0x94a4), real(0x94a8),
                        real(0x54), real(0x58), cpu.read32(engine + 0x94c8));
        }
        if (shown >= lastFrame)
            process.requestExit();
    };

    const x86::Win32Process::Module *exe = nullptr;
    if (Error err = process.load("game.exe", exeBytes, exe)) {
        std::printf("%s\n", err.message.c_str());
        return 1;
    }
    for (const std::string &m : process.missingImports())
        std::printf("not stood in for: %s\n", m.c_str());
    uint32_t exitCode = 0;
    const Error result = process.run(*exe, exitCode);
    std::printf("%llu frames shown, %llu instructions; ", static_cast<unsigned long long>(shown),
                static_cast<unsigned long long>(cpu.executed()));
    if (result)
        std::printf("stopped: %s\n", result.message.c_str());
    else
        std::printf("exited with %u\n", exitCode);
    return 0;
}

const reluva::tool::Commands kCommands(
    "phoenixvr",
    {
        {"original", "<game folder> <writes folder> [moves file] [-frames N] [-mhz N] [-files] [-calls] [-at hex,...]",
         "run the game's own game.exe in the x86 emulator, writes going to the second folder, doing the moves "
         "file's lines (<frame> move <x> <y> | click <x> <y> | press | release | key <key> | shot <file.png> | peek <hex>... | face <yaw> <pitch> | nudge <dx> <dy> <n> | watch <n> | "
         "end) as each frame is shown",
         cmdOriginal},
    });

} // namespace
