// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's James Bond 007: Nightfire command for the hosted game
// (docs/engines/nightfire/systems/hosting.md): its modules loaded and its
// engine started in the x86 emulator, as far as the host goes so far; and
// the gate's measurements (docs/engines/nightfire/PLAN.md, The gate).

#include "backends/graphics/sdl3/sdl_compute.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"
#include "engines/nightfire/host/game_host.h"
#include "engines/nightfire/host/gate.h"
#include "graphics/gpu_compute.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::nightfire::GameHost;
using reluva::nightfire::GateResult;
using reluva::nightfire::GateRun;
using reluva::nightfire::GateSnapshot;
using Caps = reluva::x86::DirectX::Direct3D8Caps;
using Threads = reluva::x86::DirectX::DrawThreads;

// FNV-1a, 64 bits, over the frames' pixels: the same run gives the same.
constexpr uint64_t kFnvBasis = 0xcbf29ce484222325ull;
constexpr uint64_t kFnvPrime = 0x100000001b3ull;

// The gate's scenes (docs/engines/nightfire/TESTING.md, How to run the
// gate): 300 frames each from where the reference machine's first run
// began, m1_austria01's from the first frame its player had joined and
// m4_infiltrate05's from its first frame not black; and the largest map,
// for its load.
constexpr uint32_t kGateFrames = 300;
constexpr std::pair<const char *, uint32_t> kGateScenes[] = {{"m1_austria01", 41}, {"m4_infiltrate05", 200}};
constexpr const char *kLargestMap = "m7_island03";
constexpr size_t kGateSlowest = 5; // the slowest frames each scene lists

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

// A message with the install's folder left out, as reports go to others.
std::string withoutInstall(std::string message, const std::filesystem::path &install) {
    const std::string folder = install.string();
    for (size_t at = 0; !folder.empty() && (at = message.find(folder, at)) != std::string::npos;)
        message.replace(at, folder.size(), "the install");
    return message;
}

// What a run is given besides GameHost's options.
struct Settings {
    GameHost::Options options;
    bool count = false;
    bool techniques = false;
    uint32_t from = 0;     // the frame the measurement starts at (-from); 0, the first drawn
    bool loadOnly = false; // ends at the first frame drawn
    size_t slowest = 0;    // the slowest frames listed (-slowest)
    std::filesystem::path shots;
};

// What a run printed and measured.
struct Ran {
    int status = 0;
    GateResult result;
    std::map<std::string, uint64_t> refused;
    std::map<std::string, uint64_t> techniques;
};

