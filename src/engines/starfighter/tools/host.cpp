// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Wars: Starfighter command for running the retail
// Europa.exe in the x86 emulator (docs/engines/starfighter/systems/running.md).

#include "audio/mixer.h"
#include "audio/wav.h"
#include "backends/graphics/sdl3/sdl_compute.h"
#include "common/events.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/starfighter/host/game_process.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using starfighter::GameProcess;

constexpr int kSoundRate = 44100;

// A key held for a while (-keys), or with -pad a controller's button or stick.
struct KeyPress {
    double at = 0; // seconds from the start
    double held = 0.2;
    uint32_t virtualKey = 0;
    uint32_t scanCode = 0;
    std::string pad; // the controller's, instead of a key: a name of kPadInputs
    bool down = false;
    bool up = false;
};

struct PadInput {
    int button = -1; // GamepadButton
    int axis = -1;   // of GamepadState::axes
    float value = 0;
};
const std::map<std::string, PadInput> kPadInputs = {
    {"pada", {kPadSouth, -1, 0}}, {"padb", {kPadEast, -1, 0}}, {"padstart", {kPadStart, -1, 0}},
    {"padleft", {-1, 0, -1}},     {"padright", {-1, 0, 1}},    {"padup", {-1, 1, -1}},
    {"paddown", {-1, 1, 1}},
};

// "<seconds>:<key>[:<seconds held>],..."; none if one can't be read.
std::optional<std::vector<KeyPress>> parseKeys(const std::string &text) {
    static const std::map<std::string, uint32_t> kNames = {
        {"esc", key::kEscape}, {"enter", key::kReturn}, {"space", key::kSpace}, {"up", key::kUp},
        {"down", key::kDown},  {"left", key::kLeft},    {"right", key::kRight}};
    std::vector<KeyPress> out;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find(',', at), text.size());
        const std::string item = text.substr(at, end - at);
        at = end + 1;
        KeyPress press;
        char name[16] = {};
        if (std::sscanf(item.c_str(), "%lf:%15[^:]:%lf", &press.at, name, &press.held) < 2)
            return std::nullopt;
        if (kPadInputs.count(name)) {
            press.pad = name;
            out.push_back(press);
            continue;
        }
        const auto named = kNames.find(name);
        const uint32_t code = named != kNames.end() ? named->second : name[1] ? 0 : uint32_t(uint8_t(name[0]));
        if (!code || !x86::windowsKey(code, press.virtualKey, press.scanCode))
            return std::nullopt;
        out.push_back(press);
    }
    return out;
}

bool writePicture(x86::DirectX::Frame frame, const starfighter::Picture &of, const std::filesystem::path &to) {
    of.average(frame.pixels, frame.width, frame.height);
    image::Image picture;
    picture.w = frame.width;
    picture.h = frame.height;
    picture.rgba.resize(frame.pixels.size() * 4);
    for (size_t i = 0; i < frame.pixels.size(); ++i) {
        const uint32_t argb = frame.pixels[i];
        picture.rgba[i * 4] = uint8_t(argb >> 16);
        picture.rgba[i * 4 + 1] = uint8_t(argb >> 8);
        picture.rgba[i * 4 + 2] = uint8_t(argb);
        picture.rgba[i * 4 + 3] = 255;
    }
    return writeFile(to, image::encodeTga(picture));
}

