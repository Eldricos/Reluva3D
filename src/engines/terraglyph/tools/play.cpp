// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's TerraGlyph command that plays the game as reluva does, on
// a System with no window, for a time, with keys and clicks at given
// moments or read from a file as it's written
// (docs/engines/terraglyph/systems/running.md).

#include "common/events.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "audio/wav.h"
#include "engines/registry.h"
#include "engines/terraglyph/host/game_process.h"
#include "engines/terraglyph/host/player.h"
#include "image/image.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace {

using namespace reluva;

const std::map<std::string, uint32_t> kKeyNames = {
    {"space", key::kSpace}, {"return", key::kReturn}, {"escape", key::kEscape}, {"delete", key::kDelete},
    {"up", key::kUp},       {"down", key::kDown},     {"left", key::kLeft},     {"right", key::kRight}};

// A key named, "f1" to "f12" among them, or else the key of its first letter.
uint32_t keyCode(const std::string &name) {
    const auto found = kKeyNames.find(name);
    if (found != kKeyNames.end())
        return found->second;
    if (name.size() >= 2 && name[0] == 'f' && std::isdigit(uint8_t(name[1]))) {
        const int n = std::atoi(name.c_str() + 1);
        if (n >= 1 && n <= 12)
            return key::kF1 + uint32_t(n - 1);
    }
    return uint32_t(uint8_t(name.empty() ? 0 : name[0]));
}

// The headless System on the real clock, as the game's own is, since its
// threads go on by themselves; events at given times, and a screen a
// second written as a TGA.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    std::filesystem::path shots;
    uint64_t shotEveryMs = 1000;
    // Lines read as they're added: "click x,y", "down x,y", "up x,y",
    // "move x,y", "key name",
    // "log on", "log some" (leaving out what every frame calls), "log off",
    // "threads", "at address [register]", "at off" or "quit".
    std::filesystem::path inputFile;
    uint64_t quitAt = 0;
    // The stand-ins called, printed while it's on; the threads' state,
    // printed when asked, from the program's own thread.
    std::atomic<bool> logging{false};
    std::atomic<bool> loggingSome{false};
    std::atomic<bool> threadsAsked{false};
    // "at": where to print the registers, and which one's words besides
    // (-1 for none); 0 for nowhere.
    std::atomic<uint32_t> at{0};
    std::atomic<int> atRegister{-1};

    // A click: a move there, the press, and its release a tenth of a second on.
    void click(uint64_t ms, int x, int y, MouseButton button = MouseButton::kLeft) {
        Event e;
        e.button = button;
        e.mouseX = x;
        e.mouseY = y;
        e.type = EventType::kMouseMove;
        add(ms, e);
        e.type = EventType::kMouseDown;
        e.clicks = 1;
        add(ms, e);
        e.type = EventType::kMouseUp;
        e.clicks = 0;
        add(ms + 100, e);
    }
    void press(uint64_t ms, uint32_t code) {
        Event e;
        e.key = code;
        e.type = EventType::kKeyDown;
        add(ms, e);
        e.type = EventType::kKeyUp;
        add(ms + 100, e);
    }

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        if (shots.empty() || getMillis() / shotEveryMs == _lastShot)
            return;
        _lastShot = getMillis() / shotEveryMs;
        image::Image picture;
        picture.w = s.w;
        picture.h = s.h;
        picture.rgba = s.pixels;
        char name[32];
        std::snprintf(name, sizeof name, "%06llu.tga", static_cast<unsigned long long>(getMillis()));
        writeFile(shots / name, image::encodeTga(picture));
    }
    bool pollEvent(Event &ev) override {
        readInputFile();
        if (_next < inputs.size() && inputs[_next].at <= getMillis()) {
            ev = inputs[_next++].event;
            return true;
        }
        if (!_quit && getMillis() >= quitAt) {
            _quit = true;
            ev.type = EventType::kQuit;
            return true;
        }
        return false;
    }
    // Not the sleeps asked for added up, which fall behind the real time
    // by however long the work between them takes: by about 6% in a film.
    uint64_t getMillis() const override {
        return uint64_t(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - _start).count());
    }
    void delayMillis(uint32_t ms) override { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

    // With -wav, the sound is mixed by the real clock, as a device would
    // take it, and written as it's made, the file's header again at the
    // end. It starts with silence until the sound does, so that a moment
    // in it is the same as in the screens' names.
    std::filesystem::path wavFile;
    Error startAudio(AudioCallback callback) override {
        if (wavFile.empty())
            return HeadlessSystem::startAudio(std::move(callback));
        auto out = std::make_shared<std::ofstream>(wavFile, std::ios::binary);
        if (!*out)
            return Error::fail("can't write " + wavFile.string());
        const std::vector<uint8_t> header = audio::pcmWavHeader(2, audioRate(), 0);
        out->write(reinterpret_cast<const char *>(header.data()), std::streamsize(header.size()));
        _audioOn = true;
        _audio = std::thread([this, callback = std::move(callback), out] {
            const int rate = audioRate();
            uint64_t frames = getMillis() * uint64_t(rate) / 1000;
            std::vector<int16_t> mixed(size_t(frames) * 2);
            bool silence = true;
            while (_audioOn) {
                if (!silence) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    const auto due = int64_t(getMillis() * uint64_t(rate) / 1000) - int64_t(frames);
                    if (due <= 0)
                        continue;
                    mixed.resize(size_t(due) * 2);
                    callback(mixed.data(), int(due));
                    frames += uint64_t(due);
                }
                silence = false;
                // Little-endian, as WAV files are.
                std::vector<uint8_t> bytes(mixed.size() * 2);
                for (size_t i = 0; i < mixed.size(); ++i) {
                    bytes[2 * i] = uint8_t(uint16_t(mixed[i]));
                    bytes[2 * i + 1] = uint8_t(uint16_t(mixed[i]) >> 8);
                }
                out->write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
            }
            const std::vector<uint8_t> done = audio::pcmWavHeader(2, rate, size_t(frames) * 2);
            out->seekp(0);
            out->write(reinterpret_cast<const char *>(done.data()), std::streamsize(done.size()));
        });
        return {};
    }
    void stopAudio() override {
        _audioOn = false;
        if (_audio.joinable())
            _audio.join();
    }
    ~PlayingSystem() override { stopAudio(); }