Ran run(Settings settings, bool printAll) {
    GameHost::Options &options = settings.options;
    Ran ran;
    if (!settings.shots.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(settings.shots, ec);
    }
    uint64_t checksum = kFnvBasis; // of every frame presented, its pixels in order
    uint32_t number = 0;
    uint32_t plain = 0; // frames of one colour: cleared, with nothing drawn
    // As frame `from` is presented: the instructions by module so far, and the time.
    std::vector<std::pair<std::string, uint64_t>> atFrom;
    std::chrono::steady_clock::time_point fromTime;
    uint64_t lastPresent = 0; // the wall clock's nanoseconds as the frame before was presented
    uint64_t shaded = 0;      // draws through a vertex shader, as of the frame before
    GameHost *running = nullptr;
    GateResult &result = ran.result;
    result.sound = options.sound;
    options.presented = [&](const reluva::x86::DirectX::Frame &frame) {
        ++number;
        if (settings.from && number == settings.from && running) {
            atFrom = running->instructionsByModule();
            fromTime = std::chrono::steady_clock::now();
        }
        bool one = true;
        for (uint32_t pixel : frame.pixels) {
            checksum = (checksum ^ (pixel & 0xffffffu)) * kFnvPrime;
            one = one && ((pixel ^ frame.pixels.front()) & 0xffffffu) == 0;
        }
        plain += one ? 1 : 0;
        if (!settings.shots.empty())
            saveFrame(settings.shots / frameName(number), frame);
        result.frameWidth = frame.width;
        result.frameHeight = frame.height;
        if (!options.measure || !running)
            return;
        const GateSnapshot now = running->snapshot();
        // The first frame the world is drawn in: the first with a draw
        // through a vertex shader, which the loading screen's draws don't
        // use (seen in m1_austria01's run: from its 41st frame, as the
        // player joins).
        const reluva::x86::DirectX::Measures *m = running->direct3D();
        if (!result.firstDrawn && m && m->vertexShaderDraws > shaded && running->mapCommand()) {
            result.firstDrawn = now;
            result.firstDrawnFrame = number;
            if (settings.loadOnly)
                running->endAfterThisFrame();
        }
        shaded = m ? m->vertexShaderDraws : 0;
        const uint32_t from = settings.from ? settings.from : result.firstDrawnFrame;
        if (from && number == from)
            result.from = now, result.fromFrame = number;
        else if (result.from) {
            result.frameMs.push_back(double(now.nanoseconds - lastPresent) / 1e6);
            result.frames.push_back(now);
            result.to = now;
        }
        lastPresent = now.nanoseconds;
    };
    GameHost host(options);
    running = &host;
    if (Error e = host.load()) {
        std::fprintf(stderr, "%s\n", withoutInstall(e.message, options.install).c_str());
        ran.status = 1;
        return ran;
    }
    const GameHost::Stop stop = host.start();
    result.mapCommand = host.mapCommand();
    result.drewOn = host.drawThreads();
    result.standInNames = host.standInNames();
    if (options.measure)
        result.clockRead = reluva::nightfire::clockRead();
    if (const reluva::x86::DirectX::Measures *m = host.direct3D()) {
        ran.refused = m->refused;
        ran.techniques = m->techniques;
    }
    if (!printAll) {
        std::printf(", stopped: %s: %s\n", stop.code.c_str(), withoutInstall(stop.detail, options.install).c_str());
        return ran;
    }
    std::printf("modules:\n");
    for (const auto &[name, base] : host.modules())
        std::printf("  0x%08x %s\n", base, name.c_str());
    const auto [heapBase, heapSize] = host.heap();
    std::printf("engine heap: 0x%08x, %u bytes\n", heapBase, heapSize);
    std::printf("main thread's stack: below 0x%08x\n", host.process().stackTop());
    std::printf("memory bank: %u bytes\n", std::min(options.membankMb, reluva::nightfire::Layout::kMembankMbMost)
                                               << 20);
    std::printf("stopped: %s: %s\n", stop.code.c_str(), withoutInstall(stop.detail, options.install).c_str());
    std::printf("datagrams sent, all lost: %zu\n", host.datagramsLost());
    std::printf("frames: %u presented, %llu of the engine's\n", host.framesPresented(),
                static_cast<unsigned long long>(host.engineFrames()));
    if (host.framesPresented()) {
        std::printf("frames' checksum: %016llx\n", static_cast<unsigned long long>(checksum));
        std::printf("frames of one colour: %u\n", plain);
    }
    const reluva::nightfire::TextureBlocks::Counts &blocks = host.textureBlocks();
    if (blocks.native || blocks.emulated) {
        std::printf("RenderD3D.dll's block fits: %llu native, %llu run", static_cast<unsigned long long>(blocks.native),
                    static_cast<unsigned long long>(blocks.emulated));
        if (options.textureBlocks == reluva::nightfire::TextureBlocks::Mode::kCompare)
            std::printf(", %llu compared (%llu with a thread's slice among them, their instructions not), %llu "
                        "differed%s%s",
                        static_cast<unsigned long long>(blocks.compared),
                        static_cast<unsigned long long>(blocks.uncounted),
                        static_cast<unsigned long long>(blocks.differed), blocks.difference.empty() ? "" : ": ",
                        blocks.difference.c_str());
        std::printf("\n");
        for (const auto &[what, calls] : blocks.differences)
            std::printf("  %s differed in %llu\n", what.c_str(), static_cast<unsigned long long>(calls));
    }
    const reluva::nightfire::VorbisFile::Counts &music = host.vorbisFile();
    if (options.nativeVorbis)
        std::printf("vorbisfile.dll natively: %llu streams opened, %llu refused, %llu frames decoded\n",
                    static_cast<unsigned long long>(music.opened), static_cast<unsigned long long>(music.refused),
                    static_cast<unsigned long long>(music.frames));
    if (settings.count) {
        std::printf("instructions by module:\n");
        for (const auto &[module, instructions] : host.instructionsByModule())
            std::printf("  %12llu %s\n", static_cast<unsigned long long>(instructions),
                        module.empty() ? "(no module)" : module.c_str());
    }
    std::printf("instructions: %llu\n", static_cast<unsigned long long>(host.instructions()));
    if (settings.from && number > settings.from && !options.measure) {
        // Wall time: this machine's alone, so not for a record.
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - fromTime).count();
        const uint32_t frames = number - settings.from;
        uint64_t all = 0;
        std::printf("from frame %u, %u frames:\n", settings.from, frames);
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
    return ran;
}

