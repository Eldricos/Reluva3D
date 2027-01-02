// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's LithTech command for running a game's own program in the
// x86 emulator, with scripted input
// (docs/engines/lithtech/games/mj2/systems/running.md).

#include "backends/graphics/sdl3/sdl_compute.h"
#include "common/events.h"
#include "common/stream.h"
#include "devtools/sampler.h"
#include "devtools/tool.h"
#include "emulation/x86/com.h"
#include "engines/lithtech/host/game_process.h"
#include "graphics/gpu_compute.h"
#include "image/image.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using tool::Commands;
using lithtech::GameProcess;
using x86::Cpu;
using x86::Win32Process;

// What the player does at a frame, and for how many frames after it.
struct Input {
    enum class Kind { kClick, kKey, kLook } kind;
    uint64_t frame = 0;
    uint64_t frames = 1;
    int x = 0; // where a click is; how far a look goes in each frame
    int y = 0;
    uint32_t virtualKey = 0;
    uint32_t scanCode = 0;
    std::string text; // as given, to report
};

struct Options {
    std::filesystem::path game;
    std::filesystem::path save;
    std::filesystem::path shots;
    std::filesystem::path script; // what to play, a step to a line; "-" is the standard input
    std::string arguments;        // for the program, after its launcher's
    std::vector<Input> inputs;
    std::vector<uint32_t> at;
    uint64_t every = 25; // 0: only the script's shots
    uint64_t until = 0;
    uint64_t limit = 0;
    uint64_t speedEvery = 0;
    // The program's milliseconds are the instructions run over this many,
    // and one more each time every thread waits, so a run repeats exactly.
    uint64_t instructionsPerMs = 0;
    double seconds = 0;
    size_t calls = 40;
    uint32_t memoryMb = GameProcess::kUsualMemoryMb;
    bool gpu = false;
    bool presentLate = false; // DirectX::presentLate, as `speeds` has it
    bool idleGpu = false;     // with one that does nothing
    bool files = false;
    bool log = false;
};

