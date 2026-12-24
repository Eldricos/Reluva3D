// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Sparkal command for running Streets.exe in the x86
// emulator: how far it gets, and what it asks for that nothing stands in
// for (docs/engines/sparkal/games/streets/systems/hosting.md).

#include "audio/mixer.h"
#include "audio/wav.h"
#include "backends/graphics/sdl3/sdl_compute.h"
#include "backends/networking/sockets/socket_net.h"
#include "common/types.h"
#include "common/events.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/sparkal/host/game_process.h"
#include "graphics/glide/timed_renderer.h"
#include "graphics/gpu_compute.h"
#include "image/image.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using reluva::sparkal::GameProcess;
namespace key = reluva::key;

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

// A Glide frame, as the monitor showed it, as a PNG.
bool writeFrame(const Surface &f, const std::filesystem::path &file) {
    image::Image picture;
    picture.w = f.w;
    picture.h = f.h;
    picture.rgba.resize(size_t(f.w) * size_t(f.h) * 4);
    for (int y = 0; y < f.h; ++y)
        std::memcpy(picture.rgba.data() + size_t(y) * size_t(f.w) * 4, f.pixels.data() + size_t(y) * size_t(f.pitch),
                    size_t(f.w) * 4);
    for (size_t i = 3; i < picture.rgba.size(); i += 4)
        picture.rgba[i] = 255;
    return writeFile(file, image::encodePng(picture));
}

// Something done at a moment of the run (-input): a key pressed, the
// mouse moved to or clicked at a place on the frame shown, or the window
// closed.
struct Action {
    double at = 0; // seconds from the start
    enum class Kind { kKey, kMove, kClick, kClose } kind = Kind::kKey;
    uint32_t virtualKey = 0;
    uint32_t scanCode = 0;
    int x = 0;
    int y = 0;
    double held = 0.1; // seconds a key or button is held
    bool started = false;
    bool done = false;
};

// "<seconds>:<key>[:<held>]", "<seconds>:move:<x>:<y>",
// "<seconds>:click:<x>:<y>" and "<seconds>:close", comma-separated; false if one can't be read.
bool parseInput(const std::string &text, std::vector<Action> &out) {
    static const std::map<std::string, uint32_t> kKeys = {
        {"esc", key::kEscape}, {"enter", key::kReturn}, {"space", key::kSpace}, {"tab", key::kTab},
        {"up", key::kUp},      {"down", key::kDown},    {"left", key::kLeft},   {"right", key::kRight},
        {"minus", '-'},        {"equals", '='},         {"shift", key::kLShift}};
    size_t from = 0;
    while (from < text.size()) {
        size_t end = text.find(',', from);
        if (end == std::string::npos)
            end = text.size();
        const std::string item = text.substr(from, end - from);
        from = end + 1;
        Action a;
        char what[16] = {};
        if (std::sscanf(item.c_str(), "%lf:%15[a-z0-9]", &a.at, what) != 2)
            return false;
        const std::string name = what;
        if (name == "close") {
            a.kind = Action::Kind::kClose;
        } else if (name == "move" || name == "click") {
            a.kind = name == "move" ? Action::Kind::kMove : Action::Kind::kClick;
            double at = 0;
            if (std::sscanf(item.c_str(), "%lf:%*[a-z]:%d:%d", &at, &a.x, &a.y) != 3)
                return false;
        } else {
            double at = 0;
            double held = 0;
            if (std::sscanf(item.c_str(), "%lf:%*[a-z0-9]:%lf", &at, &held) == 2 && held > 0)
                a.held = held;
            uint32_t code = 0;
            if (const auto k = kKeys.find(name); k != kKeys.end())
                code = k->second;
            else if (name.size() == 1)
                code = uint32_t(std::tolower(uint8_t(name[0])));
            else if (name[0] == 'f' && std::atoi(name.c_str() + 1) >= 1 && std::atoi(name.c_str() + 1) <= 12)
                code = key::kF1 + uint32_t(std::atoi(name.c_str() + 1) - 1);
            if (!code || !x86::windowsKey(code, a.virtualKey, a.scanCode))
                return false;
        }
        out.push_back(a);
    }
    return true;
}

