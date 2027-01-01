// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool lithtech play: Mini Golf Master 2 played as the engine plays
// it (host/player.h), with no window: input given at frames chosen before,
// or written to a file as it goes, and the picture saved when asked.

#include "audio/mixer.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/lithtech/formats/config_file.h"
#include "engines/lithtech/host/game_process.h"
#include "engines/lithtech/host/player.h"
#include "image/image.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::lithtech;

using Clock = std::chrono::steady_clock;

constexpr const char *kUsage =
    "<game folder> [-save folder] [-seconds n] [-fixed-clock instructions-per-ms] [-commands file] [-wav file] "
    "[-files] [-messages] [-calls first last] [-shots folder every] [-shot frame file.tga] [-key frame name frames] "
    "[-move frame dx dy] [-click frame left|right frames] [-joystick] [-stick frame x% y% frames] "
    "[-pad frame button frames] [-bind context.action inputs] [-unlock] [-quit frame]";

// Something to do at a frame.
struct Step {
    enum class Kind { kShot, kKeyDown, kKeyUp, kMove, kButtonDown, kButtonUp, kStick, kPad, kQuit } kind = Kind::kShot;
    std::string file;
    uint32_t key = 0;
    MouseButton button = MouseButton::kLeft;
    int dx = 0;
    int dy = 0;
};

uint32_t keyCalled(const std::string &name) {
    static const std::map<std::string, uint32_t> kNames = {
        {"return", key::kReturn}, {"escape", key::kEscape}, {"space", key::kSpace},
        {"tab", key::kTab},       {"up", key::kUp},         {"down", key::kDown},
        {"left", key::kLeft},     {"right", key::kRight},   {"backspace", key::kBackspace}};
    if (const auto it = kNames.find(name); it != kNames.end())
        return it->second;
    if (name.size() > 1 && name[0] == 'f')
        return key::kF1 + uint32_t(std::atoi(name.c_str() + 1)) - 1;
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : key::kUnknown;
}

// Reads one input or shot from args at a, moving a past it, its frame
// counted from base. False if args[a] isn't one.
bool parseStep(const std::vector<std::string> &args, size_t &a, uint64_t base, std::multimap<uint64_t, Step> &steps) {
    const std::string arg = args[a];
    const auto has = [&](size_t n) { return a + n < args.size(); };
    if (!has(1))
        return false;
    const uint64_t at = base + std::strtoull(args[a + 1].c_str(), nullptr, 10);
    Step s;
    if (arg == "-shot" && has(2)) {
        s.file = args[a + 2];
        steps.emplace(at, s);
        a += 2;
    } else if (arg == "-key" && has(3)) {
        s.kind = Step::Kind::kKeyDown;
        s.key = keyCalled(args[a + 2]);
        steps.emplace(at, s);
        s.kind = Step::Kind::kKeyUp;
        steps.emplace(at + std::strtoull(args[a + 3].c_str(), nullptr, 10), s);
        a += 3;
    } else if (arg == "-click" && has(3)) {
        s.kind = Step::Kind::kButtonDown;
        s.button = args[a + 2] == "right" ? MouseButton::kRight : MouseButton::kLeft;
        steps.emplace(at, s);
        s.kind = Step::Kind::kButtonUp;
        steps.emplace(at + std::strtoull(args[a + 3].c_str(), nullptr, 10), s);
        a += 3;
    } else if (arg == "-move" && has(3)) {
        s.kind = Step::Kind::kMove;
        s.dx = std::atoi(args[a + 2].c_str());
        s.dy = std::atoi(args[a + 3].c_str());
        steps.emplace(at, s);
        a += 3;
    } else if (arg == "-stick" && has(4)) {
        s.kind = Step::Kind::kStick;
        s.dx = std::atoi(args[a + 2].c_str());
        s.dy = std::atoi(args[a + 3].c_str());
        steps.emplace(at, s);
        s.dx = s.dy = 0;
        steps.emplace(at + std::strtoull(args[a + 4].c_str(), nullptr, 10), s);
        a += 4;
    } else if (arg == "-pad" && has(3)) {
        s.kind = Step::Kind::kPad;
        s.key = 1u << std::strtoul(args[a + 2].c_str(), nullptr, 10); // a GamepadButton
        steps.emplace(at, s);
        s.key = 0;
        steps.emplace(at + std::strtoull(args[a + 3].c_str(), nullptr, 10), s);
        a += 3;
    } else if (arg == "-quit") {
        s.kind = Step::Kind::kQuit;
        steps.emplace(at, s);
        a += 1;
    } else {
        return false;
    }
    return true;
}