// A GPU that takes no time and draws nothing, to time all but its work.
class IdleCompute : public gfx::Compute {
public:
    std::string deviceName() const override { return "one that does nothing"; }
    Error createBuffer(uint32_t, gfx::ComputeBuffer &out) override {
        out = ++_last;
        return Error::success();
    }
    void destroyBuffer(gfx::ComputeBuffer) override {}
    Error createKernel(const gfx::ComputeKernelCode &, gfx::ComputeKernel &out) override {
        out = ++_last;
        return Error::success();
    }
    void upload(gfx::ComputeBuffer, uint32_t, const void *, uint32_t, bool) override {}
    void *startUpload(gfx::ComputeBuffer, uint32_t bytes) override {
        if (_written.size() < bytes)
            _written.resize(bytes);
        return _written.data();
    }
    void finishUpload() override {}
    void dispatch(gfx::ComputeKernel, const std::vector<gfx::ComputeBuffer> &, const std::vector<gfx::ComputeBuffer> &,
                  const void *, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    Error startDownload(gfx::ComputeBuffer, uint32_t, uint32_t bytes, gfx::ComputeReading &out) override {
        out = ++_last;
        const std::lock_guard<std::mutex> lock(_mutex);
        _readings[out] = bytes;
        return Error::success();
    }
    Error finishDownload(gfx::ComputeReading reading, void *out) override {
        uint32_t bytes = 0;
        {
            const std::lock_guard<std::mutex> lock(_mutex);
            bytes = std::exchange(_readings[reading], 0);
            _readings.erase(reading);
        }
        std::memset(out, 0, bytes);
        return Error::success();
    }
    void flush() override {}

private:
    uint32_t _last = 0;
    std::mutex _mutex;
    std::map<gfx::ComputeReading, uint32_t> _readings; // their sizes
    std::vector<uint8_t> _written;
};

void drawOnGpu(GameProcess &game, bool idle) {
    if (idle)
        gfx::setComputeFactory([](std::string &) { return std::make_unique<IdleCompute>(); });
    else
        gfx::setComputeFactory(makeSdlCompute);
    game.directX().drawThreads = x86::DirectX::DrawThreads::kGpu;
}

unsigned long long number(uint64_t v) {
    return v;
}

// A key by its name or its character, as events.h has it; 0 for none.
uint32_t keyNamed(const std::string &name) {
    static const std::map<std::string, uint32_t> kNames = {
        {"up", key::kUp},        {"down", key::kDown},     {"left", key::kLeft},     {"right", key::kRight},
        {"space", key::kSpace},  {"enter", key::kReturn},  {"escape", key::kEscape}, {"tab", key::kTab},
        {"shift", key::kLShift}, {"ctrl", key::kLCtrl},    {"alt", key::kLAlt},      {"end", key::kEnd},
        {"home", key::kHome},    {"back", key::kBackspace}};
    if (const auto it = kNames.find(name); it != kNames.end())
        return it->second;
    if (name.size() > 1 && name[0] == 'f')
        if (const int n = std::atoi(name.c_str() + 1); n >= 1 && n <= 12)
            return key::kF1 + uint32_t(n - 1);
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : 0;
}

// -click's, -key's or -look's value; false if it isn't one.
bool parseInput(const std::string &option, const std::string &value, Input &out) {
    unsigned long long frame = 0;
    unsigned long long frames = 1;
    out.text = value;
    if (option == "-key") {
        char name[16] = {};
        if (std::sscanf(value.c_str(), "%llu@%15[^,],%llu", &frame, name, &frames) < 2 ||
            !x86::windowsKey(keyNamed(name), out.virtualKey, out.scanCode))
            return false;
        out.kind = Input::Kind::kKey;
    } else if (std::sscanf(value.c_str(), "%llu@%d,%d,%llu", &frame, &out.x, &out.y, &frames) < 3) {
        return false;
    } else {
        out.kind = option == "-look" ? Input::Kind::kLook : Input::Kind::kClick;
    }
    out.frame = frame;
    out.frames = std::max<uint64_t>(1, frames);
    return true;
}

bool parse(int argc, char **argv, Options &o) {
    if (argc < 3)
        return false;
    o.game = argv[2];
    for (int a = 3; a < argc; ++a) {
        const std::string option = argv[a];
        if (option == "-idle-gpu") {
            o.gpu = o.idleGpu = true;
            continue;
        }
        if (option == "-present-late") {
            o.presentLate = true;
            continue;
        }
        if (option == "-gpu" || option == "-files" || option == "-log") {
            (option == "-gpu" ? o.gpu : option == "-files" ? o.files : o.log) = true;
            continue;
        }
        if (++a >= argc)
            return false;
        const std::string value = argv[a];
        const auto count = [&value] { return std::strtoull(value.c_str(), nullptr, 0); };
        if (option == "-click" || option == "-key" || option == "-look") {
            Input input{};
            if (!parseInput(option, value, input))
                return false;
            o.inputs.push_back(std::move(input));
        } else if (option == "-world")
            o.arguments += " +runworld Worlds\\" + value;
        else if (const size_t equals = value.find('='); option == "-set" && equals != std::string::npos)
            o.arguments += " +" + value.substr(0, equals) + " " + value.substr(equals + 1);
        else if (option == "-save")
            o.save = value;
        else if (option == "-shots")
            o.shots = value;
        else if (option == "-play")
            o.script = value;
        else if (option == "-every")
            o.every = count();
        else if (option == "-until")
            o.until = count();
        else if (option == "-seconds")
            o.seconds = std::atof(value.c_str());
        else if (option == "-limit")
            o.limit = count();
        else if (option == "-fixed-clock")
            o.instructionsPerMs = std::max<uint64_t>(1, count());
        else if (option == "-speed")
            o.speedEvery = count();
        else if (option == "-calls")
            o.calls = std::max<size_t>(1, size_t(count()));
        else if (option == "-at")
            o.at.push_back(uint32_t(count()));
        else if (option == "-memory")
            o.memoryMb = uint32_t(count());
        else
            return false;
    }
    return true;
}

// An address as module+offset, or a stand-in's name.
std::string where(GameProcess &game, uint32_t address) {
    if (const std::string *name = game.cpu().nativeName(address))
        return "[" + *name + "]";
    char text[96];
    for (const auto *m : game.process().modules())
        if (address >= m->base && address < m->base + m->size) {
            std::snprintf(text, sizeof text, "%s+0x%x", m->name.c_str(), address - m->base);
            return text;
        }
    std::snprintf(text, sizeof text, "0x%08x", address);
    return text;
}

std::string frameName(uint64_t frame) {
    char name[40];
    std::snprintf(name, sizeof name, "frame_%05llu", number(frame));
    return name;
}

void writeShot(const std::filesystem::path &folder, const std::string &name, const x86::DirectX::Frame &f) {
    if (f.width <= 0 || f.height <= 0)
        return;
    image::Image picture;
    picture.w = f.width;
    picture.h = f.height;
    picture.rgba.resize(size_t(f.width) * size_t(f.height) * 4);
    for (size_t i = 0; i < f.pixels.size() && i * 4 + 3 < picture.rgba.size(); ++i) {
        const uint32_t color = f.pixels[i];
        picture.rgba[i * 4] = uint8_t(color >> 16);
        picture.rgba[i * 4 + 1] = uint8_t(color >> 8);
        picture.rgba[i * 4 + 2] = uint8_t(color);
        picture.rgba[i * 4 + 3] = 255;
    }
    writeFile(folder / (name + ".tga"), image::encodeTga(picture));
}

// A script's steps, each begun when the one before has ended:
//   key name,frames   look x,y,frames   click x,y   as the options, without the frame
//   wait frames
//   shot name         the picture, in the folder of -shots
// A blank line, or one that begins with '#', is no step; anything else ends
// the script there, a mistake().
class Script {
public:
    // False if there's no such file.
    bool open(const std::filesystem::path &path) {
        if (path != "-") {
            _file.open(path);
            _from = &_file;
        }
        return bool(*_from);
    }

