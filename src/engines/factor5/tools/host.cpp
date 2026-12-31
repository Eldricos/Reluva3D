// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Factor 5 command for running Rogue Squadron 3D's retail
// program in the x86 emulator without a window: how far it gets, and what
// it asks for that nothing stands in for
// (docs/engines/factor5/games/rogue/systems/hosting.md).

#include "audio/mixer.h"
#include "audio/wav.h"
#include "common/events.h"
#include "common/stream.h"
#include "devtools/scene_check.h"
#include "devtools/tool.h"
#include "engines/factor5/detection.h"
#include "engines/factor5/host/game_process.h"
#include "engines/factor5/host/widescreen.h"
#include "engines/factor5/tools/inputs.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace x86 = reluva::x86;
namespace factor5 = reluva::factor5;

// Plays the inputs to the program as their moments come.
void play(factor5::GameProcess &game, factor5::InputScript &script, double now) {
    x86::Win32Process &p = game.process();
    for (const reluva::Event &ev : script.due(now)) {
        const bool down = ev.type == reluva::EventType::kKeyDown || ev.type == reluva::EventType::kMouseDown;
        uint32_t virtualKey = 0;
        uint32_t scanCode = 0;
        if (ev.type == reluva::EventType::kMouseMove)
            p.mouseMoveTo(p.cursorX + int(ev.moveX), p.cursorY + int(ev.moveY));
        else if (ev.button == reluva::MouseButton::kLeft)
            p.mouseButton(0, down);
        else if (x86::windowsKey(ev.key, virtualKey, scanCode))
            p.key(virtualKey, scanCode, down);
    }
    game.setController(script.pad());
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

struct Options {
    std::filesystem::path install;
    std::filesystem::path writable = std::filesystem::temp_directory_path() / "reluva-rogue-host";
    std::filesystem::path framesFolder;
    SceneCheck::Options gpu;
    std::string cd;
    std::string args;
    std::string wide;
    std::string wav;
    std::vector<factor5::TimedInput> inputs;
    double seconds = 20;
    double framesEvery = 0;
    bool listFiles = false;
    bool log = false;
    bool forces = false;
};

bool parseOptions(int argc, char **argv, Options &out) {
    if (argc < 3) {
        std::fprintf(stderr,
                     "usage: reluva-tool factor5 host <install> [-seconds N] [-args \"...\"] [-cd folder] [-files] "
                     "[-log] [-forces] [-keys \"s:key,...\"] [-frames N folder] [-wav file] [-write folder] "
                     "[-wide 16:9] [-gpu folder | -gpuplay folder] [-scale N] [-samples N]\n");
        return false;
    }
    out.install = argv[2];
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-files") {
            out.listFiles = true;
        } else if (a == "-log") {
            out.log = true;
        } else if (a == "-forces") {
            out.forces = true;
        } else if (i + 1 >= argc) {
            std::fprintf(stderr, "%s: not known, or without its value\n", a.c_str());
            return false;
        } else if (a == "-seconds") {
            out.seconds = std::atof(argv[++i]);
        } else if (a == "-args") {
            out.args = argv[++i];
        } else if (a == "-gpu" || a == "-gpuplay") {
            out.gpu.folder = argv[++i];
            out.gpu.play = a == "-gpuplay";
        } else if (a == "-scale") {
            out.gpu.scale = std::clamp(std::atoi(argv[++i]), 1, 4);
        } else if (a == "-samples") {
            out.gpu.samples = std::clamp(std::atoi(argv[++i]), 1, 4);
        } else if (a == "-wide") {
            out.wide = argv[++i];
        } else if (a == "-cd") {
            out.cd = argv[++i];
        } else if (a == "-wav") {
            out.wav = argv[++i];
        } else if (a == "-write") {
            out.writable = argv[++i];
        } else if (a == "-frames" && i + 2 < argc) {
            out.framesEvery = std::atof(argv[++i]);
            out.framesFolder = argv[++i];
        } else if (a == "-keys") {
            if (!factor5::parseInputs(argv[++i], out.inputs)) {
                std::fputs(factor5::kInputsHelp, stderr);
                return false;
            }
        } else {
            std::fprintf(stderr, "%s: not known\n", a.c_str());
            return false;
        }
    }
    return true;
}