GateRun described(const Settings &settings) {
    const GameHost::Options &o = settings.options;
    return {o.map,
            o.display.width,
            o.display.height,
            o.caps,
            o.drawThreads,
            o.nativeBlocks,
            o.textureBlocks != reluva::nightfire::TextureBlocks::Mode::kEmulated,
            o.nativeVorbis,
            o.closesBehind,
            o.sound,
            o.presentLate};
}

void printMeasured(const Settings &settings, const Ran &ran) {
    std::printf("%s", reluva::nightfire::gateReport(described(settings), ran.result).c_str());
    std::printf("%s", reluva::nightfire::refusalsReport(ran.refused).c_str());
    if (settings.techniques)
        std::printf("%s", reluva::nightfire::techniquesReport(ran.techniques).c_str());
    std::printf("%s", reluva::nightfire::slowestReport(ran.result, settings.slowest).c_str());
}

// The gate's whole set, one run after another (TESTING.md, How to run the
// gate), and a summary of them at the end.
int runGate(const Settings &base) {
    struct Planned {
        Settings settings;
        std::string summary;
    };
    std::vector<Planned> plan;
    const auto scene = [&](const char *map, uint32_t from, uint32_t width, uint32_t height, Caps caps,
                           Threads threads) {
        Settings s = base;
        s.options.map = map;
        s.options.display.width = width;
        s.options.display.height = height;
        s.options.caps = caps;
        s.options.drawThreads = threads;
        s.options.sound = true;
        s.from = from;
        s.options.frames = from + kGateFrames;
        s.techniques = threads == Threads::kAuto && width == 640;
        s.slowest = kGateSlowest;
        plan.push_back({s, ""});
    };
    for (const Caps caps : {Caps::kAll, Caps::kNoPixelShaders, Caps::kOneTexture})
        for (const auto &[map, from] : kGateScenes)
            scene(map, from, 640, 480, caps, Threads::kAuto);
    for (const auto &[map, from] : kGateScenes)
        scene(map, from, 1024, 768, Caps::kAll, Threads::kAuto);
    for (const auto &[map, from] : kGateScenes)
        scene(map, from, 640, 480, Caps::kAll, Threads::kGpu);
    // Each map's load with native code for the blocks and the block fits
    // native, with the renderer's own block fits, and interpreted.
    using Fits = reluva::nightfire::TextureBlocks::Mode;
    const std::pair<bool, Fits> loads[] = {{true, Fits::kNative}, {true, Fits::kEmulated}, {false, Fits::kNative}};
    for (const char *map : {kGateScenes[0].first, kLargestMap})
        for (const auto &[native, fits] : loads) {
            Settings s = base;
            s.options.map = map;
            s.options.nativeBlocks = native;
            s.options.textureBlocks = fits;
            s.options.sound = true;
            s.loadOnly = true;
            s.options.frames = 1000; // ended at the first drawn
            plan.push_back({s, ""});
        }
    for (size_t i = 0; i < plan.size(); ++i) {
        Settings &s = plan[i].settings;
        std::printf("run %zu of %zu", i + 1, plan.size());
        std::fflush(stdout);
        const auto started = std::chrono::steady_clock::now();
        const Ran ran = run(s, false);
        if (ran.status)
            return ran.status;
        printMeasured(s, ran);
        std::printf("  (the run took %.0f seconds)\n\n",
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
        std::fflush(stdout);
        const GateResult &r = ran.result;
        char line[256];
        if (s.loadOnly) {
            const double seconds = r.mapCommand && r.firstDrawn
                                       ? double(r.firstDrawn->nanoseconds - r.mapCommand->nanoseconds) / 1e9
                                       : 0.0;
            std::snprintf(line, sizeof line,
                          "%-16s load, native code for the blocks %-3s, block fits %-8s %8.2f seconds",
                          s.options.map.c_str(), s.options.nativeBlocks ? "on" : "off",
                          s.options.textureBlocks == Fits::kEmulated ? "emulated" : "native", seconds);
        } else {
            const double seconds = r.from && r.to ? double(r.to->nanoseconds - r.from->nanoseconds) / 1e9 : 0.0;
            const double fps = seconds > 0 ? double(r.frameMs.size()) / seconds : 0.0;
            const uint64_t underruns = r.from && r.to ? r.to->underruns - r.from->underruns : 0;
            std::snprintf(line, sizeof line, "%-16s %4ux%-4u %-16s %-4s %6.1f fps, worst %6.1f ms, %llu underruns",
                          s.options.map.c_str(), s.options.display.width, s.options.display.height,
                          reluva::nightfire::capsName(s.options.caps),
                          reluva::nightfire::drawThreadsName(s.options.drawThreads), fps,
                          reluva::nightfire::percentile(r.frameMs, 1), static_cast<unsigned long long>(underruns));
        }
        plan[i].summary = line;
    }
    std::printf("the gate, in short:\n");
    for (const Planned &p : plan)
        std::printf("  %s\n", p.summary.c_str());
    return 0;
}

int cmdHost(int argc, char **argv) {
    // -draw gpu's device, of its own, without a window.
    reluva::gfx::setComputeFactory(reluva::makeSdlCompute);
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool nightfire host <install> [-cdkey key] [-map name] [-frames N] [-from N] "
            "[-shots dir] [-save dir] [-args \"...\"] [-heap MB] [-membank MB] [-clock instructionsPerMs] "
            "[-limit instructions] [-count] [-log] [-measure] [-mode WxH] [-caps all|no-pixel-shaders|one-texture] "
            "[-draw one|auto|gpu] [-present-now] [-interpret] [-texture-blocks native|emulated|compare] "
            "[-vorbis native|emulated] [-closes behind|inline] [-sound] [-techniques] [-slowest N] [-load] [-gate]\n");
        return 2;
    }
    Settings settings;
    GameHost::Options &options = settings.options;
    options.install = argv[2];
    options.saveFolder = std::filesystem::temp_directory_path() / "reluva_nightfire_save";
    bool gate = false;
    bool presentNow = false;
    std::optional<bool> nativeVorbis;
    std::optional<bool> closesBehind;
    std::optional<reluva::nightfire::TextureBlocks::Mode> textureBlocks;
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
            settings.from = uint32_t(std::strtoul(argv[++a], nullptr, 10));
        else if (arg == "-shots" && more)
            settings.shots = argv[++a];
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
            settings.count = true;
        else if (arg == "-log")
            options.log = [](const std::string &line) {
                std::printf("  %s%s", line.c_str(), !line.empty() && line.back() == '\n' ? "" : "\n");
            };
        else if (arg == "-measure")
            options.measure = true;
        else if (arg == "-slowest" && more)
            options.measure = true, settings.slowest = std::strtoul(argv[++a], nullptr, 10);
        else if (arg == "-techniques")
            options.measure = settings.techniques = true;
        else if (arg == "-load")
            options.measure = settings.loadOnly = true;
        else if (arg == "-sound")
            options.sound = true;
        else if (arg == "-interpret")
            options.nativeBlocks = false;
        else if (arg == "-vorbis" && more) {
            const std::string mode = argv[++a];
            if (mode != "native" && mode != "emulated") {
                std::fprintf(stderr, "-vorbis takes native or emulated\n");
                return 2;
            }
            nativeVorbis = mode == "native";
        } else if (arg == "-closes" && more) {
            const std::string mode = argv[++a];
            if (mode != "behind" && mode != "inline") {
                std::fprintf(stderr, "-closes takes behind or inline\n");
                return 2;
            }
            closesBehind = mode == "behind";
        } else if (arg == "-texture-blocks" && more) {
            const std::string mode = argv[++a];
            using Mode = reluva::nightfire::TextureBlocks::Mode;
            if (mode == "native")
                textureBlocks = Mode::kNative;
            else if (mode == "emulated")
                textureBlocks = Mode::kEmulated;
            else if (mode == "compare")
                textureBlocks = Mode::kCompare;
            else {
                std::fprintf(stderr, "-texture-blocks takes native, emulated or compare\n");
                return 2;
            }
        } else if (arg == "-gate")
            gate = true;
        else if (arg == "-present-now")
            presentNow = true;
        else if (arg == "-mode" && more) {
            const auto mode = reluva::nightfire::parseMode(argv[++a]);
            if (!mode) {
                std::fprintf(stderr, "-mode takes <width>x<height>, such as 1024x768\n");
                return 2;
            }
            options.display.width = mode->first;
            options.display.height = mode->second;
        } else if (arg == "-caps" && more) {
            const auto caps = reluva::nightfire::parseCaps(argv[++a]);
            if (!caps) {
                std::fprintf(stderr, "-caps takes all, no-pixel-shaders or one-texture\n");
                return 2;
            }
            options.caps = *caps;
        } else if (arg == "-draw" && more) {
            const auto threads = reluva::nightfire::parseDrawThreads(argv[++a]);
            if (!threads) {
                std::fprintf(stderr, "-draw takes one, auto or gpu\n");
                return 2;
            }
            options.drawThreads = *threads;
        } else {
            std::fprintf(stderr, "unknown option %s\n", arg.c_str());
            return 2;
        }
    }
    if (options.sound && options.instructionsPerMs) {
        std::fprintf(stderr, "-sound is taken at real time, so not with -clock\n");
        return 2;
    }
    // On the wall clock frames are shown a Present late, as a player
    // would have them, the game working out the next while the draw
    // threads draw; on the instruction clock each Present shows its own,
    // the checksums' frames.
    options.presentLate = !options.instructionsPerMs && !presentNow;
    // The music decoded natively on the wall clock, where it's the time
    // that counts; the game's own decoding on the instruction clock,
    // whose checksums and records are of its samples.
    options.nativeVorbis = nativeVorbis.value_or(!options.instructionsPerMs);
    // Closes behind where they're slow, on Windows, and where only the
    // time counts: the wall clock.
