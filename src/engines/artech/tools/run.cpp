// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's command for running Wheel3.exe in the x86 interpreter,
// without a window: how far it gets, what it draws, and what it asks for
// that nothing stands in for
// (docs/engines/artech/games/wof2003/systems/hosting.md).

#include "audio/mixer.h"
#include "audio/wav.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/artech/host/game_process.h"
#include "image/image.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva::tool;

constexpr const char *kUsage =
    "usage: reluva-tool artech run <game folder> <save folder> [-seconds N] [-frames <folder>]\n"
    "       [-every <seconds>] [-from <seconds>] [-calls N]\n"
    "       [-sound <file.wav>] [-click <seconds> <x> <y>]... [-key <seconds> <key>]...\n"
    "       [-hold <seconds> <key> <for seconds>]... [-type <seconds> <text>]...\n"
    "       [-fixed-clock <instructions a millisecond>]\n";

// Input given to the program at a time into the run.
struct Input {
    enum class Kind { kKeyDown, kKeyUp, kPointerHome, kButtonDown, kButtonUp };
    double at = 0;
    Kind kind = Kind::kKeyDown;
    int x = 0;
    int y = 0;
    uint32_t virtualKey = 0;
    uint32_t scanCode = 0;
};
// Between the steps of a click or a key: the game reads the mouse's and
// the keyboard's state as it goes, summing the moves in between, and
// would miss a press let go before it looks.
constexpr double kStep = 0.15;

// A key by its name: a letter, a digit, or escape, enter, space, up,
// down, left, right; its virtual-key code and scan code (set 1, a US
// keyboard's; 0x100 for an extended key, as Win32Process::key takes it).
bool namedKey(std::string name, Input &in) {
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char ch) { return char(std::tolower(ch)); });
    struct Named {
        const char *name;
        uint32_t vk;
        uint32_t scan;
    };
    static constexpr Named kNamed[] = {{"escape", 0x1b, 0x01}, {"enter", 0x0d, 0x1c}, {"space", 0x20, 0x39},
                                       {"up", 0x26, 0x148},    {"down", 0x28, 0x150}, {"left", 0x25, 0x14b},
                                       {"right", 0x27, 0x14d}};
    for (const Named &k : kNamed)
        if (name == k.name) {
            in.virtualKey = k.vk;
            in.scanCode = k.scan;
            return true;
        }
    if (name.size() != 1)
        return false;
    static const char *const kRows[] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
    static constexpr uint32_t kRowScan[] = {0x02, 0x10, 0x1e, 0x2c};
    for (size_t row = 0; row < 4; ++row)
        if (const char *at = std::strchr(kRows[row], name[0]); at && name[0]) {
            in.virtualKey = uint32_t(std::toupper(name[0]));
            in.scanCode = kRowScan[row] + uint32_t(at - kRows[row]);
            return true;
        }
    return false;
}

