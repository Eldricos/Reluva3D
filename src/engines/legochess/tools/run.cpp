// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's LEGO Chess command for running the game's own program in
// the x86 emulator (docs/engines/legochess/systems/running.md).

#include "backends/networking/sockets/socket_net.h"
#include "common/events.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "emulation/x86/com.h"
#include "engines/legochess/host/certificates.h"
#include "engines/legochess/host/game_process.h"
#include "engines/legochess/host/input_queue.h"
#include "engines/legochess/play_settings.h"
#include "image/image.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::legochess;

// Input given at a time of the program's clock.
struct Timed {
    uint32_t ms;
    Event event;
};

struct Options {
    std::string saveDir;
    std::string shotsDir;
    std::map<std::string, std::string> settings;
    std::vector<Timed> script; // in order of time
    uint32_t until = 0;
    uint32_t every = 1000;
    uint64_t instructionsPerMs = 0;
    bool files = false;
    bool calls = false;
    bool network = false;
    bool control = false;
};

// How long a scripted button or key is held: the program can take a third
// of a second over a frame as it loads.
constexpr uint32_t kHoldMs = 300;

// A key by its name or its character.
uint32_t keyNamed(const std::string &name) {
    static const std::map<std::string, uint32_t> kNames = {
        {"up", key::kUp},         {"down", key::kDown},     {"left", key::kLeft},     {"right", key::kRight},
        {"space", key::kSpace},   {"return", key::kReturn}, {"escape", key::kEscape}, {"tab", key::kTab},
        {"delete", key::kDelete}, {"f1", key::kF1},         {"shift", key::kLShift}};
    if (const auto it = kNames.find(name); it != kNames.end())
        return it->second;
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : 0;
}

bool addClick(const char *text, std::vector<Timed> &script) {
    unsigned ms = 0;
    Event ev;
    if (std::sscanf(text, "%u@%d,%d", &ms, &ev.mouseX, &ev.mouseY) != 3)
        return false;
    ev.button = MouseButton::kLeft;
    ev.type = EventType::kMouseDown;
    script.push_back({ms, ev});
    ev.type = EventType::kMouseUp;
    script.push_back({ms + kHoldMs, ev});
    return true;
}

bool addKey(const char *text, std::vector<Timed> &script) {
    unsigned ms = 0;
    char name[16] = {};
    if (std::sscanf(text, "%u@%15s", &ms, name) != 2)
        return false;
    Event ev;
    ev.key = keyNamed(name);
    ev.type = EventType::kKeyDown;
    script.push_back({ms, ev});
    ev.type = EventType::kKeyUp;
    script.push_back({ms + kHoldMs, ev});
    return ev.key != 0;
}

// The options from argv[3] on; false if one isn't understood.
bool parse(int argc, char **argv, Options &out) {
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-files") {
            out.files = true;
            continue;
        }
        if (arg == "-network") {
            out.network = true;
            continue;
        }
        if (arg == "-control") {
            out.control = true;
            continue;
        }
        if (arg == "-calls") {
            out.calls = true;
            continue;
        }
        if (a + 1 >= argc)
            return false;
        const std::string value = argv[++a];
        if (arg == "-save") {
            out.saveDir = value;
        } else if (arg == "-shots") {
            out.shotsDir = value;
        } else if (arg == "-every") {
            out.every = std::max(1u, uint32_t(std::strtoul(value.c_str(), nullptr, 0)));
        } else if (arg == "-until") {
            out.until = uint32_t(std::strtoul(value.c_str(), nullptr, 0));
        } else if (arg == "-fixed-clock") {
            out.instructionsPerMs = std::max<uint64_t>(1, std::strtoull(value.c_str(), nullptr, 0));
        } else if (arg == "-set" && value.find('=') != std::string::npos) {
            out.settings[value.substr(0, value.find('='))] = value.substr(value.find('=') + 1);
        } else if (!(arg == "-click" && addClick(value.c_str(), out.script)) &&
                   !(arg == "-key" && addKey(value.c_str(), out.script))) {
            return false;
        }
    }
    std::stable_sort(out.script.begin(), out.script.end(), [](const Timed &a, const Timed &b) { return a.ms < b.ms; });
    return true;
}

void writePicture(const std::filesystem::path &file, const x86::DirectX::Frame &f) {
    image::Image picture;
    picture.w = f.width;
    picture.h = f.height;
    picture.rgba.reserve(f.pixels.size() * 4);
    for (const uint32_t v : f.pixels)
        for (const uint32_t part : {v >> 16, v >> 8, v, 0xffu})
            picture.rgba.push_back(uint8_t(part));
    writeFile(file, image::encodeTga(picture));
}

