// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's X-Wing command for running the retail program in the x86
// emulator without a window: how far it gets, and what it asks for that
// nothing stands in for (docs/engines/xwing/games/xwa/systems/hosting.md).

#include "audio/mixer.h"
#include "audio/wav.h"
#include "common/events.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/xwing/detection.h"
#include "engines/xwing/host/game_process.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace x86 = reluva::x86;
namespace key = reluva::key;
namespace xwing = reluva::xwing;

// A key pressed, or the mouse clicked, at a moment of the run (-keys).
struct Press {
    double at = 0; // seconds from the start
    uint32_t virtualKey = 0;
    uint32_t scanCode = 0;
    bool click = false; // the left button at (x, y) on the screen, not a key
    int x = 0;
    int y = 0;
    enum class Stage { kWaiting, kPointed, kDown, kDone } stage = Stage::kWaiting;
};

// "<seconds>:<key>,..." as presses; false if one can't be read.
bool parsePresses(const std::string &text, std::vector<Press> &out) {
    static const std::map<std::string, uint32_t> kNames = {
        {"esc", key::kEscape}, {"enter", key::kReturn}, {"space", key::kSpace}, {"tab", key::kTab},
        {"up", key::kUp},      {"down", key::kDown},    {"left", key::kLeft},   {"right", key::kRight}};
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find(',', at), text.size());
        const std::string item = text.substr(at, end - at);
        at = end + 1;
        const size_t colon = item.find(':');
        if (colon == std::string::npos)
            return false;
        const std::string name = item.substr(colon + 1);
        Press press;
        press.at = std::atof(item.c_str());
        if (name.rfind("click", 0) == 0) {
            press.click = true;
            if (std::sscanf(name.c_str() + 5, "%dx%d", &press.x, &press.y) != 2)
                return false;
        } else {
            const auto named = kNames.find(name);
            const uint32_t code = named != kNames.end() ? named->second : name.size() == 1 ? uint8_t(name[0]) : 0;
            if (!code || !x86::windowsKey(code, press.virtualKey, press.scanCode))
                return false;
        }
        out.push_back(press);
    }
    return true;
}

// Moves each press on: a click points first, so the game sees where.
void movePresses(std::vector<Press> &presses, x86::Win32Process &process, double now) {
    constexpr double kStep = 0.15; // seconds: a few of the game's frames
    using Stage = Press::Stage;
    for (Press &p : presses) {
        if (p.stage == Stage::kWaiting && now >= p.at) {
            if (p.click)
                process.mouseMoveTo(p.x, p.y);
            else
                process.key(p.virtualKey, p.scanCode, true);
            p.stage = p.click ? Stage::kPointed : Stage::kDown;
        } else if (p.stage == Stage::kPointed && now >= p.at + kStep) {
            process.mouseButton(0, true);
            p.stage = Stage::kDown;
        } else if (p.stage == Stage::kDown && now >= p.at + 2 * kStep) {
            if (p.click)
                process.mouseButton(0, false);
            else
                process.key(p.virtualKey, p.scanCode, false);
            p.stage = Stage::kDone;
        }
    }
}

void savePng(const std::filesystem::path &path, const x86::DirectX::Frame &frame) {
    reluva::image::Image img;
    img.w = frame.width;
    img.h = frame.height;
    img.rgba.reserve(frame.pixels.size() * 4);
    for (uint32_t p : frame.pixels)
        for (uint32_t v : {p >> 16, p >> 8, p, 255u})
            img.rgba.push_back(uint8_t(v));
    reluva::writeFile(path, reluva::image::encodePng(img));
}

