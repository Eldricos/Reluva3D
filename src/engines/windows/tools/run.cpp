// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool windows run: a game's program played without a window, for
// a developer working on its record (docs/engines/windows/README.md#tools).

#include "common/events.h"
#include "devtools/tool.h"
#include "engines/windows/host.h"
#include "engines/windows/records.h"
#include "emulation/x86/cpu_profile.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

// What `-parts` takes, by the names windows-needs gives the parts.
const std::map<std::string, uint32_t> kPartNames = {
    {"useHostThreads()", windows::kHostThreads},
    {"useEraGdi()", windows::kEraGdi},
    {"provideXpCalls()", windows::kXpCalls},
    {"addMsvcr70()", windows::kMsvcr70},
    {"addMsvcr71()", windows::kMsvcr71},
    {"addMsvcr80()", windows::kMsvcr80},
    {"loadMsvcp60()", windows::kMsvcp60},
    {"loadMsvcp71()", windows::kMsvcp71},
    {"Machine::directX8", windows::kDirectX8},
    {"Machine::a3d", windows::kA3d},
    {"Machine::directMusicMixer", windows::kDirectMusic},
    {"Machine::directShowMixer", windows::kDirectShow},
    {"DirectX::offerPalettized()", windows::kPalettized},
    {"useUnicodeWindows()", windows::kUnicodeWindows},
    {"raiseFaults()", windows::kRaiseFaults},
    {"LocalSockets", windows::kLocalNetwork},
    {"useFineCounter()", windows::kFineCounter},
    {"Machine::voodooOpenGl", windows::kVoodooOpenGl},
};

const std::map<std::string, uint32_t> kKeyNames = {
    {"Return", key::kReturn}, {"Space", key::kSpace}, {"Escape", key::kEscape}, {"Tab", key::kTab},
    {"Up", key::kUp},         {"Down", key::kDown},   {"Left", key::kLeft},     {"Right", key::kRight},
};

/** An input given at a time of the run, in ms. */
struct Timed {
    int ms = 0;
    std::vector<Event> events;
};

bool parseTimes(const std::string &list, bool clicks, std::vector<Timed> &out) {
    std::stringstream all(list);
    std::string item;
    while (std::getline(all, item, ',')) {
        std::vector<std::string> parts;
        std::stringstream one(item);
        for (std::string p; std::getline(one, p, ':');)
            parts.push_back(p);
        if (parts.size() < 2)
            return false;
        Timed t;
        t.ms = int(std::atof(parts[0].c_str()) * 1000);
        Event down;
        if (clicks) {
            if (parts.size() < 3)
                return false;
            down.type = EventType::kMouseDown;
            down.button = parts.size() > 3 && parts[3] == "r" ? MouseButton::kRight : MouseButton::kLeft;
            down.mouseX = std::atoi(parts[1].c_str());
            down.mouseY = std::atoi(parts[2].c_str());
            Event move = down;
            move.type = EventType::kMouseMove;
            t.events.push_back(move);
        } else {
            down.type = EventType::kKeyDown;
            if (const auto k = kKeyNames.find(parts[1]); k != kKeyNames.end())
                down.key = k->second;
            else if (parts[1].size() == 1)
                down.key = uint32_t(parts[1][0] >= 'A' && parts[1][0] <= 'Z' ? parts[1][0] - 'A' + 'a' : parts[1][0]);
            else
                return false;
        }
        // Held a tenth of a second, as a program that polls the buttons
        // and keys misses one let go of at once.
        Timed release;
        release.ms = t.ms + 100;
        release.events.push_back(down);
        release.events.back().type = clicks ? EventType::kMouseUp : EventType::kKeyUp;
        t.events.push_back(down);
        out.push_back(std::move(t));
        out.push_back(std::move(release));
    }
    return true;
}

bool writePpm(const std::string &path, const x86::HostedProgram::Frame &f) {
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << f.width << ' ' << f.height << "\n255\n";
    for (uint32_t v : f.pixels) {
        const char rgb[3] = {char(v >> 16), char(v >> 8), char(v)};
        out.write(rgb, 3);
    }
    return bool(out);
}