// -glidetimes: what Glide's functions and the renderer have taken, at a
// buffer swap.
struct GlideTimes {
    std::chrono::steady_clock::time_point at;
    std::map<std::string, uint64_t> calls; // nanoseconds in each function
    std::map<std::string, uint64_t> counts;
    glide::RendererTimes renderer;
    gfx::ComputeTimes gpu;
    glide::GpuBatchStats batches;
};

// Between two swaps, `frames` apart: a frame's time, how much of it was in
// Glide's functions and in which, and the renderer's part. Each swap is taken
// inside grBufferSwap, so a frame's swap is part in one span and part in the
// next; over many frames that evens out.
void printGlideTimes(const GlideTimes &from, const GlideTimes &to, uint64_t frames) {
    const double n = double(frames);
    auto ms = [n](uint64_t ns) { return double(ns) / 1e6 / n; };
    const double total = std::chrono::duration<double, std::milli>(to.at - from.at).count() / n;
    std::vector<std::pair<uint64_t, std::string>> byTime;
    uint64_t inGlide = 0;
    for (const auto &[name, ns] : to.calls) {
        const auto before = from.calls.find(name);
        const uint64_t spent = ns - (before != from.calls.end() ? before->second : 0);
        inGlide += spent;
        byTime.emplace_back(spent, name);
    }
    std::sort(byTime.rbegin(), byTime.rend());
    std::printf("[glide times] %llu frames, %.1f ms a frame: %.1f in Glide's functions, %.1f in the rest "
                "(the program and the other stand-ins)\n",
                static_cast<unsigned long long>(frames), total, ms(inGlide), total - ms(inGlide));
    for (const auto &[spent, name] : byTime) {
        if (ms(spent) < 0.05)
            break;
        const auto c = to.counts.find(name);
        const auto b = from.counts.find(name);
        const uint64_t calls = (c != to.counts.end() ? c->second : 0) - (b != from.counts.end() ? b->second : 0);
        std::printf("[glide times]   %s %.2f ms, %.1f calls\n", name.c_str(), ms(spent), double(calls) / n);
    }
    const glide::RendererTimes &r = to.renderer;
    const glide::RendererTimes &f = from.renderer;
    std::printf("[glide times]   the renderer: drawing %.2f ms; syncs %.2f ms (%.1f); the frame shown %.2f ms (%.1f); "
                "pixels written %.2f ms; textures %.2f ms; swaps %.2f ms\n",
                ms(r.drawing - f.drawing), ms(r.sync - f.sync), double(r.syncs - f.syncs) / n,
                ms(r.syncBuffer - f.syncBuffer), double(r.syncBuffers - f.syncBuffers) / n,
                ms(r.hostWrote - f.hostWrote), ms(r.textures - f.textures), ms(r.swapped - f.swapped));
    const gfx::ComputeTimes &g = to.gpu;
    const gfx::ComputeTimes &h = from.gpu;
    if (g.readBacks == h.readBacks)
        return;
    const uint64_t readBacks = g.readBacks - h.readBacks;
    const uint64_t empties = g.emptyWaits - h.emptyWaits;
    std::printf("[glide times]   the GPU: %.1f read-backs (%.0f KB each), waiting for the work before %.2f ms, "
                "the copy %.2f ms, copying out %.2f ms; %.1f dispatches; %.1f uploads (%.0f KB); %.1f batches sent, "
                "waiting %.2f ms; a wait for nothing %.3f ms\n",
                double(readBacks) / n, double(g.bytesRead - h.bytesRead) / 1024.0 / double(readBacks),
                ms(g.work - h.work), ms(g.copy - h.copy), ms(g.mapped - h.mapped),
                double(g.dispatches - h.dispatches) / n, double(g.uploads - h.uploads) / n,
                double(g.bytesUploaded - h.bytesUploaded) / 1024.0 / n, double(g.flushes - h.flushes) / n,
                ms(g.flushWait - h.flushWait),
                empties ? double(g.emptyWait - h.emptyWait) / 1e6 / double(empties) : 0.0);
    // A batch runs as long as its busiest tile, whose threads take its
    // primitives one after another.
    const glide::GpuBatchStats &a = to.batches;
    const glide::GpuBatchStats &z = from.batches;
    const uint64_t batches = a.batches - z.batches;
    if (!batches)
        return;
    const uint64_t tiles = a.tiles - z.tiles;
    std::printf("[glide times]   the batches: %.1f a frame, each %.0f primitives over %.0f tiles, %.1f a tile, "
                "the busiest tile %.1f; the busiest of any %llu\n",
                double(batches) / n, double(a.prims - z.prims) / double(batches), double(tiles) / double(batches),
                tiles ? double(a.entries - z.entries) / double(tiles) : 0.0,
                double(a.longest - z.longest) / double(batches), static_cast<unsigned long long>(a.most));
}