    // The steps due at a frame, added to `inputs`; false once the script has ended.
    bool next(uint64_t frame, std::vector<Input> &inputs, const std::function<void(const std::string &)> &shot) {
        std::string line;
        while (frame >= _due) {
            if (!std::getline(*_from, line))
                return false;
            std::istringstream words(line);
            std::string step;
            std::string value;
            words >> step >> value;
            Input input{};
            if (step.empty() || step[0] == '#')
                continue;
            if (step == "shot") {
                shot(value);
                std::printf("[shot] %s\n", value.c_str());
            } else if (step == "wait") {
                _due = frame + std::strtoull(value.c_str(), nullptr, 0);
            } else if ((step == "key" || step == "look" || step == "click") &&
                       parseInput("-" + step, std::to_string(frame) + "@" + value, input)) {
                _due = frame + input.frames + 1;
                inputs.push_back(std::move(input));
            } else {
                _mistake = line;
                return false;
            }
        }
        return true;
    }

    const std::string &mistake() const { return _mistake; }

private:
    std::ifstream _file;
    std::istream *_from = &std::cin;
    std::string _mistake;
    uint64_t _due = 0;
};

// The player's part of a frame.
void play(const std::vector<Input> &inputs, uint64_t frame, Win32Process &p) {
    for (const Input &input : inputs) {
        const bool begins = frame == input.frame;
        const bool ends = frame == input.frame + input.frames;
        if (input.kind == Input::Kind::kLook) {
            if (frame >= input.frame && frame < input.frame + input.frames)
                for (const auto &listener : p.rawInput)
                    listener({Win32Process::RawInput::Kind::kMotion, input.x, input.y});
        } else if (begins || ends) {
            if (input.kind == Input::Kind::kKey) {
                p.key(input.virtualKey, input.scanCode, begins);
            } else {
                p.mouseMoveTo(input.x, input.y);
                p.mouseButton(0, begins);
            }
        }
        if (begins)
            std::printf("[input] %s\n", input.text.c_str());
    }
}

// An -at's line: the registers, and what the stack has first.
void showRegisters(GameProcess &game, Cpu &c) {
    static constexpr const char *kNames[] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
    std::printf("[at] %s:", where(game, c.eip).c_str());
    for (int r = 0; r < 8; ++r)
        std::printf(" %s %08x", kNames[r], c.reg[r]);
    std::printf(" stack");
    for (uint32_t i = 0; i < 8; ++i)
        if (const uint32_t slot = c.reg[Cpu::ESP] + 4 * i; c.valid(slot, 4)) {
            const uint32_t word = c.read32(slot);
            const std::string text = c.valid(word, 1) ? c.string(word, 48) : std::string();
            const bool readable =
                text.size() > 2 && std::all_of(text.begin(), text.end(), [](char ch) { return ch >= 32 && ch < 127; });
            std::printf(readable ? " %08x \"%s\"" : " %08x", word, text.c_str());
        }
    std::printf("\n");
}

void reportMissing(const Win32Process &p) {
    std::map<std::string, std::vector<std::string>> missing;
    for (const std::string &name : p.missingImports()) {
        const size_t bang = name.find('!');
        missing[name.substr(0, bang)].push_back(name.substr(bang + 1));
    }
    std::printf("not stood in for: %zu functions\n", p.missingImports().size());
    for (const auto &[dll, names] : missing) {
        std::printf("  %s (%zu):", dll.c_str(), names.size());
        for (const std::string &name : names)
            std::printf(" %s", name.c_str());
        std::printf("\n");
    }
}

int cmdRun(int argc, char **argv) {
    Options o;
    if (!parse(argc, argv, o)) {
        std::fprintf(stderr, "usage: reluva-tool lithtech run <game folder> [options] (reluva-tool help lithtech "
                             "lists them)\n");
        return 2;
    }
    // A line at a time: a long run is often stopped, and what it said so far is wanted.
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    Script script;
    if (!o.script.empty() && !script.open(o.script)) {
        std::fprintf(stderr, "no script %s\n", o.script.string().c_str());
        return 1;
    }
    if (!o.shots.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(o.shots, ec);
    }

    GameProcess game(o.game, o.save, o.memoryMb);
    Cpu &cpu = game.cpu();
    Win32Process &process = game.process();
    if (o.limit)
        cpu.setInstructionLimit(o.limit);
    if (o.gpu)
        drawOnGpu(game, o.idleGpu);
    game.directX().presentLate = o.presentLate;
    process.output = [](const std::string &text) { std::printf("[program] %s\n", text.c_str()); };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("[message box] %s: %s\n", caption.c_str(), text.c_str());
    };
    if (o.files)
        process.fileOpened = [](const std::string &path, bool found) {
            std::printf("[file] %s%s\n", path.c_str(), found ? "" : "  (not found)");
        };
    std::atomic<uint64_t> idleMs{0};
    if (o.instructionsPerMs) {
        process.milliseconds = [&] { return uint32_t(cpu.executed() / o.instructionsPerMs + idleMs); };
        process.idleTick = [&idleMs] { ++idleMs; };
        process.fixedDate = Win32Process::kTestDate;
    }