// The game's program under the emulator for up to `seconds`, saying what it
// opens and shows.
int cmdHost(int argc, char **argv) {
    Options options;
    if (!parseOptions(argc, argv, options))
        return 2;
    if (factor5::detectGames(options.install).empty()) {
        std::fprintf(stderr, "%s: no Rogue Squadron 3D there\n", options.install.generic_string().c_str());
        return 1;
    }

    const auto cdData = factor5::findCdData(options.install, {{"cdpath", options.cd}});
    factor5::GameProcess game(options.install, cdData, options.writable, options.args, options.forces);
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
    if (!options.wide.empty() && !game.flyWide(factor5::wideWidth(options.wide)))
        std::printf("-wide: not 16:9, 16:10 or 21:9, or not the release that can be widened\n");
    if (options.log && !game.followLog([](const std::string &line) { std::printf("log: %s", line.c_str()); }))
        std::printf("-log: not the release whose log is known\n");
    factor5::InputScript script(options.inputs);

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
    const bool record = !options.wav.empty();
    reluva::audio::Mixer mixer(kWavRate);
    reluva::audio::Sound recorded;
    recorded.rate = kWavRate;
    recorded.channels = 2;
    if (record)
        mixer.playOutput(game.directSound().output(), reluva::audio::SoundType::kEffects);
    bool timeUp = false;
    // With -forces, what the controller would be given, each time it changes.
    reluva::GamepadForce force;
    const auto tick = [&](x86::Cpu &c) {
        std::lock_guard<std::mutex> lock(mutex);
        const double now = elapsed();
        play(game, script, now);
        if (const reluva::GamepadForce given = options.forces ? game.force(false) : force; given != force) {
            force = given;
            std::printf("%.2f s: force: push %.2f, spring %.2f, vibration %.2f at %u ms%s\n", now,
                        double(force.constant), double(force.spring), double(force.vibration), force.vibrationPeriodMs,
                        force.vibrationSquare ? ", square" : "");
        }
        const size_t had = recorded.samples.size();
        if (const size_t due = size_t(now * kWavRate) * 2; record && due > had) {
            recorded.samples.resize(due);
            mixer.mix(recorded.samples.data() + had, int((due - had) / 2));
        }
        if (now > options.seconds) {
            timeUp = true;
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

    if (options.framesEvery > 0)
        std::filesystem::create_directories(options.framesFolder);
    // With -gpu, the scenes drawn on the graphics card and in software, compared.
    SceneCheck gpuCheck;
    if (!options.gpu.folder.empty())
        if (Error err = gpuCheck.open(options.gpu, game.directX())) {
            std::fprintf(stderr, "-gpu: %s\n", err.message.c_str());
            return 1;
        }
    uint64_t frames = 0;
    uint64_t framesSaid = 0;
    double said = 0;
    double nextSaved = 0;
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        ++frames;
        gpuCheck.shown(f);
        const double now = elapsed();
        if (options.framesEvery <= 0 || now < nextSaved || f.width <= 0)
            return;
        char name[32];
        std::snprintf(name, sizeof name, "%05.1f.png", now);
        savePng(options.framesFolder / name, f);
        std::printf("%s: %dx%d, %.1f frames a second\n", name, f.width, f.height,
                    double(frames - framesSaid) / std::max(0.001, now - said));
        framesSaid = frames;
        said = now;
        nextSaved = now + options.framesEvery;
    };

    uint32_t exitCode = 0;
    const Error err = game.run(exitCode);
    const double took = elapsed();
    if (options.listFiles)
        for (const std::string &f : opened)
            std::printf("opened: %s\n", f.c_str());
    else
        std::printf("%zu files opened (-files lists them)\n", opened.size());
    if (record) {
        int peak = 0;
        for (int16_t v : recorded.samples)
            peak = std::max(peak, std::abs(int(v)));
        std::printf("sound: %.1f s recorded, peak %d\n", double(recorded.samples.size()) / 2 / kWavRate, peak);
        if (!reluva::writeFile(options.wav, reluva::audio::encodePcmWav(recorded)))
            std::fprintf(stderr, "can't write %s\n", options.wav.c_str());
    }
    if (!options.gpu.folder.empty())
        std::printf("%s\n", gpuCheck.summary().c_str());
    if (err) {
        std::printf("stopped: %s\n", err.message.c_str());
        static const char *const kRegisters[] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
        for (size_t i = 0; i < 8; ++i)
            std::printf("%s %08x%s", kRegisters[i], cpu.faultReg[i], i < 7 ? " " : "\n");
    } else {
        std::printf(timeUp ? "stopped as its time was up\n" : "the program ended, exit code %u\n", exitCode);
    }
    std::printf("%llu frames shown; %llu instructions in %.1f s (%.1f million a second)\n", (unsigned long long)frames,
                (unsigned long long)cpu.executed(), took, double(cpu.executed()) / std::max(0.001, took) / 1e6);
    return err ? 1 : 0;
}

const Commands kCommands(
    "factor5",
    {
        {"host",
         "<install> [-seconds N] [-args \"...\"] [-cd folder] [-files] [-log] [-forces] [-keys \"s:key,...\"] "
         "[-frames N folder] [-wav file] [-write folder] [-wide 16:9] [-gpu folder | -gpuplay folder] [-scale N] [-samples N]",
         "run Rogue Squadron 3D's program in the x86 emulator: how far it gets", cmdHost},
    });

} // namespace