private:
    // Kept in time order from _next on, as they're added while it runs.
    void add(uint64_t ms, const Event &e) {
        auto at = inputs.begin() + std::ptrdiff_t(_next);
        while (at != inputs.end() && at->at <= ms)
            ++at;
        inputs.insert(at, {ms, e});
    }
    // Each whole line added since last read, every tenth of a second.
    void readInputFile() {
        if (inputFile.empty() || getMillis() < _nextRead)
            return;
        _nextRead = getMillis() + 100;
        std::ifstream in(inputFile, std::ios::binary);
        if (!in || !in.seekg(std::streamoff(_inputRead)))
            return;
        std::string line;
        while (std::getline(in, line)) {
            if (in.eof())
                break; // not yet ended
            _inputRead += line.size() + 1;
            char word[16] = {};
            char name[16] = {};
            int x = 0;
            int y = 0;
            if (std::sscanf(line.c_str(), "click %d,%d", &x, &y) == 2) {
                click(getMillis(), x, y);
            } else if (std::sscanf(line.c_str(), "rclick %d,%d", &x, &y) == 2) {
                click(getMillis(), x, y, MouseButton::kRight);
            } else if (std::sscanf(line.c_str(), "down %d,%d", &x, &y) == 2 ||
                       std::sscanf(line.c_str(), "up %d,%d", &x, &y) == 2) {
                // Apart, so that a drag can be made of moves between them.
                Event e;
                e.button = MouseButton::kLeft;
                e.mouseX = x;
                e.mouseY = y;
                e.type = line[0] == 'd' ? EventType::kMouseDown : EventType::kMouseUp;
                e.clicks = line[0] == 'd' ? 1 : 0;
                add(getMillis(), e);
            } else if (std::sscanf(line.c_str(), "move %d,%d", &x, &y) == 2) {
                Event e;
                e.type = EventType::kMouseMove;
                e.mouseX = x;
                e.mouseY = y;
                add(getMillis(), e);
            } else if (std::sscanf(line.c_str(), "key %15s", name) == 1) {
                press(getMillis(), keyCode(name));
            } else if (line == "log on" || line == "log some" || line == "log off") {
                loggingSome = line == "log some";
                logging = line != "log off";
            } else if (line == "threads") {
                threadsAsked = true;
            } else if (line == "at off") {
                at = 0;
            } else if (line.rfind("at ", 0) == 0) {
                unsigned address = 0;
                char reg[8] = {};
                const int n = std::sscanf(line.c_str(), "at %x %7s", &address, reg);
                static const char *const kRegisters[] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
                int which = -1;
                for (int r = 0; n == 2 && r < 8; ++r)
                    if (std::string(reg) == kRegisters[r])
                        which = r;
                atRegister = which;
                at = n >= 1 ? address : 0;
            } else if (std::sscanf(line.c_str(), "%15s", word) == 1 && std::string(word) == "quit") {
                quitAt = getMillis();
            }
            std::printf("[input] %s at %.1f s\n", line.c_str(), double(getMillis()) / 1000);
            std::fflush(stdout);
        }
    }

    size_t _next = 0;
    size_t _inputRead = 0;
    uint64_t _nextRead = 0;
    uint64_t _lastShot = ~uint64_t(0);
    bool _quit = false;
    std::atomic<bool> _audioOn{false};
    std::thread _audio;
    const std::chrono::steady_clock::time_point _start = std::chrono::steady_clock::now();
};

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool terraglyph play <game folder> [-for seconds] [-save folder] "
            "[-shots folder] [-every ms] [-click seconds@x,y]... [-key seconds@key]... [-input file] [-wav file] [-trace]\n");
        return 2;
    }
    PlayingSystem sys;
    double seconds = 60;
    bool trace = false;
    GameTarget target;
    target.engineId = "terraglyph";
    target.gameId = "phantom";
    target.description = "Scooby-Doo! Phantom of the Knight";
    target.path = argv[2];
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-trace") {
            trace = true;
            continue;
        }
        if (a + 1 >= argc)
            break;
        const char *value = argv[++a];
        if (arg == "-for") {
            seconds = std::atof(value);
        } else if (arg == "-save") {
            target.savePath = value;
        } else if (arg == "-shots") {
            sys.shots = value;
            std::error_code ec;
            std::filesystem::create_directories(sys.shots, ec);
        } else if (arg == "-click") {
            double at = 0;
            int x = 0;
            int y = 0;
            if (std::sscanf(value, "%lf@%d,%d", &at, &x, &y) == 3)
                sys.click(uint64_t(at * 1000), x, y);
        } else if (arg == "-key") {
            double at = 0;
            char name[16] = {};
            if (std::sscanf(value, "%lf@%15s", &at, name) == 2)
                sys.press(uint64_t(at * 1000), keyCode(name));
        } else if (arg == "-input") {
            sys.inputFile = value;
        } else if (arg == "-every") {
            sys.shotEveryMs = std::max<uint64_t>(1, std::strtoull(value, nullptr, 10));
        } else if (arg == "-wav") {
            sys.wavFile = value;
        }
    }
    sys.quitAt = uint64_t(seconds * 1000);
    // The program's threads each run on a host thread, so the log is taken
    // in turn; repeats are counted.
    std::mutex logMutex;
    std::string last;
    unsigned repeats = 0;
    terraglyph::Player::setProcessHook([&](terraglyph::GameProcess &game) {
        x86::Win32Process *process = &game.process();
        // At the start of a block (a function's, a jump's target) only; it
        // slows every jump, so only with -trace.
        if (trace)
            game.cpu().transferTrace = [&, process](x86::Cpu &c, uint32_t) {
                if (!sys.at || c.eip != sys.at)
                    return;
                std::lock_guard<std::mutex> lock(logMutex);
                const x86::Win32Process::Thread *t = process->currentThread();
                std::printf("[at] %08x, thread %u:", c.eip, t ? t->id : 0);
                static const char *const kRegisters[] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
                for (int r = 0; r < 8; ++r)
                    std::printf(" %s=%08x", kRegisters[r], c.reg[r]);
                std::printf("\n");
                const int r = sys.atRegister;
                if (r >= 0 && c.valid(c.reg[r], 48 * 4))
                    for (uint32_t i = 0; i < 48; ++i)
                        std::printf("%s+%02x=%08x%s", i % 8 ? " " : "  ", i * 4, c.read32(c.reg[r] + i * 4),
                                    i % 8 == 7 ? "\n" : "");
                std::fflush(stdout);
            };
        game.cpu().nativeTrace = [&, process](x86::Cpu &c, const std::string &name) {
            if (sys.threadsAsked.exchange(false))
                std::printf("%s", process->describeThreads().c_str());
            if (!sys.logging)
                return;
            // What the program's loop calls each time round, or each frame.
            static const std::set<std::string> kEveryFrame = {
                "WINMM.dll!timeGetTime",        "USER32.dll!PeekMessageA",    "KERNEL32.dll!GlobalAlloc",
                "KERNEL32.dll!GlobalFree",      "KERNEL32.dll!GlobalSize",    "USER32.dll!GetAsyncKeyState",
                "USER32.dll!GetKeyboardLayout", "IMM32.dll!ImmIsIME",         "IDirectInputDevice7A::GetDeviceState",
                "IDirectDrawSurface::Lock",     "IDirectDrawSurface::Unlock", "IDirectDrawSurface::Flip",
                "KERNEL32.dll!TlsGetValue",     "KERNEL32.dll!GetLastError",  "KERNEL32.dll!SetLastError",
            };
            if (sys.loggingSome && kEveryFrame.count(name))
                return;
            std::lock_guard<std::mutex> lock(logMutex);
            if (name == last) {
                repeats++;
                return;
            }
            if (repeats > 1)
                std::printf("  (x%u)\n", repeats);
            const x86::Win32Process::Thread *t = process->currentThread();
            // Where it's called from: the return address, on the stack's top.
            const uint32_t esp = c.reg[x86::Cpu::ESP];
            std::printf("[call] %u %s <- %08x\n", t ? t->id : 0, name.c_str(), c.valid(esp, 4) ? c.read32(esp) : 0);
            last = name;
            repeats = 1;
        };
    });
    const MetaEngine *engine = findEngine("terraglyph");
    if (!engine)
        return 1;
    auto game = engine->create(sys, target);
    const Error e = game->run();
    terraglyph::Player::setProcessHook(nullptr);
    std::printf("%d screens shown in %.1f s%s%s\n", sys.frames(), double(sys.getMillis()) / 1000, e ? ": " : "",
                e ? e.message.c_str() : "");
    return e ? 1 : 0;
}

const reluva::tool::Commands kCommands(
    "terraglyph",
    {
        {"play",
         "<game folder> [-for seconds] [-save folder] [-shots folder] [-every ms] [-click seconds@x,y]... "
         "[-key seconds@key]... [-input file] [-wav file] [-trace]",
         "play the game as reluva does, with no window, for a time (60 s), with clicks and keys at given "
         "moments or read from a file as lines are added to it, writing a screen a second (or every -every ms)",
         cmdPlay},
    });

} // namespace