// Lines from standard input, read on a thread of their own so that waiting
// for one doesn't hold the program.
class Commands {
public:
    void start() {
        // The thread may wait for a line for ever, so it keeps what it uses.
        std::thread([lines = _lines] {
            std::string line;
            while (std::getline(std::cin, line)) {
                const std::lock_guard<std::mutex> lock(lines->mutex);
                lines->waiting.push_back(line);
            }
            const std::lock_guard<std::mutex> lock(lines->mutex);
            lines->waiting.emplace_back("quit");
        }).detach();
    }
    bool take(std::string &line) {
        const std::lock_guard<std::mutex> lock(_lines->mutex);
        if (_lines->waiting.empty())
            return false;
        line = _lines->waiting.front();
        _lines->waiting.pop_front();
        return true;
    }

private:
    struct Lines {
        std::mutex mutex;
        std::deque<std::string> waiting;
    };
    std::shared_ptr<Lines> _lines = std::make_shared<Lines>();
};

// One of -control's commands, at `now` of the program's clock, and its
// answer in a line starting "= ". What it presses goes into `script`.
// False for "quit".
bool command(const std::string &line, uint32_t now, GameProcess &game, const x86::DirectX::Frame &last,
             std::vector<Timed> &script) {
    std::istringstream in(line);
    std::string name;
    std::string text;
    in >> name >> text;
    const std::string at = std::to_string(now) + "@" + text;
    std::string answer;
    if (name == "quit") {
        std::printf("= %u\n", now);
        return false;
    }
    if (name == "read") {
        uint32_t size = 0;
        in >> std::dec >> size;
        const uint32_t address = uint32_t(std::strtoul(text.c_str(), nullptr, 16));
        char digits[4];
        for (uint32_t i = 0; i < size; ++i) {
            std::snprintf(digits, sizeof digits, "%02x", game.cpu().read8(address + i));
            answer += digits;
        }
    } else if (name == "shot") {
        writePicture(text, last);
    } else if (name == "move") {
        Event ev;
        ev.type = EventType::kMouseMove;
        if (std::sscanf(text.c_str(), "%d,%d", &ev.mouseX, &ev.mouseY) == 2)
            script.push_back({now, ev});
        else
            answer = "?";
    } else if (!(name == "click" && addClick(at.c_str(), script)) && !(name == "key" && addKey(at.c_str(), script)) &&
               name != "time") {
        answer = "?";
    }
    std::printf("= %u %s\n", now, answer.c_str());
    return true;
}

// Has the program's clock follow its instructions, and its date stand
// still, so that a run repeats exactly.
void fixClock(GameProcess &game, uint64_t instructionsPerMs, std::atomic<uint64_t> &idleMs) {
    game.process().milliseconds = [&game, &idleMs, instructionsPerMs] {
        return uint32_t(game.cpu().executed() / instructionsPerMs + idleMs);
    };
    game.process().idleTick = [&idleMs] { ++idleMs; };
    game.process().fixedDate = x86::Win32Process::kTestDate;
}

// Network games between copies on this machine, and where the program's own
// "Join" is told to look; what becomes of them is printed.
void useNetwork(x86::DirectPlay &play) {
    play.log = [](const std::string &line) { std::printf("[network] %s\n", line.c_str()); };
    play.network.open = [](uint16_t port) {
        std::string error;
        auto socket = net::openSystemUdp(port, error);
        if (!socket)
            std::printf("[network] %s\n", error.c_str());
        return socket;
    };
    play.network.resolve = net::resolveSystemHost;
    play.network.search.push_back({0x7f000001, x86::kDirectPlayPort});
}

