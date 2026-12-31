// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool hasbroclassic play: the game played as the engine plays it
// (host/player.h), with no window: input given by the clock, and the
// picture saved when asked.

#include "audio/mixer.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/hasbroclassic/game/saved_games.h"
#include "engines/hasbroclassic/host/game_process.h"
#include "engines/hasbroclassic/host/player.h"
#include "image/image.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::hasbroclassic;

// Something to do this many seconds after the start.
struct Step {
    double at = 0;
    enum class Kind { kShot, kMove, kPress, kRelease, kKeyDown, kKeyUp } kind = Kind::kShot;
    std::string file; // a shot's
    int x = 0;
    int y = 0;
    uint32_t key = 0;
};

constexpr double kHeld = 0.1; // seconds a button or key is held, as a hand would

void writeShot(const std::vector<uint32_t> &pixels, const std::string &file) {
    image::Image picture;
    picture.w = Player::kWidth;
    picture.h = Player::kHeight;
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

void doStep(Player &player, const Step &step, const std::vector<uint32_t> &picture) {
    if (step.kind == Step::Kind::kShot) {
        writeShot(picture, step.file);
        return;
    }
    Event ev;
    ev.mouseX = step.x;
    ev.mouseY = step.y;
    ev.button = MouseButton::kLeft;
    ev.key = step.key;
    ev.type = step.kind == Step::Kind::kMove      ? EventType::kMouseMove
              : step.kind == Step::Kind::kPress   ? EventType::kMouseDown
              : step.kind == Step::Kind::kRelease ? EventType::kMouseUp
              : step.kind == Step::Kind::kKeyDown ? EventType::kKeyDown
                                                  : EventType::kKeyUp;
    player.input(ev);
}

// A key held from `at`, with Shift for a capital.
void addKey(std::vector<Step> &steps, double at, uint32_t key, bool shift) {
    if (shift)
        steps.push_back({at, Step::Kind::kKeyDown, {}, 0, 0, key::kLShift});
    steps.push_back({at, Step::Kind::kKeyDown, {}, 0, 0, key});
    steps.push_back({at + kHeld, Step::Kind::kKeyUp, {}, 0, 0, key});
    if (shift)
        steps.push_back({at + kHeld, Step::Kind::kKeyUp, {}, 0, 0, key::kLShift});
}

// Reads one input or shot from args at `a`, moving it past; false if it isn't one.
bool parseStep(const std::vector<std::string> &args, size_t &a, std::vector<Step> &steps) {
    const std::string &arg = args[a];
    const auto number = [&args, a](size_t i) { return std::atoi(args[a + i].c_str()); };
    if (a + 2 >= args.size())
        return false;
    const double at = std::atof(args[a + 1].c_str());
    if (arg == "-shot") {
        steps.push_back({at, Step::Kind::kShot, args[a + 2]});
    } else if (arg == "-type") {
        double next = at;
        for (const char c : args[a + 2]) {
            // Printable keys are their lower-case ASCII (common/events.h).
            const bool capital = c >= 'A' && c <= 'Z';
            addKey(steps, next, uint32_t(capital ? c - 'A' + 'a' : c), capital);
            next += 2 * kHeld;
        }
    } else if (arg == "-key") {
        static const std::map<std::string, uint32_t> kKeys = {
            {"return", key::kReturn}, {"escape", key::kEscape}, {"backspace", key::kBackspace}, {"f1", key::kF1}};
        const auto key = kKeys.find(args[a + 2]);
        if (key == kKeys.end())
            return false;
        addKey(steps, at, key->second, false);
    } else if ((arg == "-click" || arg == "-move") && a + 3 < args.size()) {
        steps.push_back({at, Step::Kind::kMove, {}, number(2), number(3)});
        if (arg == "-click") {
            steps.push_back({at, Step::Kind::kPress, {}, number(2), number(3)});
            steps.push_back({at + kHeld, Step::Kind::kRelease, {}, number(2), number(3)});
        }
        ++a;
    } else {
        return false;
    }
    a += 2;
    return true;
}

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr,
                     "usage: reluva-tool hasbroclassic play <game folder> ... (reluva-tool help hasbroclassic)\n");
        return 2;
    }
    std::string saveDir;
    double seconds = 60;
    uint64_t instructionsPerMs = 0;
    bool withCd = true;
    bool skipMovies = false;
    std::string resume;
    bool log = false;
    bool sound = false;
    std::vector<Step> steps;
    const std::vector<std::string> args(argv, argv + argc);
    for (size_t a = 3; a < args.size(); ++a) {
        const std::string &arg = args[a];
        const bool more = a + 1 < args.size();
        if (arg == "-save" && more) {
            saveDir = args[++a];
        } else if (arg == "-for" && more) {
            seconds = std::atof(args[++a].c_str());
        } else if (arg == "-fixed-clock" && more) {
            instructionsPerMs = std::max<uint64_t>(1, std::strtoull(args[++a].c_str(), nullptr, 0));
        } else if (arg == "-no-cd") {
            withCd = false;
        } else if (arg == "-skip-movies") {
            skipMovies = true;
        } else if (arg == "-resume" && more) {
            resume = args[++a];
        } else if (arg == "-log") {
            log = true;
        } else if (arg == "-sound") {
            sound = true;
        } else if (!parseStep(args, a, steps)) {
            std::fprintf(stderr, "unknown option %s\n", arg.c_str());
            return 2;
        }
    }
    // The program would write its players and saved games among the game's own files.
    if (saveDir.empty()) {
        std::fprintf(stderr, "say where it's to save, with -save\n");
        return 2;
    }
    std::stable_sort(steps.begin(), steps.end(), [](const Step &a, const Step &b) { return a.at < b.at; });

    constexpr int kRate = 44100;
    audio::Mixer mixer(kRate);
    // Mixed by the host's clock, so not in a run that's to repeat.
    Player player(args[2], saveDir, instructionsPerMs ? nullptr : &mixer);
    if (!withCd)
        player.setWithoutCd();
    if (skipMovies)
        player.setSkipOpeningMovies();
    if (!resume.empty()) {
        SavedGame save;
        int number = -1;
        if (Error e = openSavedGame(args[2], saveDir, resume, save, number)) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            return 1;
        }
        player.setSavedGame(std::move(save), number);
    }
    std::atomic<uint64_t> turns{0};
    player.setSetup([log, &turns](GameProcess &game) {
        // Its main loop looks for a message once a turn.
        game.cpu().nativeTrace = [&turns](x86::Cpu &, const std::string &name) {
            if (name == "USER32.dll!PeekMessageA")
                ++turns;
        };
        if (!log)
            return;
        game.process().fileOpened = [](const std::string &path, bool found) {
            std::printf("[file] %s%s\n", path.c_str(), found ? "" : " (not found)");
        };
        game.process().messageBox = [](const std::string &caption, const std::string &text) {
            std::printf("[message box] %s: %s\n", caption.c_str(), text.c_str());
        };
        game.process().output = [](const std::string &text) { std::printf("[program] %s\n", text.c_str()); };
    });
    size_t next = 0;
    auto doSteps = [&](double now, const std::vector<uint32_t> &picture) {
        for (; next < steps.size() && now >= steps[next].at; ++next)
            doStep(player, steps[next], picture);
    };
    std::atomic<uint32_t> programMs{0};
    if (instructionsPerMs) {
        // On the program's clock, and on its thread, so that the run repeats.
        player.setFixedClock(instructionsPerMs);
        player.setOnTurn([&](uint32_t ms, const std::vector<uint32_t> &picture) {
            programMs = ms;
            doSteps(ms / 1000.0, picture);
            return ms / 1000.0 < seconds;
        });
    }
    player.start();
    const auto start = std::chrono::steady_clock::now();
    std::vector<uint32_t> picture(size_t(Player::kWidth) * Player::kHeight, 0xff000000u);
    std::vector<int16_t> mixed;
    int64_t mixedFrames = 0;
    int loudest = 0;
    int second = 0;
    while (true) {
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (!instructionsPerMs) {
            player.frame(picture);
            doSteps(now, picture);
            if (const int64_t due = int64_t(now * kRate) - mixedFrames; due > 0) {
                mixed.resize(size_t(due) * 2);
                mixer.mix(mixed.data(), int(due));
                mixedFrames += due;
                for (const int16_t v : mixed)
                    loudest = std::max(loudest, std::abs(int(v)));
            }
            if (sound && int(now) > second) {
                std::printf("second %d: loudest sample %d, %llu turns so far\n", second, loudest,
                            static_cast<unsigned long long>(turns));
                loudest = 0;
                second = int(now);
            }
        }
        bool ended = false;
        std::string error;
        const bool finished = player.finished(ended, error);
        if (finished || (!instructionsPerMs && now >= seconds)) {
            const double at = instructionsPerMs ? programMs / 1000.0 : now;
            std::printf("%s after %.1f s, %llu turns%s%s\n",
                        ended ? "the game exited" : (error.empty() ? "stopped" : "the game failed"), at,
                        static_cast<unsigned long long>(turns), error.empty() ? "" : ": ", error.c_str());
            return error.empty() ? 0 : 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

const reluva::tool::Commands kCommands(
    "hasbroclassic",
    {
        {"play",
         "<game folder> [-save folder] [-for seconds] [-fixed-clock instructions-per-ms] [-no-cd] [-skip-movies] "
         "[-resume saved-game] [-log] [-sound] "
         "[-shot seconds file.tga] [-move seconds x y] [-click seconds x y] [-type seconds text] "
         "[-key seconds return|escape|backspace|f1]",
         "play the game as the engine does, with no window: input at the times given, and the picture saved "
         "when asked; on a fixed clock, by the program's seconds, a run repeats exactly",
         cmdPlay},
    });

} // namespace
