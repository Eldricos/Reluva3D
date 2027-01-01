// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool hasbroclassic play: the game played as the engine plays it
// (host/player.h), with no window: input given by the clock, and the
// picture saved when asked.

#include "audio/mixer.h"
#include "audio/wav.h"
#include "backends/networking/sockets/socket_net.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/hasbroclassic/game/saved_games.h"
#include "engines/hasbroclassic/host/game_process.h"
#include "engines/hasbroclassic/host/player.h"
#include "engines/hasbroclassic/tools/script.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::hasbroclassic;

constexpr uint32_t kThisMachine = 0x7f000001; // 127.0.0.1

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr,
                     "usage: reluva-tool hasbroclassic play <game folder> ... (reluva-tool help hasbroclassic)\n");
        return 2;
    }
    Script script;
    uint64_t instructionsPerMs = 0;
    std::string resume;
    bool log = false;
    bool sound = false;
    std::string wavFile;
    bool network = false;
    std::string error;
    const std::vector<std::string> args(argv, argv + argc);
    for (size_t a = 3; a < args.size(); ++a) {
        const std::string &arg = args[a];
        const bool more = a + 1 < args.size();
        if (arg == "-fixed-clock" && more) {
            instructionsPerMs = std::max<uint64_t>(1, std::strtoull(args[++a].c_str(), nullptr, 0));
        } else if (arg == "-resume" && more) {
            resume = args[++a];
        } else if (arg == "-log") {
            log = true;
        } else if (arg == "-sound") {
            sound = true;
        } else if (arg == "-wav" && more) {
            wavFile = args[++a];
        } else if (arg == "-network") {
            network = true;
        } else if (!script.parse(args, a, error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 2;
        }
    }
    if (!script.ready(error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 2;
    }
    if (!wavFile.empty() && instructionsPerMs) {
        std::fprintf(stderr, "-wav can't be used with -fixed-clock, which has no sound\n");
        return 2;
    }

    constexpr int kRate = 44100;
    audio::Mixer mixer(kRate);
    // Mixed by the host's clock, so not in a run that's to repeat.
    Player player(args[2], script.saveDir, instructionsPerMs ? nullptr : &mixer);
    script.setUp(player);
    if (!resume.empty()) {
        SavedGame save;
        int number = -1;
        if (Error e = openSavedGame(args[2], script.saveDir, resume, save, number)) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            return 1;
        }
        player.setSavedGame(std::move(save), number);
    }
    if (network) {
        x86::DirectPlay::Network sessions;
        sessions.open = [](uint16_t port) {
            std::string error;
            return net::openSystemUdp(port, error);
        };
        sessions.search = {{kThisMachine, x86::kDirectPlayPort}};
        sessions.resolve = net::resolveSystemHost;
        player.setNetwork(std::move(sessions), net::systemSockets());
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
        game.directPlay().log = [](const std::string &line) { std::printf("[network] %s\n", line.c_str()); };
        game.process().output = [](const std::string &text) { std::printf("[program] %s\n", text.c_str()); };
    });
    std::atomic<uint32_t> programMs{0};
    if (instructionsPerMs) {
        // On the program's clock, and on its thread, so that the run repeats.
        player.setFixedClock(instructionsPerMs);
        player.setOnTurn([&](uint32_t ms, const std::vector<uint32_t> &picture) {
            programMs = ms;
            script.turn(player, ms / 1000.0, picture);
            if (ms / 1000.0 < script.seconds)
                return true;
            script.end(picture);
            return false;
        });
    }
    player.start();
    const auto start = std::chrono::steady_clock::now();
    std::vector<uint32_t> picture(size_t(Player::kWidth) * Player::kHeight, 0xff000000u);
    std::vector<int16_t> mixed;
    audio::Sound heard; // for -wav
    heard.channels = 2;
    heard.rate = kRate;
    int64_t mixedFrames = 0;
    int loudest = 0;
    int second = 0;
    while (true) {
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (!instructionsPerMs) {
            player.frame(picture);
            script.turn(player, now, picture);
            if (const int64_t due = int64_t(now * kRate) - mixedFrames; due > 0) {
                mixed.resize(size_t(due) * 2);
                mixer.mix(mixed.data(), int(due));
                mixedFrames += due;
                if (!wavFile.empty())
                    heard.samples.insert(heard.samples.end(), mixed.begin(), mixed.end());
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
        const bool finished = player.finished(ended, error);
        if (finished || (!instructionsPerMs && now >= script.seconds)) {
            if (!instructionsPerMs)
                script.end(picture);
            if (!wavFile.empty() && !writeFile(wavFile, audio::encodePcmWav(heard)))
                std::fprintf(stderr, "can't write %s\n", wavFile.c_str());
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
         "[-hurry] [-until-played seconds-more] [-resume saved-game] [-log] [-sound] [-wav file.wav] "
         "[-network] "
         "[-shot seconds file.tga] [-last-shot file.tga] [-move seconds x y] [-click seconds x y] [-type seconds text] "
         "[-key seconds return|escape|backspace|f1] [-sweep seconds every-seconds \"x,y x,y...\"]",
         "play the game as the engine does, with no window: input at the times given, and the picture saved "
         "when asked; on a fixed clock, by the program's seconds, a run repeats exactly. With -network, games on this "
         "machine are found, and played over its sockets",
         cmdPlay},
    });

} // namespace
