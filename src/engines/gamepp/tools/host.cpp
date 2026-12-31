// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Game++ command for running the retail focom.exe in the x86
// emulator: how far it gets, and what it asks for that nothing stands in
// for (docs/engines/gamepp/systems/hosting.md).

#include "audio/mixer.h"
#include "common/events.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"
#include "engines/gamepp/host/game_process.h"
#include "engines/gamepp/host/script_commands.h"
#include "image/image.h"

#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace x86 = reluva::x86;
namespace key = reluva::key;

// A key by its name (esc, enter, f1...) or its character; 0 for none.
uint32_t keyNamed(const std::string &name) {
    static const std::map<std::string, uint32_t> kNames = {
        {"esc", key::kEscape}, {"enter", key::kReturn}, {"space", key::kSpace}, {"tab", key::kTab},
        {"up", key::kUp},      {"down", key::kDown},    {"left", key::kLeft},   {"right", key::kRight}};
    if (const auto it = kNames.find(name); it != kNames.end())
        return it->second;
    if (name.size() >= 2 && name[0] == 'f')
        if (const int n = std::atoi(name.c_str() + 1); n >= 1 && n <= 12)
            return key::kF1 + uint32_t(n - 1);
    return name.size() == 1 ? uint32_t(std::tolower(uint8_t(name[0]))) : 0;
}

void savePng(const std::filesystem::path &path, const x86::DirectX::Frame &f) {
    reluva::image::Image img;
    img.w = f.width;
    img.h = f.height;
    img.rgba.resize(size_t(img.w) * size_t(img.h) * 4);
    for (size_t i = 0; i < f.pixels.size() && i * 4 < img.rgba.size(); ++i) {
        const uint32_t p = f.pixels[i];
        img.rgba[i * 4] = uint8_t(p >> 16);
        img.rgba[i * 4 + 1] = uint8_t(p >> 8);
        img.rgba[i * 4 + 2] = uint8_t(p);
        img.rgba[i * 4 + 3] = 255;
    }
    reluva::writeFile(path, reluva::image::encodePng(img));
}

// What a player does, by a script: actions at their times, and those added
// to a file while the game runs.
class Hands {
public:
    explicit Hands(reluva::gamepp::GameProcess &game) : _game(game) {}

    // "<seconds>:<action>,..."; false if one can't be read.
    bool parse(const std::string &text) {
        std::istringstream items(text);
        for (std::string item; std::getline(items, item, ',');) {
            const size_t colon = item.find(':');
            if (colon == std::string::npos || !add(std::atof(item.c_str()), item.substr(colon + 1)))
                return false;
        }
        return true;
    }
    void follow(const std::string &file) { _file = file; }

    // Does what's due, `now` seconds into the run.
    void act(double now) {
        if (!_file.empty() && now >= _nextLook) {
            _nextLook = now + 0.05;
            std::ifstream in(_file);
            in.seekg(std::streamoff(_read));
            for (std::string line; std::getline(in, line) && !in.eof();) {
                _read = uint64_t(in.tellg());
                if (!line.empty() && !add(now, line))
                    std::printf("%.1f s: can't do: %s\n", now, line.c_str());
            }
        }
        while (!_due.empty() && _due.begin()->first <= now) {
            const std::string action = _due.begin()->second;
            _due.erase(_due.begin());
            perform(now, action);
        }
    }

private:
    // key; +key and -key (held, let go); click, rclick or move <x>x<y>; shot <file>.
    bool add(double at, const std::string &action) {
        const std::string word = action.substr(0, action.find(' '));
        const std::string rest = word.size() < action.size() ? action.substr(word.size() + 1) : "";
        int x = 0;
        int y = 0;
        const bool point = std::sscanf(rest.c_str(), "%dx%d", &x, &y) == 2;
        if ((word == "click" || word == "rclick") && point) {
            const std::string button = word == "click" ? "0" : "1";
            _due.emplace(at, "move " + rest);
            _due.emplace(at + 0.1, "button +" + button);
            _due.emplace(at + 0.2, "button -" + button);
        } else if ((word == "move" && point) || (word == "shot" && !rest.empty())) {
            _due.emplace(at, action);
        } else if (word.size() > 1 && (word[0] == '+' || word[0] == '-') && keyNamed(word.substr(1))) {
            _due.emplace(at, word);
        } else if (keyNamed(word)) {
            _due.emplace(at, "+" + word);
            _due.emplace(at + 0.1, "-" + word);
        } else {
            return false;
        }
        return true;
    }