int cmdRun(int argc, char **argv) {
    Options options;
    if (argc < 3 || !parse(argc, argv, options)) {
        std::fprintf(stderr,
                     "usage: reluva-tool legochess run <game folder> [options]; see reluva-tool help legochess\n");
        return 2;
    }
    // A line at a time: a long run is often stopped, and what it said so far is wanted.
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    if (!options.shotsDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(options.shotsDir, ec);
    }
    GameProcess game(argv[2], options.saveDir, playSettings(options.settings));
    x86::Win32Process &process = game.process();
    process.output = [](const std::string &text) {
        std::printf("[program] %s%s", text.c_str(), text.empty() || text.back() != '\n' ? "\n" : "");
    };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("[message box] %s: %s\n", caption.c_str(), text.c_str());
    };
    game.printed = [&options](const std::vector<uint32_t> &pixels, int width, int height) {
        std::filesystem::path file;
        const Error e = keepCertificate(options.saveDir, pixels, width, height, file);
        std::printf("[printer] %s\n", e ? e.message.c_str() : file.string().c_str());
    };
    if (options.network)
        useNetwork(game.directPlay());
    if (options.files)
        process.fileOpened = [](const std::string &path, bool found) {
            std::printf("[file] %s%s\n", path.c_str(), found ? "" : "  (not found)");
        };
    std::atomic<uint64_t> idleMs{0};
    if (options.instructionsPerMs)
        fixClock(game, options.instructionsPerMs, idleMs);
    std::map<std::string, uint64_t> counts;
    if (options.calls)
        game.cpu().nativeTrace = [&](x86::Cpu &, const std::string &name) { ++counts[name]; };

    const uint32_t start = process.milliseconds();
    uint64_t frames = 0;
    uint32_t nextShot = 0;
    size_t given = 0;
    bool reached = false;
    InputQueue input;
    x86::DirectX::Frame last;
    Commands commands;
    if (options.control)
        commands.start();
    const auto due = [&](uint32_t now) {
        for (std::string line; options.control && !reached && commands.take(line);) {
            if (!command(line, now, game, last, options.script)) {
                reached = true;
                game.cpu().requestStop();
            }
            // What was given already stays at the front, being the earlier.
            std::stable_sort(options.script.begin(), options.script.end(),
                             [](const Timed &a, const Timed &b) { return a.ms < b.ms; });
        }
        for (; given < options.script.size() && options.script[given].ms <= now; ++given)
            input.push(options.script[given].event);
        if (options.until && now >= options.until) {
            reached = true;
            game.cpu().requestStop();
        }
    };
    process.idle = [&] {
        game.directPlay().update();
        const uint32_t now = process.milliseconds() - start;
        due(now);
        for (const Event &event : input.takeWhenIdle(now))
            game.input(event);
    };
    process.keyAsked = process.idle;
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        const uint32_t now = process.milliseconds() - start;
        ++frames;
        last = f;
        if (!options.shotsDir.empty() && now >= nextShot) {
            char name[32];
            std::snprintf(name, sizeof name, "ms_%07u.tga", now);
            writePicture(std::filesystem::path(options.shotsDir) / name, f);
            nextShot = now + options.every;
        }
        due(now);
        for (const Event &event : input.takeAtFrame(now))
            game.input(event);
    };

    if (Error e = game.load()) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    for (const std::string &name : process.missingImports())
        std::printf("not stood in for: %s\n", name.c_str());
    const auto began = std::chrono::steady_clock::now();
    uint32_t exitCode = 0;
    const Error e = game.run(exitCode);
    for (const auto &[name, count] : counts)
        std::printf("[calls] %8llu %s\n", static_cast<unsigned long long>(count), name.c_str());
    const uint32_t ms = process.milliseconds() - start;
    // The last picture by its hash (FNV-1a), for comparing runs.
    uint64_t hash = 0xcbf29ce484222325ull;
    for (const uint32_t v : last.pixels)
        hash = (hash ^ (v & 0xffffff)) * 0x100000001b3ull;
    if (e && !reached && !process.exited) {
        std::printf("failed after %u ms, %llu frames: %s\n", ms, static_cast<unsigned long long>(frames),
                    e.message.c_str());
        return 1;
    }
    std::printf("%s after %llu frames, the last %dx%d, picture %016llx\n",
                reached ? "stopped as asked" : "the program ended", static_cast<unsigned long long>(frames), last.width,
                last.height, static_cast<unsigned long long>(hash));
    if (!options.instructionsPerMs) { // left out of a fixed clock's runs, which are to repeat
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        std::printf("%.1f s, %.1f frames and %.1f million instructions a second\n", seconds, double(frames) / seconds,
                    double(game.cpu().executed()) / 1e6 / seconds);
    }
    return 0;
}

const reluva::tool::Commands kCommands(
    "legochess",
    {
        {"run",
         "<game folder> [-save folder] [-set setting=value]... [-click ms@x,y]... [-key ms@key]... "
         "[-until ms] [-fixed-clock instructions-per-ms] [-shots folder] [-every ms] [-files] [-calls] [-network] [-control]",
         "run the game's program in the x86 emulator, with clicks and keys at times "
         "of its clock, and keep the pictures it shows; -control takes commands from "
         "standard input as it runs, each answered: click x,y, move x,y, key name, "
         "shot file, read hex-address size, time, quit",
         cmdRun},
    });

} // namespace