// Loads the program and runs it for up to the seconds given, saying what it
// opened, what nothing stands in for, the frames it showed, and where it
// stopped.
int cmdHost(int argc, char **argv) {
    // GPU work, if asked for (-glidegpu): a device of its own, without a window.
    gfx::setComputeFactory(makeSdlCompute);
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool sparkal host <game folder> [-seconds N] [-args \"...\"] [-files] "
            "[-calls] [-trace count] [-shots folder] [-every frames] [-save folder] [-input \"s:what,...\"] [-after frames] [-choose name]... [-wav file] [-glide [-glidegpu | -glidegpucompare file] [-glidebatches file] [-glidetimes] | -opengl] [-net] [-join host[:port]] [-hold seconds]...\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    double seconds = 30;
    std::string args;
    bool files = false;
    bool glide = false;
    bool glideGpu = false;
    std::filesystem::path glideCompareFile; // each Glide frame on the GPU against the software one, as CSV
    bool glideTimes = false;                // where a Glide frame's time goes
    std::filesystem::path glideBatches;     // the GPU's work recorded, for glidebench -replay
    bool openGl = false;
    bool network = false;
    std::string join;
    bool calls = false;
    size_t traceCount = 0;
    std::filesystem::path shots;
    uint64_t every = 30;
    std::filesystem::path save = std::filesystem::temp_directory_path() / "reluva-sparkal-host";
    std::vector<Action> actions;
    uint64_t inputFrom = 0;
    std::vector<std::string> choices; // answers to the file dialogs, in turn
    std::filesystem::path wav;
    std::vector<double> holds; // when to hold the game, as the launcher's pause does
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-input" && a + 1 < argc) {
            if (!parseInput(argv[++a], actions)) {
                std::fprintf(
                    stderr,
                    "-input: \"<seconds>:<what>,...\", what being a letter, a digit, esc, enter, "
                    "space, tab, minus, equals, shift, an arrow or f1 to f12 (then :<seconds held>), move:<x>:<y> or "
                    "click:<x>:<y>\n");
                return 2;
            }
        } else if (arg == "-wav" && a + 1 < argc) {
            wav = argv[++a];
        } else if (arg == "-choose" && a + 1 < argc) {
            choices.push_back(argv[++a]);
        } else if (arg == "-after" && a + 1 < argc) {
            inputFrom = std::strtoull(argv[++a], nullptr, 0);
        } else if (arg == "-seconds" && a + 1 < argc)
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
        else if (arg == "-hold" && a + 1 < argc)
            holds.push_back(std::atof(argv[++a]));
        else if (arg == "-net")
            network = true;
        else if (arg == "-join" && a + 1 < argc)
            join = argv[++a], network = true;
        else if (arg == "-glide")
            glide = true;
        else if (arg == "-glidegpu") // ... its pixels drawn on the GPU
            glide = glideGpu = true;
        else if (arg == "-glidegpucompare" && a + 1 < argc) // ... and in software beside it, compared
            glide = glideGpu = true, glideCompareFile = argv[++a];
        else if (arg == "-glidetimes")
            glide = glideTimes = true;
        else if (arg == "-glidebatches" && a + 1 < argc)
            glide = glideGpu = true, glideBatches = argv[++a];
        else if (arg == "-opengl")
            openGl = true;
    }
    GameProcess game(dir, save, args,
                     glide    ? sparkal::Renderer::kGlide
                     : openGl ? sparkal::Renderer::kOpenGl
                              : sparkal::Renderer::kSoftware);
    // -glidegpucompare: per buffer swap, the GPU frame against the software
    // reference's.
    std::string compareCsv = "swap,mean,differing,over24,max\n";
    double compareSum = 0;
    uint64_t compared = 0;
    if (glideGpu) {
        std::function<void(const glide::FrameComparison &)> onComparison;
        if (!glideCompareFile.empty())
            onComparison = [&](const glide::FrameComparison &f) {
                char row[160];
                std::snprintf(row, sizeof row, "%llu,%.4f,%llu,%llu,%d\n", (unsigned long long)f.swap, f.meanDifference,
                              (unsigned long long)f.pixelsDiffering, (unsigned long long)f.pixelsOver24,
                              f.maxDifference);
                compareCsv += row;
                compareSum += f.meanDifference;
                ++compared;
            };
        std::string error;
        if (!game.drawGlideOnGpu(error, onComparison, glideBatches))
            std::printf("[glide] drawn in software: %s\n", error.c_str());
    }
    if (glide)
        std::printf("[glide] drawn by %s\n", game.glideDrawnBy().c_str());
    // -glidetimes: each Glide function's time, and the renderer's within
    // them, from the first buffer swap to the last.
    glide::RendererTimes rendererTimes;
    GlideTimes firstSwap;
    GlideTimes lastSwap;
    if (glideTimes && game.glide()) {
        game.glide()->timeCalls(true);
        glide::Pipeline &p = game.glide()->core().pipeline();
        // Before the game starts, so the renderer inside has drawn nothing yet.
        std::unique_ptr<glide::Renderer> drawing = p.setRenderer(glide::makeSoftwareRenderer());
        p.setRenderer(glide::makeTimedRenderer(std::move(drawing), rendererTimes));
        if (gfx::Compute *gpu = game.glideGpu())
            gpu->timeWork(true);
    }
    if (network) {
        // Network play over this machine's network: sessions looked for on
        // the local networks, on this machine and at -join's address.
        x86::DirectPlay::Network &n = game.directPlay().network;
        game.directPlay().log = [](const std::string &line) { std::printf("[network] %s\n", line.c_str()); };
        n.open = [](uint16_t port) {
            std::string error;
            auto socket = net::openSystemUdp(port, error);
            if (!socket)
                std::printf("[network] %s\n", error.c_str());
            return socket;
        };
        n.search.push_back(net::Address::broadcast(x86::kDirectPlayPort));
        for (uint32_t ip : net::systemBroadcastAddresses())
            n.search.push_back({ip, x86::kDirectPlayPort});
        n.search.push_back({0x7f000001, x86::kDirectPlayPort});
        if (!join.empty()) {
            const auto [host, port] = net::splitHostPort(join, x86::kDirectPlayPort);
            uint32_t ip = 0;
            if (net::resolveSystemHost(host, ip))
                n.search.push_back({ip, port});
            else
                std::printf("[network] can't find %s\n", host.c_str());
        }
    }
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    // A line at a time: a long run is often stopped, and what it said so far
    // is wanted. Windows' C library has no line buffering (it takes _IOLBF as
    // full) and ends the program on a size of 0, so unbuffered there.