    uint64_t frames = 0;
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const auto since = [](Clock::time_point from) {
        return std::chrono::duration<double>(Clock::now() - from).count();
    };
    auto speedFrom = start;
    uint64_t speedInstructions = 0;
    bool stopped = false;
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        ++frames;
        if (frames == 1)
            std::printf("[first frame] %d by %d, in %.1f s\n", f.width, f.height, since(start));
        if (o.speedEvery && frames % o.speedEvery == 0) {
            const double seconds = std::max(since(speedFrom), 1e-6);
            std::printf("[speed] to frame %llu: %.1f a second, %.0f million instructions a second\n", number(frames),
                        double(o.speedEvery) / seconds, double(cpu.executed() - speedInstructions) / 1e6 / seconds);
            speedFrom = Clock::now();
            speedInstructions = cpu.executed();
        }
        if (!o.shots.empty() && o.every && (frames - 1) % o.every == 0)
            writeShot(o.shots, frameName(frames), f);
        const bool ended = !o.script.empty() && !script.next(frames, o.inputs, [&](const std::string &name) {
            if (!o.shots.empty())
                writeShot(o.shots, name, f);
        });
        if (ended || (o.until && frames >= o.until) || (o.seconds > 0 && since(start) >= o.seconds)) {
            stopped = true;
            cpu.requestStop();
            return;
        }
        play(o.inputs, frames, process);
    };

    // The last stand-ins called, to show where a failure was; with -log, all
    // of them, once for each run of the same.
    std::deque<std::string> calls;
    cpu.nativeTrace = [&](Cpu &c, const std::string &name) {
        if (o.log && (calls.empty() || calls.back() != name)) {
            const bool asks = name.ends_with("::QueryInterface");
            std::printf("[call] %s%s%s\n", name.c_str(), asks ? " " : "",
                        asks ? x86::ComHost::guid(c, c.arg(1)).c_str() : "");
        }
        calls.push_back(name);
        if (calls.size() > o.calls)
            calls.pop_front();
    };
    // Watching each instruction runs the program without the JIT, many times slower.
    if (!o.at.empty())
        cpu.trace = [&](Cpu &c) {
            if (std::find(o.at.begin(), o.at.end(), c.eip) != o.at.end())
                showRegisters(game, c);
        };

    if (Error e = game.load(o.arguments)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    for (const auto *m : process.modules())
        if (m->size)
            std::printf("%-16s at 0x%08x, %u bytes\n", m->name.c_str(), m->base, m->size);
    reportMissing(process);

    uint32_t exitCode = 0;
    const Error e = game.run(exitCode);
    if (e && !stopped) {
        std::printf("the program failed: %s\nwhere: %s\nlast stand-ins called:", e.message.c_str(),
                    where(game, cpu.faultEip ? cpu.faultEip : cpu.eip).c_str());
        for (const std::string &name : calls)
            std::printf(" %s", name.c_str());
        std::printf("\n");
    } else if (stopped) {
        std::printf("stopped as asked\n");
    } else {
        std::printf("the program exited with %u\n", exitCode);
    }
    std::printf("%llu frames, %llu instructions\n", number(frames), number(cpu.executed()));
    if (!o.instructionsPerMs) // which a fixed clock's runs leave out, to repeat
        std::printf("%.1f s\n", since(start));
    if (!script.mistake().empty()) {
        std::fprintf(stderr, "not a step: %s\n", script.mistake().c_str());
        return 1;
    }
    return e && !stopped ? 1 : 0;
}