void saveShot(const std::string &file, const std::vector<uint32_t> &pixels, int width, int height) {
    image::Image picture;
    picture.w = width;
    picture.h = height;
    picture.rgba.resize(pixels.size() * 4);
    for (size_t i = 0; i < pixels.size(); ++i) {
        picture.rgba[i * 4] = uint8_t(pixels[i] >> 16);
        picture.rgba[i * 4 + 1] = uint8_t(pixels[i] >> 8);
        picture.rgba[i * 4 + 2] = uint8_t(pixels[i]);
        picture.rgba[i * 4 + 3] = 255;
    }
    if (!writeFile(file, image::encodeTga(picture)))
        std::fprintf(stderr, "can't write %s\n", file.c_str());
}

void give(Player &player, const Step &s) {
    if (s.kind == Step::Kind::kStick || s.kind == Step::Kind::kPad) {
        GamepadState pad;
        pad.buttons = s.kind == Step::Kind::kPad ? s.key : 0;
        pad.axes[0] = float(s.dx) / 100;
        pad.axes[1] = float(s.dy) / 100;
        player.gamepad(&pad);
        return;
    }
    Event ev;
    ev.key = s.key;
    ev.button = s.button;
    ev.moveX = float(s.dx);
    ev.moveY = float(s.dy);
    ev.type = s.kind == Step::Kind::kKeyDown      ? EventType::kKeyDown
              : s.kind == Step::Kind::kKeyUp      ? EventType::kKeyUp
              : s.kind == Step::Kind::kMove       ? EventType::kMouseMove
              : s.kind == Step::Kind::kButtonDown ? EventType::kMouseDown
                                                  : EventType::kMouseUp;
    player.input(ev);
}