int cmdRun(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool windows run <game folder> [seconds] [picture.ppm] [-program X.EXE] "
            "[-parts name,...] [-windows id] [-cpu id] [-writes folder] [-disc image] [-memory MB] [-natives n] [-own-functions] [-trace file] [-every seconds] "
            "[-keys seconds:name,...] [-clicks seconds:x:y[:r],...] [-set key=value,...]\n");
        return 2;
    }
    const std::filesystem::path game = argv[2];
    double seconds = 10;
    std::string picture;
    std::string program;
    std::string parts;
    std::string version;
    std::string cpu;
    std::filesystem::path writes;
    std::filesystem::path disc;
    double every = 0;
    uint32_t memoryMb = 0;
    uint32_t natives = 0;
    bool ownFunctions = false; // the program's own, none replaced
    std::filesystem::path traceFile;
    std::vector<Timed> inputs;
    std::map<std::string, std::string> settings; // the player's: the Graphics page's are taken
    int positional = 0;
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        const bool more = i + 1 < argc;
        if (a == "-program" && more)
            program = argv[++i];
        else if (a == "-parts" && more)
            parts = argv[++i];
        else if (a == "-windows" && more)
            version = argv[++i];
        else if (a == "-cpu" && more)
            cpu = argv[++i];
        else if (a == "-writes" && more)
            writes = argv[++i];
        else if (a == "-disc" && more)
            disc = argv[++i];
        else if (a == "-memory" && more)
            memoryMb = uint32_t(std::atoi(argv[++i]));
        else if (a == "-trace" && more)
            traceFile = argv[++i];
        else if (a == "-natives" && more)
            natives = uint32_t(std::atoi(argv[++i]));
        else if (a == "-own-functions")
            ownFunctions = true;
        else if (a == "-every" && more)
            every = std::atof(argv[++i]);
        else if (a == "-set" && more) {
            std::stringstream pairs(argv[++i]);
            for (std::string pair; std::getline(pairs, pair, ',');) {
                const size_t eq = pair.find('=');
                settings[pair.substr(0, eq)] = eq == std::string::npos ? "" : pair.substr(eq + 1);
            }
        } else if ((a == "-keys" || a == "-clicks") && more) {
            if (!parseTimes(argv[++i], a == "-clicks", inputs)) {
                std::fprintf(stderr, "%s: can't read %s\n", a.c_str(), argv[i]);
                return 2;
            }
        } else if (positional == 0 && a[0] != '-') {
            seconds = std::atof(a.c_str());
            ++positional;
        } else if (positional == 1 && a[0] != '-') {
            picture = a;
            ++positional;
        } else {
            std::fprintf(stderr, "unknown argument %s\n", a.c_str());
            return 2;
        }
    }
    // The record found there, unless the program is given: then the parts
    // given alone, for a game without one.
    windows::HostSetup setup;
    if (program.empty()) {
        const auto found = detectFromTable("windows", windows::detectionTable(), game);
        if (found.empty()) {
            std::fprintf(stderr, "%s: no game the windows engine knows (give -program)\n", game.string().c_str());
            return 1;
        }
        setup = windows::setupFor(*windows::findRecord(found[0].gameId, game), game, writes);
        std::printf("%s\n", found[0].description.c_str());
    } else {
        setup.game = game;
        setup.saves = writes;
        setup.program = program;
    }
    std::stringstream names(parts);
    for (std::string n; std::getline(names, n, ',');) {
        const auto p = kPartNames.find(n);
        if (p == kPartNames.end()) {
            std::fprintf(stderr, "-parts: no part %s\n", n.c_str());
            return 2;
        }
        setup.parts |= p->second;
    }
    if (ownFunctions)
        setup.replacedFunctions.clear();
    setup.disc = disc;
    setup.textures = windows::textureDetail(settings);
    setup.voodoo = windows::voodooBoard(setup.parts, settings);
    setup.voodooPipeline = windows::miniGlByPipeline(settings);
    if (!version.empty())
        setup.windowsVersion = version;
    if (!cpu.empty()) {
        if (!x86::findCpuProfile(cpu)) {
            std::fprintf(stderr, "-cpu: no processor %s\n", cpu.c_str());
            return 2;
        }
        setup.cpu = cpu;
    }
    if (memoryMb)
        setup.memoryMb = memoryMb;
    if (natives)
        setup.natives = natives;
    setup.traceFile = traceFile;

    x86::HostedProgram runner(windows::runnerOptions());
    runner.options().closeWait = std::chrono::milliseconds(0);
    runner.start([&] { return windows::runHosted(runner, setup); });
    const auto start = std::chrono::steady_clock::now();
    size_t next = 0;
    std::stable_sort(inputs.begin(), inputs.end(), [](const Timed &a, const Timed &b) { return a.ms < b.ms; });
    x86::HostedProgram::Frame last;
    int saved = 0;
    double nextSave = every;
    bool ended = false;
    std::string error;
    bool done = false;
    bool finished = false;
    while (!done) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        const double at = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        for (; next < inputs.size() && inputs[next].ms <= at * 1000; ++next)
            for (const Event &e : inputs[next].events)
                runner.input(e);
        x86::HostedProgram::Frame f;
        if (runner.frame(f))
            last = std::move(f);
        if (const std::string out = runner.takeOutput(); !out.empty())
            std::fputs(out.c_str(), stdout);
        if (every > 0 && at >= nextSave && !picture.empty() && last.width) {
            const std::filesystem::path p = picture;
            writePpm((p.parent_path() / (p.stem().string() + "-" + std::to_string(saved++) + ".ppm")).string(), last);
            nextSave += every;
        }
        finished = runner.finished(ended, error);
        done = finished || at >= seconds;
    }
    std::printf("%llu frames shown", static_cast<unsigned long long>(runner.framesShown()));
    if (last.width)
        std::printf(", the last %dx%d", last.width, last.height);
    std::printf("\n");
    if (finished)
        std::printf(ended ? "the program ended\n" : "stopped: %s\n", error.c_str());
    if (!picture.empty() && last.width)
        writePpm(picture, last);
    return error.empty() ? 0 : 1;
}

const Commands kCommands(
    "windows",
    {
        {"run",
         "<game folder> [seconds] [picture.ppm] [-program X.EXE] [-parts name,...] [-windows id] [-cpu id] [-memory MB] [-natives n] [-own-functions] [-trace file] "
         "[-writes folder] [-disc image] [-every seconds] [-keys seconds:name,...] [-clicks seconds:x:y[:r],...]",
         "play a game's program without a window: its record's, or one given with the parts "
         "given",
         cmdRun},
    });

} // namespace