// The game's program in the emulator for so many seconds of this machine's
// time, with no window: how fast it runs, what it says and what it shows.
int cmdHost(int argc, char **argv) {
    const char *const usage =
        "usage: reluva-tool starfighter host <game folder> [-seconds N] [-size <width>x<height>] "
        "[-keys \"<seconds>:<key>[:<seconds held>],...\"] [-shots folder] [-every seconds] [-wav file] "
        "[-write folder] [-gpu] [-smooth] [-pad] [-files] [-registry]\n"
        "a key is a letter, a digit, esc, enter, space, up, down, left or right; with -pad, a controller connected, "
        "also pada, padb, padstart, or padup, paddown, padleft, padright for its left stick\n";
    if (argc < 3) {
        std::fputs(usage, stderr);
        return 2;
    }
    // A line at a time, as a long run is often stopped.
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    double seconds = 30;
    double every = 2;
    starfighter::Picture picture;
    std::vector<KeyPress> keys;
    std::filesystem::path shots;
    std::string wav;
    std::filesystem::path writable = std::filesystem::temp_directory_path() / "reluva-starfighter-host";
    bool listFiles = false;
    bool listRegistry = false;
    bool connectPad = false;
    bool gpu = false;
    for (int i = 3; i < argc; ++i) {
        const std::string option = argv[i];
        const bool more = i + 1 < argc;
        if (option == "-files") {
            listFiles = true;
        } else if (option == "-pad") {
            connectPad = true;
        } else if (option == "-gpu") {
            gpu = true;
        } else if (option == "-smooth") {
            picture.samples = 2;
        } else if (option == "-registry") {
            listRegistry = true;
        } else if (option == "-seconds" && more) {
            seconds = std::atof(argv[++i]);
        } else if (option == "-every" && more) {
            every = std::atof(argv[++i]);
        } else if (option == "-shots" && more) {
            shots = argv[++i];
        } else if (option == "-wav" && more) {
            wav = argv[++i];
        } else if (option == "-write" && more) {
            writable = argv[++i];
        } else if (option == "-size" && more &&
                   std::sscanf(argv[i + 1], "%dx%d", &picture.shown.width, &picture.shown.height) == 2) {
            ++i;
        } else if (option == "-keys" && more && parseKeys(argv[i + 1])) {
            keys = *parseKeys(argv[++i]);
        } else {
            std::fputs(usage, stderr);
            return 2;
        }
    }
    if (!shots.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(shots, ec);
    }

    GameProcess game(argv[2], writable, picture);
    x86::Win32Process &process = game.process();
    process.output = [](const std::string &text) { std::printf("[program] %s\n", text.c_str()); };
    process.messageBox = [](const std::string &caption, const std::string &text) {
        std::printf("[message box] %s: %s\n", caption.c_str(), text.c_str());
    };
    process.exceptionRaised = [](const std::string &what) { std::printf("[exception] %s\n", what.c_str()); };
    if (gpu) {
        gfx::setComputeFactory(makeSdlCompute);
        game.directX().drawThreads = x86::DirectX::DrawThreads::kGpu;
    }
    if (listFiles)
        process.fileOpened = [](const std::string &path, bool found) {
            std::printf("[file] %s%s\n", path.c_str(), found ? "" : "  (not found)");
        };
    if (listRegistry)
        process.registryWritten = [kept = process.registryWritten](const std::string &key, const std::string &name) {
            kept(key, name);
            std::printf("[registry] %s\\%s written\n", key.c_str(), name.c_str());
        };
    GamepadState pad;
    pad.name = "Test pad";
    if (connectPad)
        game.directInput().setGamepad(0, &pad);
    if (const Error err = game.load()) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    for (const std::string &name : process.missingImports())
        std::printf("not stood in for: %s\n", name.c_str());

    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [start] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };
    // Frames and slices come from the program's threads, each a host's.
    std::mutex mutex;
    uint64_t frames = 0;
    double nextShot = 0;
    game.directX().presented = [&](const x86::DirectX::Frame &frame) {
        const std::lock_guard<std::mutex> lock(mutex);
        ++frames;
        const double now = elapsed();
        if (shots.empty() || now < nextShot)
            return;
        nextShot = now + every;
        char name[32];
        std::snprintf(name, sizeof name, "%06.1f.tga", now);
        if (!writePicture(frame, picture, shots / name))
            std::fprintf(stderr, "Cannot write %s\n", name);
    };
    audio::Mixer mixer(kSoundRate);
    mixer.playOutput(game.directSound().output(), audio::SoundType::kEffects);
    audio::Sound heard;
    heard.rate = kSoundRate;
    heard.channels = 2;
    const auto hold = [&](const KeyPress &press, bool down) {
        if (press.pad.empty())
            return process.key(press.virtualKey, press.scanCode, down);
        const PadInput &input = kPadInputs.at(press.pad);
        if (input.axis >= 0)
            pad.axes[size_t(input.axis)] = down ? input.value : 0;
        else
            pad.buttons = down ? pad.buttons | 1u << input.button : pad.buttons & ~(1u << input.button);
        if (connectPad)
            game.directInput().setGamepad(0, &pad);
    };
    double lastReport = 0;
    uint64_t lastFrames = 0;
    uint64_t lastExecuted = 0;
    process.onSlice = [&](x86::Cpu &cpu) {
        const std::lock_guard<std::mutex> lock(mutex);
        const double now = elapsed();
        if (now >= seconds)
            process.requestExit();
        // The sound card plays on whatever the program does.
        const size_t due = size_t(now * kSoundRate);
        const size_t mixed = heard.samples.size() / 2;
        if (due > mixed + kSoundRate / 100) {
            heard.samples.resize(due * 2);
            mixer.mix(heard.samples.data() + mixed * 2, int(due - mixed));
        }
        for (KeyPress &press : keys) {
            if (!press.down && now >= press.at) {
                press.down = true;
                hold(press, true);
            }
            if (!press.up && now >= press.at + press.held) {
                press.up = true;
                hold(press, false);
            }
        }
        if (now - lastReport >= 5) {
            std::printf("[%3.0f s] %.1f frames a second, %.0f million instructions a second\n", now,
                        double(frames - lastFrames) / (now - lastReport),
                        double(cpu.executed() - lastExecuted) / 1e6 / (now - lastReport));
            lastReport = now;
            lastFrames = frames;
            lastExecuted = cpu.executed();
        }
    };
    uint32_t code = 0;
    const Error err = game.run(code);
    std::printf("ended after %.1f s and %llu frames: %s\n", elapsed(), static_cast<unsigned long long>(frames),
                err ? err.message.c_str() : ("exit code " + std::to_string(code)).c_str());
    if (err)
        std::printf("%s\n", process.describeThreads().c_str());
    if (!wav.empty() && !writeFile(wav, audio::encodePcmWav(heard)))
        std::fprintf(stderr, "Cannot write %s\n", wav.c_str());
    return err ? 1 : 0;
}

const Commands kCommands("starfighter",
                         {
                             {"host", "<game folder> [options]",
                              "run the game's own program in the x86 emulator, with no window (alone, for its options)",
                              cmdHost},
                         });

} // namespace