// A 16-bit stereo WAVE file of the samples.
void saveWav(const std::string &file, const std::vector<int16_t> &samples, int rate) {
    std::vector<uint8_t> out;
    auto text = [&out](const char *s) { out.insert(out.end(), s, s + 4); };
    auto put = [&out](uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i)
            out.push_back(uint8_t(v >> (8 * i)));
    };
    const auto bytes = uint32_t(samples.size() * 2);
    text("RIFF"), put(36 + bytes, 4), text("WAVE"), text("fmt "), put(16, 4);
    put(1, 2), put(2, 2), put(uint32_t(rate), 4), put(uint32_t(rate) * 4, 4), put(4, 2), put(16, 2);
    text("data"), put(bytes, 4);
    for (const int16_t v : samples)
        put(uint16_t(v), 2);
    if (!writeFile(file, out))
        std::fprintf(stderr, "can't write %s\n", file.c_str());
}

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool lithtech play %s\n", kUsage);
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    std::string saveDir;
    std::string wavFile;
    std::string commandsFile;
    std::string shotsDir;
    uint64_t shotsEvery = 60;
    uint64_t instructionsPerMs = 0;
    double seconds = 60;
    bool files = false;
    bool messages = false;
    bool joystick = false;
    bool unlock = false;
    uint64_t callsFrom = 0; // the frames whose calls are listed
    uint64_t callsTo = 0;
    std::multimap<uint64_t, Step> steps;
    std::map<std::string, std::string> controls;
    const std::vector<std::string> args(argv, argv + argc);
    for (size_t a = 3; a < args.size(); ++a) {
        const std::string &arg = args[a];
        const bool more = a + 1 < args.size();
        if (arg == "-save" && more) {
            saveDir = args[++a];
        } else if (arg == "-wav" && more) {
            wavFile = args[++a];
        } else if (arg == "-commands" && more) {
            commandsFile = args[++a];
        } else if (arg == "-seconds" && more) {
            seconds = std::atof(args[++a].c_str());
        } else if (arg == "-fixed-clock" && more) {
            instructionsPerMs = std::max<uint64_t>(1, std::strtoull(args[++a].c_str(), nullptr, 0));
        } else if (arg == "-shots" && a + 2 < args.size()) {
            shotsDir = args[++a];
            shotsEvery = std::max<uint64_t>(1, std::strtoull(args[++a].c_str(), nullptr, 0));
        } else if (arg == "-files") {
            files = true;
        } else if (arg == "-joystick") {
            joystick = true;
        } else if (arg == "-unlock") {
            unlock = true;
        } else if (arg == "-bind" && a + 2 < args.size()) {
            // As Game Controls keeps them: play.putt "key:P;pad:GamepadFaceDown".
            controls["binding." + args[a + 1]] = args[a + 2];
            a += 2;
        } else if (arg == "-messages") {
            messages = true;
        } else if (arg == "-calls" && a + 2 < args.size()) {
            callsFrom = std::strtoull(args[++a].c_str(), nullptr, 0);
            callsTo = std::strtoull(args[++a].c_str(), nullptr, 0);
        } else if (!parseStep(args, a, 0, steps)) {
            std::fprintf(stderr, "unknown option %s\n", arg.c_str());
            return 2;
        }
    }
    if (!shotsDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(shotsDir, ec);
    }

    if (unlock)
        if (const Error err = unlockCourses(argv[2], saveDir, true)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }

    constexpr int kRate = 44100;
    audio::Mixer mixer(kRate);
    // The sound is mixed by the host's clock, so a run that repeats has none.
    auto player = std::make_unique<Player>(argv[2], saveDir, instructionsPerMs ? nullptr : &mixer);
    if (instructionsPerMs)
        player->setFixedClock(instructionsPerMs);
    std::atomic<uint64_t> frames{0};
    std::atomic<bool> quit{false};
    // -commands: a file whose lines, each of inputs as above, are taken as
    // they're written to it, their frames counted from then; so that what
    // to do next can be chosen from the shots, as a player would.
    std::FILE *commands = commandsFile.empty() ? nullptr : std::fopen(commandsFile.c_str(), "rb");
    std::string unread;
    auto takeCommands = [&](uint64_t now) {
        char buffer[4096];
        std::clearerr(commands);
        for (size_t got; (got = std::fread(buffer, 1, sizeof buffer, commands)) > 0;)
            unread.append(buffer, got);
        for (size_t end; (end = unread.find('\n')) != std::string::npos;) {
            std::vector<std::string> words;
            std::istringstream line(unread.substr(0, end));
            unread.erase(0, end + 1);
            for (std::string word; line >> word;)
                words.push_back(word);
            for (size_t a = 0; a < words.size(); ++a)
                if (!parseStep(words, a, now, steps)) {
                    std::fprintf(stderr, "unknown command %s\n", words[a].c_str());
                    break;
                }
        }
    };
    const auto start = Clock::now();
    const auto elapsed = [start] { return std::chrono::duration<double>(Clock::now() - start).count(); };
    player->setSetup([&, files, messages](GameProcess &game) {
        x86::Win32Process &p = game.process();
        if (files)
            p.fileOpened = [](const std::string &path, bool found) {
                std::printf("[file] %s%s\n", path.c_str(), found ? "" : " (not found)");
            };
        if (messages) {
            p.output = [](const std::string &text) { std::printf("[program] %s\n", text.c_str()); };
            p.exceptionRaised = [](const std::string &what) { std::printf("[exception] %s\n", what.c_str()); };
        }
        if (callsTo)
            game.cpu().nativeTrace = [&, &p = p](x86::Cpu &c, const std::string &name) {
                if (frames + 1 < callsFrom || frames + 1 > callsTo)
                    return;
                const auto *thread = p.currentThread();
                std::printf("[call] %llu thread %u %s from %08x (%x %x %x %x %x %x)\n",
                            (unsigned long long)frames.load() + 1, thread ? thread->id : 0, name.c_str(),
                            c.read32(c.reg[x86::Cpu::ESP]), c.arg(0), c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5));
            };
    });
    double speedFrom = 0;
    player->setOnFrame([&](uint64_t n, const std::vector<uint32_t> &pixels, int width, int height) {
        frames = n;
        if (!instructionsPerMs && n % 300 == 0) {
            const double now = elapsed();
            std::printf("frame %llu, %.1f s: %.0f a second, %d x %d\n", (unsigned long long)n, now,
                        300 / (now - speedFrom), width, height);
            speedFrom = now;
        }
        if (commands)
            takeCommands(n);
        if (!shotsDir.empty() && n % shotsEvery == 0) {
            char name[32];
            std::snprintf(name, sizeof name, "/frame_%06llu.tga", (unsigned long long)n);
            saveShot(shotsDir + name, pixels, width, height);
        }
        while (!steps.empty() && steps.begin()->first <= n) {
            const Step s = steps.begin()->second;
            steps.erase(steps.begin());
            if (s.kind == Step::Kind::kShot)
                saveShot(s.file, pixels, width, height);
            else if (s.kind == Step::Kind::kQuit)
                quit = true;
            else
                give(*player, s);
        }
    });
    player->setControls(controls);
    const GamepadState centred;
    if (joystick)
        player->gamepad(&centred);
    player->start();

    // A run that repeats prints the same each time, so not how long it took.
    const auto took = [instructionsPerMs](double now) {
        char text[32] = "";
        if (!instructionsPerMs)
            std::snprintf(text, sizeof text, "%.1f s, ", now);
        return std::string(text);
    };
    std::vector<int16_t> samples;
    size_t mixed = 0;
    uint64_t lastFrames = 0;
    double lastFrameAt = 0;
    double longest = 0; // between two frames
    int result = 0;
    while (true) {
        const double now = elapsed();
        if (!instructionsPerMs)
            if (const auto due = size_t(now * kRate); due > mixed) {
                samples.resize(due * 2);
                mixer.mix(samples.data() + mixed * 2, int(due - mixed));
                mixed = due;
            }
        if (frames != lastFrames) {
            lastFrames = frames;
            lastFrameAt = now;
        }
        longest = std::max(longest, now - lastFrameAt);
        std::string error;
        if (player->finished(error)) {
            std::printf("the game ended after %s%llu frames%s%s\n", took(now).c_str(),
                        (unsigned long long)frames.load(), error.empty() ? "" : ": ", error.c_str());
            result = error.empty() ? 0 : 1;
            break;
        }
        if (now >= seconds || quit) {
            std::printf("stopped after %s%llu frames\n", took(now).c_str(), (unsigned long long)frames.load());
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    // The program has frames still to show as it quits, which take commands.
    player.reset();
    if (!instructionsPerMs)
        std::printf("longest without a frame: %.1f s\n", longest);
    if (!wavFile.empty())
        saveWav(wavFile, samples, kRate);
    if (commands)
        std::fclose(commands);
    return result;
}

const reluva::tool::Commands
    kCommands("lithtech", {
                              {"play", "<game folder> [options]",
                               "play the game with no window, by a script (alone, it lists its options)", cmdPlay},
                          });

} // namespace
