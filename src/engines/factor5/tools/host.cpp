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
#include "devtools/tool.h"
#include "engines/factor5/detection.h"
#include "engines/factor5/host/game_process.h"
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
namespace factor5 = reluva::factor5;

constexpr const char *kKeysHelp =
    "-keys: \"<seconds>:<what>,...\", a <what> being:\n"
    "  a letter, a digit, f1 to f12, esc, enter, space, tab, backspace, ctrl, shift, up, down, left or right,\n"
    "  with /<seconds> after it to be held for;\n"
    "  click<x>x<y>, the mouse's left button, or move<x>x<y>;\n"
    "  with -pad, stick-x<value> or stick-y<value>, the left stick from -1 to 1, or pad-a or pad-b, held alike.\n";

// Something a player does at a moment of the run (-keys).
struct Input {
    enum class Kind { kKey, kClick, kMove, kStickX, kStickY, kButton };
    enum class Stage { kWaiting, kPointed, kDown, kDone };
    Kind kind = Kind::kKey;
    Stage stage = Stage::kWaiting;
    double at = 0;      // seconds from the start
    double held = 0.15; // seconds: a few of the game's frames
    uint32_t virtualKey = 0;
    uint32_t scanCode = 0;
    int x = 0; // on the screen
    int y = 0;
    float stick = 0;
    uint32_t button = 0; // GamepadButton
};

bool parseKey(const std::string &name, Input &input) {
    static const std::map<std::string, uint32_t> kNames = {
        {"esc", key::kEscape}, {"enter", key::kReturn},        {"space", key::kSpace}, {"tab", key::kTab},
        {"up", key::kUp},      {"down", key::kDown},           {"left", key::kLeft},   {"right", key::kRight},
        {"ctrl", key::kLCtrl}, {"backspace", key::kBackspace}, {"shift", key::kLShift}};
    uint32_t code = 0;
    if (const auto named = kNames.find(name); named != kNames.end())
        code = named->second;
    else if (name.size() == 1)
        code = uint8_t(name[0]);
    else if (const int f = name.size() > 1 && name[0] == 'f' ? std::atoi(name.c_str() + 1) : 0; f >= 1 && f <= 12)
        code = key::kF1 + uint32_t(f - 1);
    return code && x86::windowsKey(code, input.virtualKey, input.scanCode);
}

// The -keys argument; false if a part of it can't be read.
bool parseInputs(const std::string &text, std::vector<Input> &out) {
    using Kind = Input::Kind;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find(',', at), text.size());
        const std::string item = text.substr(at, end - at);
        at = end + 1;
        const size_t colon = item.find(':');
        if (colon == std::string::npos)
            return false;
        std::string what = item.substr(colon + 1);
        Input input;
        input.at = std::atof(item.c_str());
        if (const size_t slash = what.find('/'); slash != std::string::npos) {
            input.held = std::atof(what.c_str() + slash + 1);
            what.resize(slash);
        }
        if (std::sscanf(what.c_str(), "click%dx%d", &input.x, &input.y) == 2) {
            input.kind = Kind::kClick;
        } else if (std::sscanf(what.c_str(), "move%dx%d", &input.x, &input.y) == 2) {
            input.kind = Kind::kMove;
        } else if (what == "pad-a" || what == "pad-b") {
            input.kind = Kind::kButton;
            input.button = what == "pad-a" ? reluva::kPadSouth : reluva::kPadEast;
        } else if (std::sscanf(what.c_str(), "stick-x%f", &input.stick) == 1) {
            input.kind = Kind::kStickX;
        } else if (std::sscanf(what.c_str(), "stick-y%f", &input.stick) == 1) {
            input.kind = Kind::kStickY;
        } else if (!parseKey(what, input)) {
            return false;
        }
        out.push_back(input);
    }
    return true;
}

// Plays the inputs to the program as their moments come.
class Player {
public:
    Player(factor5::GameProcess &game, std::vector<Input> inputs, bool pad) : _game(game), _inputs(std::move(inputs)) {
        _pad.name = "Test pad";
        if (!pad)
            return;
        const x86::Joysticks::Device device = x86::Joysticks::fromGamepad(_pad);
        _game.joysticks().connect(0, &device);
        _game.directInput().setGamepad(0, &_pad);
    }