// The game's program under the emulator for up to `seconds`, saying what it
// opens and shows.
int cmdHost(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool xwing host <install> [-seconds N] [-args \"...\"] [-cd N] [-files] [-pad] [-keys \"s:key,...\"] [-frames N folder] "
            "[-wav file] [-write folder]\n");
        return 2;
    }
    const std::filesystem::path install = argv[2];
    std::filesystem::path writable = std::filesystem::temp_directory_path() / "reluva-xwing-host";
    std::filesystem::path framesFolder;
    std::string args = "skipintro";
    std::string wav;
    std::vector<Press> presses;
    double seconds = 20;
    double framesEvery = 0;
    int cd = 1;
    bool listFiles = false;
    bool pad = false;
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-files") {
            listFiles = true;
        } else if (a == "-pad") {
            pad = true;
        } else if (i + 1 >= argc) {
            std::fprintf(stderr, "%s: not known, or without its value\n", a.c_str());
            return 2;
        } else if (a == "-seconds") {
            seconds = std::atof(argv[++i]);
        } else if (a == "-args") {
            args = argv[++i];
        } else if (a == "-cd") {
            cd = std::atoi(argv[++i]);
        } else if (a == "-wav") {
            wav = argv[++i];
        } else if (a == "-write") {
            writable = argv[++i];
        } else if (a == "-frames" && i + 2 < argc) {
            framesEvery = std::atof(argv[++i]);
            framesFolder = argv[++i];
        } else if (a == "-keys") {
            if (!parsePresses(argv[++i], presses)) {
                std::fprintf(stderr,
                             "-keys: \"<seconds>:<key>,...\", a key being a letter, a digit, esc, enter, space, "
                             "tab, up, down, left, right, or click<x>x<y> for the mouse's left button\n");
                return 2;
            }
        } else {
            std::fprintf(stderr, "%s: not known\n", a.c_str());
            return 2;
        }
    }
    if (xwing::detectGames(install).empty()) {
        std::fprintf(stderr, "%s: no X-Wing Alliance there\n", install.generic_string().c_str());
        return 1;
    }

    xwing::GameProcess game(install, xwing::findCds(install, {}), writable, args);
    if (!game.insertCd(cd))
        std::printf("CD %d wasn't found\n", cd);
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    process.output = [](const std::string &text) { std::printf("debug output: %s\n", text.c_str()); };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("message box: %s: %s\n", caption.c_str(), text.c_str());
    };
    if (Error err = game.load()) {
        std::printf("%s\n", err.message.c_str());
        return 1;
    }
    for (const std::string &m : process.missingImports())
        std::printf("not stood in for: %s\n", m.c_str());
    if (pad) { // a controller at rest: the game asks for a joystick to fly
        reluva::GamepadState state;
        state.name = "Test pad";
        const x86::Joysticks::Device device = x86::Joysticks::fromGamepad(state);
        game.joysticks().connect(0, &device);
    }

    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };
    std::mutex mutex; // the program's threads each run the callbacks below
    std::set<std::string> opened;
    process.fileOpened = [&](const std::string &path, bool found) {
        std::lock_guard<std::mutex> lock(mutex);
        opened.insert(path + (found ? "" : "  (not found)"));
    };
    // With -wav, what's heard, taken as the clock moves.
    constexpr int kWavRate = 22050;
    reluva::audio::Mixer mixer(kWavRate);
    reluva::audio::Sound recorded;
    recorded.rate = kWavRate;
    recorded.channels = 2;
    if (!wav.empty())
        mixer.playOutput(game.directSound().output(), reluva::audio::SoundType::kEffects);
    const auto tick = [&](x86::Cpu &c) {
        std::lock_guard<std::mutex> lock(mutex);
        const double now = elapsed();
        movePresses(presses, process, now);
        const size_t had = recorded.samples.size();
        if (const size_t due = size_t(now * kWavRate) * 2; !wav.empty() && due > had) {
            recorded.samples.resize(due);
            mixer.mix(recorded.samples.data() + had, int((due - had) / 2));
        }
        if (now > seconds) {
            c.requestStop();
            process.requestExit(); // for a thread waiting on a message
        }
    };
    process.onSlice = tick;
    // When every thread waits, the clock and the keys still move.
    process.idleTick = [&] {
        tick(cpu);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    };

    if (framesEvery > 0)
        std::filesystem::create_directories(framesFolder);
    uint64_t frames = 0;
    uint64_t framesSaid = 0;
    double said = 0;
    double nextSaved = 0;
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        ++frames;
        const double now = elapsed();
        if (framesEvery <= 0 || now < nextSaved || f.width <= 0)
            return;
        char name[32];
        std::snprintf(name, sizeof name, "%05.1f.png", now);
        savePng(framesFolder / name, f);
        std::printf("%s: %dx%d, %.1f frames a second\n", name, f.width, f.height,
                    double(frames - framesSaid) / std::max(0.001, now - said));
        framesSaid = frames;
        said = now;
        nextSaved = now + framesEvery;
    };

    uint32_t exitCode = 0;
    const Error err = game.run(exitCode);
    const double took = elapsed();
    if (listFiles)
        for (const std::string &f : opened)
            std::printf("opened: %s\n", f.c_str());
    else
        std::printf("%zu files opened (-files lists them)\n", opened.size());
    if (!wav.empty()) {
        int peak = 0;
        for (int16_t v : recorded.samples)
            peak = std::max(peak, std::abs(int(v)));
        std::printf("sound: %.1f s recorded, peak %d\n", double(recorded.samples.size()) / 2 / kWavRate, peak);
        if (!reluva::writeFile(wav, reluva::audio::encodePcmWav(recorded)))
            std::fprintf(stderr, "can't write %s\n", wav.c_str());
    }
    if (err) {
        std::printf("stopped: %s\n", err.message.c_str());
        static const char *const kRegisters[] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
        for (size_t i = 0; i < 8; ++i)
            std::printf("%s %08x%s", kRegisters[i], cpu.faultReg[i], i < 7 ? " " : "\n");
    } else {
        std::printf("the program ended, exit code %u\n", exitCode);
    }
    std::printf("%llu frames shown; %llu instructions in %.1f s (%.1f million a second)\n", (unsigned long long)frames,
                (unsigned long long)cpu.executed(), took, double(cpu.executed()) / std::max(0.001, took) / 1e6);
    return err ? 1 : 0;
}

const Commands kCommands(
    "xwing",
    {
        {"host",
         "<install> [-seconds N] [-args \"...\"] [-cd N] [-files] [-pad] [-keys \"s:key,...\"] [-frames N folder] "
         "[-wav file] [-write folder]",
         "run the retail program in the x86 emulator: how far it gets", cmdHost},
    });

} // namespace