#if defined(_WIN32)
    options.closesBehind = closesBehind.value_or(!options.instructionsPerMs);
#else
    options.closesBehind = closesBehind.value_or(false);
#endif
    // The renderer's own block fits on Windows, where its build ran them
    // faster made native than the fits natively (TESTING.md, round 4 on
    // the reference machine); the native fits elsewhere.
#if defined(_WIN32)
    options.textureBlocks = textureBlocks.value_or(reluva::nightfire::TextureBlocks::Mode::kEmulated);
#else
    options.textureBlocks = textureBlocks.value_or(reluva::nightfire::TextureBlocks::Mode::kNative);
#endif
    if (gate) {
        options.measure = true;
        return runGate(settings);
    }
    const Ran ran = run(settings, true);
    if (ran.status || !options.measure)
        return ran.status;
    printMeasured(settings, ran);
    return 0;
}

const Commands kCommands(
    "nightfire",
    {
        {"host",
         "<install> [-cdkey key] [-map name] [-frames N] [-from N] [-shots dir] [-save dir] [-args \"...\"] [-heap MB] "
         "[-membank MB] [-clock N] [-limit N] [-count] [-log] [-measure] [-mode WxH] [-caps profile] [-draw threads] "
         "[-present-now] [-interpret] [-texture-blocks mode] [-vorbis mode] [-closes mode] [-sound] [-techniques] [-slowest N] [-load] [-gate]",
         "load the game's modules in the x86 emulator and start its engine with the CD key -cdkey (never "
         "printed; tests use an obviously made-up one), with -map a map, "
         "running -frames frames (saved to -shots as TGA; -from: what those from the Nth on took): the modules and "
         "their bases, where it stopped and why, the frames presented and their checksum, and with -count the "
         "instructions run in each module. -measure adds the gate's measurements (the load, frame times, where a "
         "frame's wall clock went, the draws only the processor draws, Direct3D's refusals); -mode, -caps and -draw "
         "set the display, Direct3D 8's capabilities and its draw threads; on the wall clock each Present shows the "
         "frame before, the drawing going on while the game works out the next, unless -present-now; -interpret turns native code for the x86 "
         "blocks off; -texture-blocks native, emulated or compare: RenderD3D.dll's block fits natively (the default but "
         "on Windows), run (Windows' default), or run and checked against the native fits; -vorbis native or emulated: the music decoded by Reluva (the "
         "default on the wall clock) or by the game's vorbisfile.dll (on the instruction clock); -closes behind or "
         "inline: files written closed on a thread of their own (the default on Windows' wall clock) or on the "
         "game's; -sound mixes the sound at real time and counts underruns; -techniques lists how the draws were "
         "made; -slowest lists the N slowest frames and where they went; -load ends at the first frame drawn; -gate runs the gate's whole set "
         "(docs/engines/nightfire/TESTING.md). The install's folder isn't printed",
         cmdHost},
    });

} // namespace