    void play(double now) {
        using Stage = Input::Stage;
        constexpr double kPointing = 0.15; // seconds, for the game to see where before the button's down
        for (Input &i : _inputs) {
            if (i.stage == Stage::kWaiting && now >= i.at) {
                if (i.kind == Input::Kind::kClick || i.kind == Input::Kind::kMove)
                    _game.process().mouseMoveTo(i.x, i.y);
                else
                    press(i, true);
                i.stage = i.kind == Input::Kind::kClick  ? Stage::kPointed
                          : i.kind == Input::Kind::kMove ? Stage::kDone
                                                         : Stage::kDown;
            } else if (i.stage == Stage::kPointed && now >= i.at + kPointing) {
                _game.process().mouseButton(0, true);
                i.at += kPointing;
                i.stage = Stage::kDown;
            } else if (i.stage == Stage::kDown && now >= i.at + i.held) {
                if (i.kind == Input::Kind::kClick)
                    _game.process().mouseButton(0, false);
                else
                    press(i, false);
                i.stage = Stage::kDone;
            }
        }
    }

private:
    void press(const Input &i, bool down) {
        switch (i.kind) {
        case Input::Kind::kStickX:
            _pad.axes[0] = down ? i.stick : 0;
            break;
        case Input::Kind::kStickY:
            _pad.axes[1] = down ? i.stick : 0;
            break;
        case Input::Kind::kButton:
            _pad.buttons = down ? _pad.buttons | 1u << i.button : _pad.buttons & ~(1u << i.button);
            break;
        default:
            _game.process().key(i.virtualKey, i.scanCode, down);
            return;
        }
        _game.joysticks().set(0, x86::Joysticks::stateOf(_pad));
        _game.directInput().setGamepad(0, &_pad);
    }

    factor5::GameProcess &_game;
    std::vector<Input> _inputs;
    reluva::GamepadState _pad;
};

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
    std::string cd;
    std::string args;
    std::string wav;
    std::vector<Input> inputs;
    double seconds = 20;
    double framesEvery = 0;
    bool listFiles = false;
    bool log = false;
    bool pad = false;
};

bool parseOptions(int argc, char **argv, Options &out) {
    if (argc < 3) {
        std::fprintf(stderr,
                     "usage: reluva-tool factor5 host <install> [-seconds N] [-args \"...\"] [-cd folder] [-files] "
                     "[-log] [-pad] [-keys \"s:key,...\"] [-frames N folder] [-wav file] [-write folder]\n");
        return false;
    }
    out.install = argv[2];
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-files") {
            out.listFiles = true;
        } else if (a == "-log") {
            out.log = true;
        } else if (a == "-pad") {
            out.pad = true;
        } else if (i + 1 >= argc) {
            std::fprintf(stderr, "%s: not known, or without its value\n", a.c_str());
            return false;
        } else if (a == "-seconds") {
            out.seconds = std::atof(argv[++i]);
        } else if (a == "-args") {
            out.args = argv[++i];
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
            if (!parseInputs(argv[++i], out.inputs)) {
                std::fputs(kKeysHelp, stderr);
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
    factor5::GameProcess game(options.install, cdData, options.writable, options.args);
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
    if (options.log && !game.followLog([](const std::string &line) { std::printf("log: %s", line.c_str()); }))
        std::printf("-log: not the release whose log is known\n");
    Player player(game, options.inputs, options.pad);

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
    const auto tick = [&](x86::Cpu &c) {
        std::lock_guard<std::mutex> lock(mutex);
        const double now = elapsed();
        player.play(now);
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
    uint64_t frames = 0;
    uint64_t framesSaid = 0;
    double said = 0;
    double nextSaved = 0;
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        ++frames;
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

const Commands
    kCommands("factor5",
              {
                  {"host",
                   "<install> [-seconds N] [-args \"...\"] [-cd folder] [-files] [-log] [-pad] [-keys \"s:key,...\"] "
                   "[-frames N folder] [-wav file] [-write folder]",
                   "run Rogue Squadron 3D's program in the x86 emulator: how far it gets", cmdHost},
              });

} // namespace