    void perform(double now, const std::string &action) {
        x86::Win32Process &p = _game.process();
        const x86::DirectX::Frame &frame = _game.directX().frame();
        int x = 0;
        int y = 0;
        if (std::sscanf(action.c_str(), "move %dx%d", &x, &y) == 2) {
            p.mouseMoveTo(frame.x + x, frame.y + y);
        } else if (action.rfind("button ", 0) == 0) {
            p.mouseButton(action[8] - '0', action[7] == '+');
        } else if (action.rfind("shot ", 0) == 0) {
            if (frame.width > 0)
                savePng(action.substr(5), frame);
            std::printf("%.1f s: %s\n", now, action.c_str());
            std::fflush(stdout);
        } else {
            uint32_t virtualKey = 0;
            uint32_t scanCode = 0;
            if (x86::windowsKey(keyNamed(action.substr(1)), virtualKey, scanCode))
                p.key(virtualKey, scanCode, action[0] == '+');
        }
    }

    reluva::gamepp::GameProcess &_game;
    std::multimap<double, std::string> _due;
    std::string _file;
    uint64_t _read = 0;
    double _nextLook = 0;
};

int cmdHost(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool gamepp host <game folder> [-seconds N] [-write folder] [-png file] "
                             "[-files] [-calls] [-commands file] [-operators] [-frames N folder] "
                             "[-do \"s:action,...\"] [-follow file]\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    double seconds = 20;
    double framesEvery = 0;
    std::filesystem::path framesFolder;
    std::filesystem::path writable = std::filesystem::temp_directory_path() / "reluva-gamepp-host";
    std::string png;
    std::string script;
    std::string followed;
    std::string commandsFile;
    bool logOperators = false;
    bool listFiles = false;
    bool listCalls = false;
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-seconds" && i + 1 < argc)
            seconds = std::atof(argv[++i]);
        else if (a == "-write" && i + 1 < argc)
            writable = argv[++i];
        else if (a == "-png" && i + 1 < argc)
            png = argv[++i];
        else if (a == "-do" && i + 1 < argc)
            script = argv[++i];
        else if (a == "-follow" && i + 1 < argc)
            followed = argv[++i];
        else if (a == "-commands" && i + 1 < argc)
            commandsFile = argv[++i];
        else if (a == "-operators")
            logOperators = true;
        else if (a == "-files")
            listFiles = true;
        else if (a == "-calls")
            listCalls = true;
        else if (a == "-frames" && i + 2 < argc)
            framesEvery = std::atof(argv[++i]), framesFolder = argv[++i];
    }
    reluva::audio::Mixer mixer(22050);
    reluva::gamepp::GameProcess game(argv[2], writable, mixer);
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    Hands hands(game);
    if (!hands.parse(script)) {
        std::fprintf(stderr, "-do: \"<seconds>:<action>,...\", an action being a key (a letter, a digit, esc, enter, "
                             "space, tab, up, down, left, right, f1 to f12), +key or -key to hold it or let it go, "
                             "click, rclick or move <x>x<y>, or shot <file>\n");
        return 2;
    }
    hands.follow(followed);
    const auto start = std::chrono::steady_clock::now();
    auto elapsed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
    process.output = [&](const std::string &text) {
        std::printf("%.1f s: debug output: %s\n", elapsed(), text.c_str());
    };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("message box: %s: %s\n", caption.c_str(), text.c_str());
    };
    process.exceptionRaised = [&](const std::string &what) {
        std::printf("%.1f s: exception: %s\n", elapsed(), what.c_str());
    };
    process.registryWritten = [](const std::string &key, const std::string &name) {
        std::printf("registry written: %s\\%s\n", key.c_str(), name.c_str());
    };
    std::mutex mutex;
    process.fileOpened = [&](const std::string &path, bool found) {
        std::lock_guard<std::mutex> lock(mutex);
        if (listFiles)
            std::printf("%.1f s: opened: %s%s\n", elapsed(), path.c_str(), found ? "" : "  (not found)");
    };
    const Error loaded = game.load();
    for (const std::string &m : process.missingImports())
        std::printf("not stood in for: %s\n", m.c_str());
    if (loaded) {
        std::printf("%s\n", loaded.message.c_str());
        return 1;
    }
    reluva::gamepp::ScriptCommands commands(game);
    std::map<std::tuple<uint32_t, bool, uint32_t>, uint64_t> commandCalls; // by library, operator or not, number
    std::ofstream commandsLog;
    if (!commandsFile.empty()) {
        if (const reluva::Error e = commands.attach()) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            return 1;
        }
        commandsLog.open(commandsFile);
        commands.onCall = [&](x86::Cpu &c, const reluva::gamepp::ScriptCommands::Call &call) {
            ++commandCalls[{call.library, call.isOperator, call.number}];
            if (call.isOperator && !logOperators)
                return;
            char text[32];
            std::snprintf(text, sizeof text, "%.3f ", elapsed());
            commandsLog << text << call.object << " / " << call.section << " " << call.line
                        << (call.isOperator ? "   " : " ") << commands.name(call) << " (";
            for (uint32_t i = 0; i < std::min(call.words, 64u); ++i) {
                std::snprintf(text, sizeof text, i ? " %x" : "%x", c.read32(call.arguments + 4 * i));
                commandsLog << text;
            }
            commandsLog << ")\n";
        };
    }
    bool stopping = false;
    std::string threads;
    std::mutex tickMutex;
    auto tick = [&](x86::Cpu &c) {
        std::lock_guard<std::mutex> lock(tickMutex);
        const double now = elapsed();
        hands.act(now);
        if (now > seconds) {
            if (!std::exchange(stopping, true))
                threads = process.describeThreads();
            c.requestStop();
            process.requestExit();
        }
    };
    process.onSlice = tick;
    process.idleTick = [&] {
        tick(cpu);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    };
    std::map<std::string, uint64_t> called;
    std::deque<std::string> lastCalled;
    if (listCalls)
        cpu.nativeTrace = [&](x86::Cpu &, const std::string &name) {
            ++called[name];
            lastCalled.push_back(name);
            if (lastCalled.size() > 40)
                lastCalled.pop_front();
        };
    uint64_t frames = 0;
    double nextSaved = 0;
    if (framesEvery > 0)
        std::filesystem::create_directories(framesFolder);
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        ++frames;
        const double now = elapsed();
        if (framesEvery > 0 && now >= nextSaved && f.width > 0) {
            char name[32];
            std::snprintf(name, sizeof name, "%05d.png", int(now));
            savePng(framesFolder / name, f);
            nextSaved = now + framesEvery;
        }
    };
    uint32_t exitCode = 0;
    const Error err = game.run(exitCode);
    const double took = elapsed();
    for (const auto &[name, n] : called)
        std::printf("called: %s x%llu\n", name.c_str(), (unsigned long long)n);
    for (const std::string &name : lastCalled)
        std::printf("called last: %s\n", name.c_str());
    const x86::DirectX::Frame &frame = game.directX().frame();
    for (const auto &[id, library] : commands.libraries()) {
        std::printf("library: %x %s\n", id, library.name.c_str());
        for (const auto &[group, name] : library.groups)
            std::printf("group: %x %x %s\n", id, group, name.c_str());
        for (const bool isOperator : {false, true})
            for (const auto &[number, function] : isOperator ? library.operators : library.commands)
                std::printf("%s: %x %x %x x%llu %s\n", isOperator ? "operator" : "command", id, number,
                            function.address, (unsigned long long)commandCalls[{id, isOperator, number}],
                            function.name.c_str());
    }
    std::printf("frames shown: %llu, the last %dx%d\n", (unsigned long long)frames, frame.width, frame.height);
    if (!png.empty() && frame.width > 0)
        savePng(png, frame);
    if (err) {
        std::printf("stopped: %s\n", err.message.c_str());
        const auto &r = cpu.faultReg;
        std::printf("registers: eax %08x ecx %08x edx %08x ebx %08x esp %08x ebp %08x esi %08x edi %08x\n", r[0], r[1],
                    r[2], r[3], r[4], r[5], r[6], r[7]);
        std::printf("on the stack, into the program's code:");
        for (uint32_t i = 0, shown = 0; i < 1024 && shown < 16; ++i) {
            const uint32_t at = r[4] + i * 4;
            if (at + 4 > cpu.memory().size())
                break;
            const uint32_t v = cpu.read32(at);
            if (v >= 0x401000 && v < 0x7c3000) {
                std::printf(" %08x", v);
                ++shown;
            }
        }
    } else {
        std::printf("the program ended, exit code %u\n", exitCode);
    }
    std::printf("\n%s\n", (threads.empty() ? process.describeThreads() : threads).c_str());
    std::printf("%llu instructions in %.1f s (%.1f million a second)\n", (unsigned long long)cpu.executed(), took,
                took > 0 ? double(cpu.executed()) / took / 1e6 : 0.0);
    return err ? 1 : 0;
}

const Commands kCommands("gamepp", {
                                       {"host",
                                        "<game folder> [-seconds N] [-write folder] [-png file] [-files] [-calls] "
                                        "[-commands file] [-operators] [-frames N folder] [-do \"s:action,...\"] "
                                        "[-follow file]",
                                        "run the retail focom.exe in the x86 emulator: how far it gets", cmdHost},
                                   });

} // namespace