int cmdRun(int argc, char **argv) {
    if (argc < 4) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    double seconds = 30;
    std::filesystem::path frames;
    double every = 1; // seconds between the frames kept
    double from = 0;  // no frames kept before
    long calls = 0;
    std::filesystem::path soundFile;
    std::vector<Input> inputs;
    // -fixed-clock: the program's milliseconds are the instructions run
    // over this many, and each wait with every thread idle one more, so a
    // run repeats exactly (its threads change over by instructions too).
    uint64_t instructionsPerMs = 0;
    for (int i = 4; i < argc; ++i) {
        if (std::strcmp(argv[i], "-seconds") == 0 && i + 1 < argc) {
            seconds = std::atof(argv[++i]);
        } else if (std::strcmp(argv[i], "-frames") == 0 && i + 1 < argc) {
            frames = argv[++i];
        } else if (std::strcmp(argv[i], "-every") == 0 && i + 1 < argc) {
            every = std::max(0.05, std::atof(argv[++i]));
        } else if (std::strcmp(argv[i], "-from") == 0 && i + 1 < argc) {
            from = std::atof(argv[++i]);
        } else if (std::strcmp(argv[i], "-calls") == 0 && i + 1 < argc) {
            calls = std::atol(argv[++i]);
        } else if (std::strcmp(argv[i], "-fixed-clock") == 0 && i + 1 < argc) {
            instructionsPerMs = std::max<uint64_t>(1, std::strtoull(argv[++i], nullptr, 0));
        } else if (std::strcmp(argv[i], "-sound") == 0 && i + 1 < argc) {
            soundFile = argv[++i];
        } else if (std::strcmp(argv[i], "-click") == 0 && i + 3 < argc) {
            const double at = std::atof(argv[i + 1]);
            inputs.push_back({at - kStep, Input::Kind::kPointerHome});
            inputs.push_back({at, Input::Kind::kButtonDown, std::atoi(argv[i + 2]), std::atoi(argv[i + 3])});
            inputs.push_back({at + kStep, Input::Kind::kButtonUp});
            i += 3;
        } else if (Input press; std::strcmp(argv[i], "-key") == 0 && i + 2 < argc && namedKey(argv[i + 2], press)) {
            press.at = std::atof(argv[i + 1]);
            inputs.push_back(press);
            press.at += kStep;
            press.kind = Input::Kind::kKeyUp;
            inputs.push_back(press);
            i += 2;
        } else if (Input press; std::strcmp(argv[i], "-hold") == 0 && i + 3 < argc && namedKey(argv[i + 2], press)) {
            press.at = std::atof(argv[i + 1]);
            inputs.push_back(press);
            press.at += std::max(kStep, std::atof(argv[i + 3]));
            press.kind = Input::Kind::kKeyUp;
            inputs.push_back(press);
            i += 3;
        } else if (std::strcmp(argv[i], "-type") == 0 && i + 2 < argc) {
            // A key a little over the length of a press apart, a space for
            // " " (an answer's words).
            double at = std::atof(argv[i + 1]);
            for (const char *ch = argv[i + 2]; *ch; ++ch, at += 2 * kStep + 0.05) {
                Input key;
                if (!namedKey(*ch == ' ' ? "space" : std::string(1, *ch), key)) {
                    std::fprintf(stderr, "-type: no key for '%c'\n", *ch);
                    return 2;
                }
                key.at = at;
                inputs.push_back(key);
                key.at += kStep;
                key.kind = Input::Kind::kKeyUp;
                inputs.push_back(key);
            }
            i += 2;
        } else {
            std::fputs(kUsage, stderr);
            return 2;
        }
    }
    reluva::artech::GameProcess game(argv[2], argv[3]);
    auto &process = game.process();
    process.output = [](const std::string &text) { std::fputs(text.c_str(), stderr); };
    std::atomic<uint64_t> idleMs{0};
    if (instructionsPerMs) {
        process.milliseconds = [&game, &idleMs, instructionsPerMs] {
            return uint32_t(game.cpu().executed() / instructionsPerMs + idleMs);
        };
        // 1 October 2002, noon (UTC), when the game came out: its random
        // numbers are seeded by the time.
        process.fixedStartTime = 126779472000000000ull;
    }
    const auto start = std::chrono::steady_clock::now();
    const auto realSeconds = [&] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };
    // The run's time, by which input is given, frames kept and the run
    // ended: the program's clock with -fixed-clock.
    const auto elapsed = [&] { return instructionsPerMs ? process.milliseconds() / 1000.0 : realSeconds(); };
    uint64_t shown = 0;
    uint64_t saved = 0;
    double nextSave = 0;
    if (!frames.empty())
        std::filesystem::create_directories(frames);
    // The frames shown, one each `every` seconds at most, as PNGs: what it
    // got to.
    game.directX().presented = [&](const reluva::x86::DirectX::Frame &frame) {
        ++shown;
        if (frames.empty() || elapsed() < std::max(nextSave, from))
            return;
        nextSave = elapsed() + every;
        reluva::image::Image picture{frame.width, frame.height,
                                     std::vector<uint8_t>(size_t(frame.width) * frame.height * 4)};
        for (size_t i = 0; i < frame.pixels.size(); ++i) {
            const uint32_t argb = frame.pixels[i];
            uint8_t *rgba = picture.rgba.data() + i * 4;
            rgba[0] = uint8_t(argb >> 16);
            rgba[1] = uint8_t(argb >> 8);
            rgba[2] = uint8_t(argb);
            rgba[3] = 255;
        }
        // Named by the second it was shown at, to time input by; to the
        // tenth when kept more often.
        char name[32];
        if (every < 1)
            std::snprintf(name, sizeof(name), "%06.1f.png", elapsed());
        else
            std::snprintf(name, sizeof(name), "%04d.png", int(elapsed()));
        ++saved;
        reluva::writeFile(frames / name, reluva::image::encodePng(picture));
    };
    // The last calls to the stand-ins, with their first arguments and where
    // from, printed when the run stops: what led up to it. A call the same
    // as one of the last few is counted there instead, so a thread polling
    // doesn't push the rest out.
    struct Call {
        std::string line;
        uint64_t times = 1;
    };
    std::deque<Call> recent;
    constexpr size_t kFolded = 4;
    if (calls > 0)
        game.cpu().nativeTrace = [&](reluva::x86::Cpu &cpu, const std::string &name) {
            const uint32_t esp = cpu.reg[reluva::x86::Cpu::ESP];
            const auto word = [&](uint32_t at) { return cpu.valid(esp + at, 4) ? cpu.read32(esp + at) : 0u; };
            char line[256];
            std::snprintf(line, sizeof(line), "  %08x  %s(%08x, %08x, %08x, %08x)", word(0), name.c_str(), word(4),
                          word(8), word(12), word(16));
            for (size_t i = 0; i < std::min(kFolded, recent.size()); ++i) {
                Call &call = recent[recent.size() - 1 - i];
                if (call.line == line) {
                    ++call.times;
                    return;
                }
            }
            recent.push_back({line});
            if (recent.size() > size_t(calls))
                recent.pop_front();
        };
    // The card's mix, taken as time passes, at its own rate.
    constexpr int kSoundRate = 22050;
    std::vector<int16_t> sound;
    const std::shared_ptr<reluva::audio::OutputStream> card = soundFile.empty() ? nullptr : game.directSound().output();
    std::stable_sort(inputs.begin(), inputs.end(), [](const Input &a, const Input &b) { return a.at < b.at; });
    size_t nextInput = 0;
    const auto tick = [&] {
        const double now = elapsed();
        for (; nextInput < inputs.size() && inputs[nextInput].at <= now; ++nextInput) {
            const Input &in = inputs[nextInput];
            switch (in.kind) {
            case Input::Kind::kKeyDown:
            case Input::Kind::kKeyUp:
                process.key(in.virtualKey, in.scanCode, in.kind == Input::Kind::kKeyDown);
                break;
            case Input::Kind::kPointerHome:
                // The game keeps its own pointer from the mouse's movements
                // (0x44f892), held at 0, so a long move up and left puts it
                // in the corner, wherever SetCursorPos left the screen's.
                process.mouseMoveTo(process.cursorX - 10000, process.cursorY - 10000);
                process.cursorX = 0;
                process.cursorY = 0;
                break;
            case Input::Kind::kButtonDown:
                process.mouseMoveTo(in.x, in.y);
                process.mouseButton(0, true);
                break;
            case Input::Kind::kButtonUp:
                process.mouseButton(0, false);
                break;
            }
        }
        if (card) {
            // A tenth of a second at a time: the card resamples each read.
            const auto due = size_t(now * kSoundRate) * 2;
            if (due >= sound.size() + kSoundRate / 10 * 2) {
                const size_t first = sound.size();
                sound.resize(due);
                card->read(sound.data() + first, int((due - first) / 2), kSoundRate);
            }
        }
        if (now >= seconds)
            process.requestExit();
    };
    process.onSlice = [&](reluva::x86::Cpu &) { tick(); };
    process.idleTick = [&] {
        if (instructionsPerMs)
            ++idleMs;
        else
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        tick();
    };
    if (reluva::Error err = game.load()) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    uint32_t exitCode = 0;
    const reluva::Error err = game.run(exitCode);
    const double took = realSeconds();
    // The speed only on the host's clock: a fixed clock's runs leave it out
    // to repeat.
    if (instructionsPerMs)
        std::printf("ran %.1f s, %llu instructions, %llu frames shown\n", elapsed(),
                    static_cast<unsigned long long>(game.cpu().executed()), static_cast<unsigned long long>(shown));
    else
        std::printf("ran %.1f s, %llu instructions (%.1f million a second), %llu frames shown\n", took,
                    static_cast<unsigned long long>(game.cpu().executed()), double(game.cpu().executed()) / took / 1e6,
                    static_cast<unsigned long long>(shown));
    if (card) {
        reluva::audio::Sound mix;
        mix.rate = kSoundRate;
        mix.channels = 2;
        mix.samples = std::move(sound);
        int peak = 0;
        for (const int16_t v : mix.samples)
            peak = std::max(peak, std::abs(int(v)));
        reluva::writeFile(soundFile, reluva::audio::encodePcmWav(mix));
        std::printf("sound: %zu frames, peak %d\n", mix.frames(), peak);
    }
    if (!recent.empty()) {
        std::printf("the last %zu calls to stand-ins (returning to, name, arguments):\n", recent.size());
        for (const Call &call : recent) {
            if (call.times > 1)
                std::printf("%s x%llu\n", call.line.c_str(), static_cast<unsigned long long>(call.times));
            else
                std::printf("%s\n", call.line.c_str());
        }
    }
    if (err)
        std::printf("stopped: %s\n", err.message.c_str());
    else
        std::printf("ended, exit code %u\n", exitCode);
    return err ? 1 : 0;
}

const Commands kCommands(
    "artech",
    {
        {"run",
         "<game folder> <save folder> [-seconds N] [-frames <folder>] [-every <seconds>] [-from <seconds>] "
         "[-calls N] [-sound <file.wav>] [-click <s> <x> <y>]... [-key <s> <key>]... [-hold <s> <key> <for s>]... "
         "[-type <s> <text>]... [-fixed-clock <instructions a millisecond>]",
         "run Wheel3.exe in the x86 interpreter and say how far it gets", cmdRun},
    });

} // namespace