// The worlds, by their files in the archives (Worlds\\NAME.DAT).
constexpr const char *kWorlds[] = {"AIRFIELD",
                                   "ANSALAVILLAGE",
                                   "ANSALAVILLAGE_NIGHT",
                                   "BEACH",
                                   "CHEMAYSCABIN",
                                   "CRASHEDSPACESHIP",
                                   "CRASHEDSPACESHIPEXTERIOR",
                                   "EMPTYORACLEROOM",
                                   "GALEASWRECKSLOWER",
                                   "GALEASWRECKSUPPER",
                                   "INTRO",
                                   "MUSEUM",
                                   "NEUTRALZONE",
                                   "NEUTRALZONE_SUNSET",
                                   "NOMAD",
                                   "ORACLEDECOY",
                                   "OUTRO",
                                   "OVERRIDECHAMBER",
                                   "PRISON",
                                   "PROMENADE",
                                   "SHUTTLEBAY",
                                   "TRANSAITOWER",
                                   "TRANSAIVILLAGE",
                                   "UNDERWATERPORT",
                                   "WINDMILLS",
                                   "WINDYLABYRINTH",
                                   "WOODS"};

enum class DrawnBy { kGpu, kIdleGpu, kProcessor };

// Frames a second where a world starts, once it's under way; 0, with why in
// `error`, if it isn't known. `sampler`, if there is one, over the same time.
// What draws is printed the first time it's told of; `said` keeps that.
double speedOf(const char *folder, const char *world, DrawnBy by, std::set<std::string> &said, std::string &error,
               tool::Sampler *sampler = nullptr) {
    constexpr uint64_t kFirst = 60; // frames before it's timed
    constexpr double kSeconds = 4;
    constexpr double kMostSeconds = 90; // for a world, its loading in it
    using Clock = std::chrono::steady_clock;
    const auto since = [](Clock::time_point from) {
        return std::chrono::duration<double>(Clock::now() - from).count();
    };
    GameProcess game(folder, {});
    game.directX().presentLate = true;
    if (by != DrawnBy::kProcessor)
        drawOnGpu(game, by == DrawnBy::kIdleGpu);
    game.process().output = [&said](const std::string &text) {
        if (text.starts_with("Reluva: ") && said.insert(text).second)
            std::printf("%s\n", text.c_str());
        std::fflush(stdout); // as Windows has no buffering by the line
    };
    const auto start = Clock::now();
    auto from = start;
    uint64_t frames = 0;
    double speed = 0;
    game.directX().presented = [&](const x86::DirectX::Frame &) {
        if (++frames == kFirst) {
            from = Clock::now();
            if (sampler)
                sampler->start();
        }
        const double seconds = since(from);
        if (frames > kFirst && seconds >= kSeconds && speed == 0) {
            speed = double(frames - kFirst) / seconds;
            if (sampler)
                sampler->stop();
        }
        if (speed > 0 || since(start) >= kMostSeconds)
            game.cpu().requestStop();
    };
    Error e = game.load(std::string("+screenwidth 1024 +screenheight 768 +runworld Worlds\\") + world);
    uint32_t exitCode = 0;
    if (!e)
        e = game.run(exitCode);
    if (sampler)
        sampler->stop();
    error = e ? e.message : "it was too slow, or stopped";
    return speed;
}