#ifdef _WIN32
    std::setvbuf(stdout, nullptr, _IONBF, 0);
#else
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
#endif
    process.output = [](const std::string &text) { std::printf("[program] %s", text.c_str()); };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("[message box] %s: %s\n", caption.c_str(), text.c_str());
    };
    if (files)
        process.fileOpened = [](const std::string &path, bool found) {
            std::printf("[file] %s%s\n", path.c_str(), found ? "" : "  (not found)");
        };
    // A file dialog said, and answered with the next -choose (a name in
    // its folder, or "cancel"); cancelled once there are none left.
    size_t chosen = 0;
    process.fileDialog = [&](const x86::Win32Process::FileDialog &d) -> std::optional<std::string> {
        std::printf("[file dialog] %s \"%s\" in %s:", d.save ? "save" : "open", d.title.c_str(), d.folder.c_str());
        for (const std::string &f : d.files)
            std::printf(" %s", f.c_str());
        std::printf("\n");
        if (chosen >= choices.size() || choices[chosen] == "cancel") {
            ++chosen;
            return std::nullopt;
        }
        return choices[chosen++];
    };
    // The help asked for (F1), said; Windows' viewer would show it while
    // the game went on.
    process.help = [&process](const x86::Win32Process::HelpRequest &r) {
        std::error_code ec;
        const std::filesystem::path file = process.hostPath(r.file, false);
        std::printf("[help] %s, command %u%s\n", r.file.c_str(), r.command,
                    !file.empty() && std::filesystem::is_regular_file(file, ec) ? "" : "  (not found)");
    };
    std::atomic<uint64_t> frames{0};
    if (!shots.empty())
        std::filesystem::create_directories(shots);
    // The game's pointer as it changes: its picture, and whether it's shown.
    const Cursor *pointerSeen = nullptr;
    std::optional<bool> pointerShown;
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        const Cursor *pointer = process.cursorPicture();
        if (pointer != pointerSeen || game.pointerShown() != pointerShown) {
            pointerSeen = pointer;
            pointerShown = game.pointerShown();
            if (pointer)
                std::printf("[pointer] the game's, %dx%d, hotspot %d,%d, %s\n", pointer->w, pointer->h, pointer->hotX,
                            pointer->hotY, *pointerShown ? "shown" : "hidden");
            else
                std::printf("[pointer] Windows', %s\n", *pointerShown ? "shown" : "hidden");
        }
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
    // With -glide, the frames the board shows, apart from DirectDraw's.
    std::atomic<uint64_t> glideFrames{0};
    Surface glideFrame;
    if (glide::Glide2Dll *g = game.glide()) {
        g->core().log = [](const std::string &line) { std::printf("[glide] %s\n", line.c_str()); };
        g->core().onSwap = [&, g] {
            const uint64_t n = ++glideFrames;
            if (n == 1)
                std::printf("[glide frame] the first, after %llu instructions\n",
                            static_cast<unsigned long long>(cpu.executed()));
            if (glideTimes) {
                GlideTimes &t = n == 1 ? firstSwap : lastSwap;
                t = {std::chrono::steady_clock::now(),
                     g->callTimes(),
                     g->calls(),
                     rendererTimes,
                     game.glideGpu() ? game.glideGpu()->times() : gfx::ComputeTimes{},
                     game.glideBatches()};
            }
            g->core().pipeline().present(glideFrame);
            if (shots.empty() || (n - 1) % every != 0 || glideFrame.w <= 0)
                return;
            char name[32];
            std::snprintf(name, sizeof name, "glide_%05llu.png", static_cast<unsigned long long>(n));
            writeFrame(glideFrame, shots / name);
        };
    }
    // With -opengl, the frames SwapBuffers shows.
    std::atomic<uint64_t> openGlFrames{0};
    Surface openGlFrame;
    if (gl::OpenGLDll *g = game.openGl()) {
        g->log = [](const std::string &line) { std::printf("[opengl] %s\n", line.c_str()); };
        g->onSwap = [&](const gl::Framebuffer &buffers) {
            const uint64_t n = ++openGlFrames;
            if (n == 1)
                std::printf("[opengl frame] the first, %dx%d, after %llu instructions\n", buffers.width(),
                            buffers.height(), static_cast<unsigned long long>(cpu.executed()));
            if (shots.empty() || (n - 1) % every != 0)
                return;
            buffers.present(openGlFrame);
            char name[32];
            std::snprintf(name, sizeof name, "opengl_%05llu.png", static_cast<unsigned long long>(n));
            writeFrame(openGlFrame, shots / name);
        };
    }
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
    // The input at its times, from the start or from the frame -after
    // names.
    std::mutex actionsMutex; // the game's threads each look for messages
    std::optional<std::chrono::steady_clock::time_point> begun;
    auto act = [&] {
        std::lock_guard<std::mutex> lock(actionsMutex);
        if (!begun && frames >= inputFrom)
            begun = std::chrono::steady_clock::now();
        if (!begun)
            return;
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - *begun).count();
        const x86::DirectX::Frame &shown = game.directX().frame();
        for (Action &a : actions) {
            if (!a.started && now >= a.at) {
                a.started = true;
                if (a.kind == Action::Kind::kClose) {
                    // As Reluva's player does when its window is closed.
                    process.postMessage(process.mainWindow(), 0x10, 0, 0); // WM_CLOSE
                    a.done = true;
                    std::printf("[input] %.1f s, frame %zu: window closed\n", now, size_t(frames));
                    continue;
                }
                if (a.kind == Action::Kind::kKey)
                    process.key(a.virtualKey, a.scanCode, true);
                else
                    process.mouseMoveTo(shown.x + a.x, shown.y + a.y);
                if (a.kind == Action::Kind::kClick)
                    process.mouseButton(0, true);
                a.done = a.kind == Action::Kind::kMove;
                if (a.done)
                    std::printf("[input] %.1f s, frame %zu: moved to %d, %d\n", now, size_t(frames), a.x, a.y);
            } else if (a.started && !a.done && now >= a.at + a.held) {
                a.done = true;
                if (a.kind == Action::Kind::kKey)
                    process.key(a.virtualKey, a.scanCode, false);
                else
                    process.mouseButton(0, false);
                std::printf("[input] %.1f s, frame %zu: %s\n", now, size_t(frames),
                            a.kind == Action::Kind::kKey ? "key" : "click");
            }
        }
    };
    // The host's own slice work (the network answered) goes on.
    if (!actions.empty()) {
        process.onSlice = [&, earlier = process.onSlice](x86::Cpu &c) {
            if (earlier)
                earlier(c);
            act();
        };
    }
    // While the program waits for messages: the input, and the network.
    process.idle = [&] {
        if (!actions.empty())
            act();
        game.directPlay().update();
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
    // With -wav, what DirectSound plays, mixed as the engine mixes it,
    // taken as this machine's clock moves.
    constexpr int kWavRate = 22050;
    audio::Mixer mixer(kWavRate);
    audio::Sound recorded;
    recorded.rate = kWavRate;
    recorded.channels = 2;
    std::thread recorder;
    const auto start = std::chrono::steady_clock::now();
    if (!wav.empty()) {
        mixer.playOutput(game.directSound().output(), audio::SoundType::kEffects);
        recorder = std::thread([&] {
            std::unique_lock<std::mutex> lock(doneMutex);
            while (!doneSignal.wait_for(lock, std::chrono::milliseconds(10), [&] { return done; })) {
                const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
                const size_t due = size_t(now * kWavRate) * 2;
                if (due > recorded.samples.size()) {
                    const size_t at = recorded.samples.size();
                    recorded.samples.resize(due);
                    mixer.mix(recorded.samples.data() + at, int((due - at) / 2));
                }
            }
        });
    }
    // -hold: the game held for 2 seconds at each time, as by the launcher's
    // pause; no frame should come meanwhile.
    std::thread holder;
    if (!holds.empty()) {
        std::sort(holds.begin(), holds.end());
        holder = std::thread([&, gate = game.process().suspensionHandle()] {
            for (const double at : holds) {
                std::unique_lock<std::mutex> lock(doneMutex);
                if (doneSignal.wait_until(lock,
                                          start + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                                                      std::chrono::duration<double>(at)),
                                          [&] { return done; }))
                    return;
                lock.unlock();
                const bool held = gate->suspend(std::chrono::milliseconds(500));
                const uint64_t before = frames;
                std::this_thread::sleep_for(std::chrono::seconds(2));
                const uint64_t meanwhile = frames - before;
                gate->resume();
                std::printf("[hold] %.1f s: %s, %llu frames meanwhile\n", at, held ? "held" : "not held",
                            static_cast<unsigned long long>(meanwhile));
            }
        });
    }
    uint32_t exitCode = 0;
    const Error e = game.run(exitCode);
    {
        std::lock_guard<std::mutex> lock(doneMutex);
        done = true;
    }
    doneSignal.notify_all();
    timer.join();
    if (holder.joinable())
        holder.join();
    if (recorder.joinable()) {
        recorder.join();
        int peak = 0;
        for (int16_t v : recorded.samples)
            peak = std::max(peak, std::abs(int(v)));
        std::printf("sound: %.1f s recorded, peak %d\n", double(recorded.samples.size()) / 2 / kWavRate, peak);
        if (!writeFile(wav, audio::encodePcmWav(recorded)))
            std::fprintf(stderr, "can't write %s\n", wav.string().c_str());
    }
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
    if (glide)
        std::printf("; %llu Glide frames", static_cast<unsigned long long>(glideFrames.load()));
    if (openGl)
        std::printf("; %llu OpenGL frames", static_cast<unsigned long long>(openGlFrames.load()));
    std::printf("; %llu frames shown, %llu instructions, %.1f million a second\n",
                static_cast<unsigned long long>(frames.load()), static_cast<unsigned long long>(cpu.executed()),
                double(cpu.executed()) / 1e6 / std::max(took, 1e-6));
    if (game.directX().frame().width > 0)
        writeFrame(game.directX().frame(), save / "last-frame.png");
    // With -glide, what the program asked of the board: each export's
    // calls, and each mode's.
    if (glide::Glide2Dll *g = game.glide()) {
        for (const auto &[name, count] : g->calls()) {
            std::printf("[glide calls] %s %llu", name.c_str(), static_cast<unsigned long long>(count));
            if (auto m = g->modes().find(name); m != g->modes().end())
                for (const auto &[mode, times] : m->second)
                    std::printf(" (%u: %llu)", mode, static_cast<unsigned long long>(times));
            std::printf("\n");
        }
    }
    if (glideTimes && glideFrames > 1)
        printGlideTimes(firstSwap, lastSwap, glideFrames - 1);
    if (!glideCompareFile.empty()) {
        writeFile(glideCompareFile, std::vector<uint8_t>(compareCsv.begin(), compareCsv.end()));
        std::printf("glide on the GPU against the software reference: %llu frames, mean difference %.4f of 255\n",
                    (unsigned long long)compared, compared ? compareSum / double(compared) : 0.0);
    }
    // With -opengl, how many times each function was called.
    if (gl::OpenGLDll *g = game.openGl())
        for (const auto &[name, count] : g->calls())
            std::printf("[opengl calls] %s %llu\n", name.c_str(), static_cast<unsigned long long>(count));
    return e && !timedOut ? 1 : 0;
}

const Commands kCommands(
    "sparkal",
    {
        {"host",
         "<game folder> [-seconds N] [-args \"...\"] [-files] [-calls] [-trace count] "
         "[-shots folder] [-every frames] [-save folder] [-input \"s:what,...\"] [-after frames] "
         "[-choose name]... [-wav file] [-glide [-glidegpu | -glidegpucompare file] [-glidebatches file] [-glidetimes] | -opengl] [-net] [-join host[:port]]",
         "runs Streets.exe in the x86 emulator, and says how far it gets", cmdHost},
    });

} // namespace