int cmdSpeeds(int argc, char **argv) {
    std::string option;
    std::vector<const char *> worlds;
    for (int i = 3; i < argc; ++i)
        if (argv[i][0] == '-' && option.empty())
            option = argv[i];
        else
            worlds.push_back(argv[i]);
    if (argc < 3 || !(option.empty() || option == "-idle-gpu" || option == "-no-gpu")) {
        std::fprintf(stderr, "usage: reluva-tool lithtech speeds <game folder> [-idle-gpu or -no-gpu] [world]...\n");
        return 2;
    }
    if (worlds.empty())
        worlds.assign(std::begin(kWorlds), std::end(kWorlds));
    std::printf("%zu worlds, up to a minute or so each; the frames a second they run at:\n", worlds.size());
    std::fflush(stdout);
    const DrawnBy by = option == "-no-gpu"     ? DrawnBy::kProcessor
                       : option == "-idle-gpu" ? DrawnBy::kIdleGpu
                                               : DrawnBy::kGpu;
    size_t atLeast30 = 0;
    size_t atLeast60 = 0;
    std::set<std::string> said;
    for (const char *world : worlds) {
        std::string error;
        const double speed = speedOf(argv[2], world, by, said, error);
        if (speed > 0)
            std::printf("%-25s %5.1f\n", world, speed);
        else
            std::printf("%-25s not measured: %s\n", world, error.c_str());
        std::fflush(stdout);
        atLeast30 += speed >= 30;
        atLeast60 += speed >= 60;
    }
    std::printf("of %zu worlds, at 1024 by 768: %zu at 30 frames a second or more, %zu at 60 or more\n", worlds.size(),
                atLeast30, atLeast60);
    return 0;
}

// Where the time goes in a few worlds, slow ones and a middling one, and
// how much of it is the GPU's: for a computer that's slower than it should be.
int cmdProfile(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool lithtech profile <game folder> [world]...\n");
        return 2;
    }
    std::vector<const char *> worlds(argv + 3, argv + argc);
    if (worlds.empty())
        worlds = {"NOMAD", "GALEASWRECKSUPPER", "AIRFIELD"};
    if (!tool::Sampler::supported())
        std::printf("the speeds only: where the time goes is for perf to say here\n");
    std::printf("the processor runs %u threads at once\n", std::thread::hardware_concurrency());
    std::set<std::string> said;
    for (const char *world : worlds) {
        std::string error;
        const double idle = speedOf(argv[2], world, DrawnBy::kIdleGpu, said, error);
        tool::Sampler sampler;
        const double speed = speedOf(argv[2], world, DrawnBy::kGpu, said, error, &sampler);
        std::printf("\n%s: %.1f frames a second, %.1f with a GPU that does nothing\n", world, speed, idle);
        if (speed == 0)
            std::printf("  not measured: %s\n", error.c_str());
        else if (tool::Sampler::supported())
            sampler.print();
        std::fflush(stdout);
    }
    return 0;
}

const Commands kCommands(
    "lithtech",
    {
        {"run",
         "<game folder> [-world name] [-set name=value]... [-save folder] [-shots folder] [-every frames] "
         "[-click frame@x,y]... [-key frame@key,frames]... [-look frame@x,y,frames]... [-play file or -] "
         "[-until frame] [-seconds seconds] [-limit instructions] [-fixed-clock instructions-per-ms] [-gpu] [-idle-gpu] "
         "[-present-late] [-speed frames] [-files] [-log] [-calls count] [-at address]... [-memory MB]",
         "run Lithtech.exe in the x86 emulator, at a world or from its menu, with scripted input, and say "
         "how far it gets: what nothing stands in for, the frames shown, where a failure was",
         cmdRun},
        {"speeds", "<game folder> [-idle-gpu or -no-gpu] [world]...",
         "the frames a second each world (or those named) runs at where it starts, drawn on the GPU at 1024 by 768: a few minutes; "
         "-idle-gpu times all but the GPU's work, -no-gpu draws on the processor",
         cmdSpeeds},
        {"profile", "<game folder> [world]...",
         "where the time goes in three worlds (or those named), by function (on Windows), and their speed with and without the "
         "GPU's work: about two minutes",
         cmdProfile},
    });

} // namespace
