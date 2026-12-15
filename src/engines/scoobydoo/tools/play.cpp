// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool scoobydoo play: the game played as the engine plays it
// (host/player.h), with no window: input given by the clock, and the
// picture saved when asked.

#include "audio/mixer.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/host/game_process.h"
#include "engines/scoobydoo/host/player.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::scoobydoo;

// Something to do this many seconds after the start.
struct Step {
    double at = 0;
    enum class Kind { kShot, kMove, kClick, kRelease, kType, kKey } kind = Kind::kShot;
    std::string text; // a shot's file, the keys typed, or a key's name
    int x = 0;
    int y = 0;
};

// A 16-bit stereo WAVE file's header, for `frames` frames at `rate`.
void writeWavHeader(std::FILE *f, int rate, int64_t frames) {
    auto put32 = [f](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            std::fputc(int((v >> (8 * i)) & 0xff), f);
    };
    auto put16 = [f](uint16_t v) {
        std::fputc(v & 0xff, f);
        std::fputc(v >> 8, f);
    };
    const auto bytes = uint32_t(frames * 4);
    std::fseek(f, 0, SEEK_SET);
    std::fputs("RIFF", f);
    put32(36 + bytes);
    std::fputs("WAVEfmt ", f);
    put32(16);
    put16(1); // PCM
    put16(2);
    put32(uint32_t(rate));
    put32(uint32_t(rate) * 4);
    put16(4);
    put16(16);
    std::fputs("data", f);
    put32(bytes);
}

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

void press(Player &player, uint32_t key, bool down) {
    Event ev;
    ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    ev.key = key;
    player.input(ev);
}

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool scoobydoo play <game folder> [-save folder] [-log file] [-wav file] [-for seconds] "
            "[-shot seconds file.tga] [-move seconds x y] [-click seconds x y] [-drag seconds x1 y1 x2 y2] [-type seconds text] "
            "[-key seconds return|escape|backspace]\n");
        return 2;
    }
    std::string saveDir;
    std::string logFile;
    std::string wavFile;
    double seconds = 120;
    std::vector<Step> steps;
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        if (arg == "-save" && a + 1 < argc) {
            saveDir = argv[++a];
        } else if (arg == "-log" && a + 1 < argc) {
            logFile = argv[++a];
        } else if (arg == "-wav" && a + 1 < argc) {
            wavFile = argv[++a];
        } else if (arg == "-for" && a + 1 < argc) {
            seconds = std::atof(argv[++a]);
        } else if (arg == "-shot" && a + 2 < argc) {
            steps.push_back({std::atof(argv[a + 1]), Step::Kind::kShot, argv[a + 2]});
            a += 2;
        } else if (arg == "-click" && a + 3 < argc) {
            // A button held a moment, as a hand would.
            const double at = std::atof(argv[a + 1]);
            const int x = std::atoi(argv[a + 2]);
            const int y = std::atoi(argv[a + 3]);
            steps.push_back({at, Step::Kind::kClick, {}, x, y});
            steps.push_back({at + 0.3, Step::Kind::kRelease, {}, x, y});
            a += 3;
        } else if (arg == "-drag" && a + 5 < argc) {
            // Pressed, carried across over a second and a half, and held on
            // the target a second, stirring, before it's let go: slowly, as a
            // hand would, for a game drawing about 12 frames a second here.
            const double at = std::atof(argv[a + 1]);
            const int x1 = std::atoi(argv[a + 2]);
            const int y1 = std::atoi(argv[a + 3]);
            const int x2 = std::atoi(argv[a + 4]);
            const int y2 = std::atoi(argv[a + 5]);
            steps.push_back({at, Step::Kind::kClick, {}, x1, y1});
            constexpr int kSteps = 15;
            for (int i = 1; i <= kSteps; ++i)
                steps.push_back({at + 0.3 + 0.1 * i,
                                 Step::Kind::kMove,
                                 {},
                                 x1 + (x2 - x1) * i / kSteps,
                                 y1 + (y2 - y1) * i / kSteps});
            for (int i = 1; i <= 5; ++i)
                steps.push_back({at + 1.8 + 0.2 * i, Step::Kind::kMove, {}, x2 + i % 2 * 2, y2});
            steps.push_back({at + 3.0, Step::Kind::kRelease, {}, x2, y2});
            a += 5;
        } else if (arg == "-move" && a + 3 < argc) {
            steps.push_back(
                {std::atof(argv[a + 1]), Step::Kind::kMove, {}, std::atoi(argv[a + 2]), std::atoi(argv[a + 3])});
            a += 3;
        } else if (arg == "-type" && a + 2 < argc) {
            steps.push_back({std::atof(argv[a + 1]), Step::Kind::kType, argv[a + 2]});
            a += 2;
        } else if (arg == "-key" && a + 2 < argc) {
            steps.push_back({std::atof(argv[a + 1]), Step::Kind::kKey, argv[a + 2]});
            a += 2;
        } else {
            std::fprintf(stderr, "unknown option %s\n", arg.c_str());
            return 2;
        }
    }

    // The sound is mixed as a device would take it, at its rate, to say
    // how loud it got.
    constexpr int kRate = 22050;
    audio::Mixer mixer(kRate);
    std::vector<int16_t> mixed;
    int64_t mixedFrames = 0;
    int loudest = 0; // in all
    int lately = 0;  // since the last step
    Player player(argv[2], saveDir, &mixer);
    // -wav: the sound as mixed, its header written again with the length
    // at the end.
    std::FILE *wav = wavFile.empty() ? nullptr : std::fopen(wavFile.c_str(), "wb");
    if (wav)
        writeWavHeader(wav, kRate, 0);
    auto endWav = [&] {
        if (wav) {
            writeWavHeader(wav, kRate, mixedFrames);
            std::fclose(wav);
            wav = nullptr;
        }
    };
    // -log: the files the program opens and the stand-ins it calls, a run
    // of the same one written once, with the seconds it began at.
    std::FILE *log = logFile.empty() ? nullptr : std::fopen(logFile.c_str(), "w");
    if (log) {
        player.setSetup([log, start = std::chrono::steady_clock::now()](GameProcess &game) {
            auto seconds = [start] {
                return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            };
            game.process().fileOpened = [log, seconds](const std::string &path, bool found) {
                std::fprintf(log, "%.2f [file] %s%s\n", seconds(), path.c_str(), found ? "" : " (not found)");
            };
            game.cpu().nativeTrace = [log, seconds, last = std::string()](x86::Cpu &, const std::string &name) mutable {
                if (name != last)
                    std::fprintf(log, "%.2f %s\n", seconds(), name.c_str());
                last = name;
            };
        });
    }
    player.start();
    const auto start = std::chrono::steady_clock::now();
    std::vector<uint32_t> pixels(size_t(Player::kWidth) * Player::kHeight, 0);
    size_t frames = 0;
    std::vector<bool> done(steps.size());
    while (true) {
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (const int64_t due = int64_t(now * kRate) - mixedFrames; due > 0) {
            mixed.resize(size_t(due) * 2);
            mixer.mix(mixed.data(), int(due));
            mixedFrames += due;
            if (wav) {
                std::fseek(wav, 0, SEEK_END);
                // Little-endian, as WAVE files are, byte by byte.
                for (int16_t v : mixed) {
                    std::fputc(uint16_t(v) & 0xff, wav);
                    std::fputc(uint16_t(v) >> 8, wav);
                }
            }
            for (int16_t v : mixed)
                lately = std::max(lately, std::abs(int(v)));
            loudest = std::max(loudest, lately);
        }
        if (player.frame(pixels))
            ++frames;
        for (size_t i = 0; i < steps.size(); ++i) {
            const Step &s = steps[i];
            if (done[i] || now < s.at)
                continue;
            done[i] = true;
            if (s.kind == Step::Kind::kShot) {
                writeShot(pixels, s.text);
            } else if (s.kind == Step::Kind::kMove) {
                Event ev;
                ev.type = EventType::kMouseMove;
                ev.mouseX = s.x;
                ev.mouseY = s.y;
                player.input(ev);
            } else if (s.kind == Step::Kind::kClick || s.kind == Step::Kind::kRelease) {
                Event ev;
                ev.mouseX = s.x;
                ev.mouseY = s.y;
                ev.button = MouseButton::kLeft;
                ev.type = EventType::kMouseMove;
                if (s.kind == Step::Kind::kClick)
                    player.input(ev);
                ev.type = s.kind == Step::Kind::kClick ? EventType::kMouseDown : EventType::kMouseUp;
                player.input(ev);
            } else if (s.kind == Step::Kind::kType) {
                for (char c : s.text) {
                    // Printable keys are their lower-case ASCII (common/events.h).
                    const uint32_t key = uint32_t(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
                    press(player, key, true);
                    press(player, key, false);
                }
            } else {
                const uint32_t key = s.text == "return"   ? key::kReturn
                                     : s.text == "escape" ? key::kEscape
                                                          : key::kBackspace;
                press(player, key, true);
                press(player, key, false);
            }
            std::printf("%.1f s: %s (loudest sample since the last step %d)\n", now,
                        s.kind == Step::Kind::kShot ? ("saved " + s.text).c_str() : "input", lately);
            lately = 0;
        }
        bool ended = false;
        std::string error;
        if (player.finished(ended, error)) {
            endWav();
            std::printf("the game %s after %.1f s, %zu pictures, loudest sample %d%s%s\n", ended ? "exited" : "stopped",
                        now, frames, loudest, error.empty() ? "" : ": ", error.c_str());
            return error.empty() ? 0 : 1;
        }
        if (now >= seconds) {
            endWav();
            std::printf("stopped after %.1f s, %zu pictures, loudest sample %d\n", now, frames, loudest);
            return 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

const reluva::tool::Commands kCommands(
    "scoobydoo",
    {
        {"play",
         "<game folder> [-save folder] [-log file] [-wav file] [-for seconds] [-shot seconds file.tga] [-move seconds x y] "
         "[-click seconds x y] [-drag seconds x1 y1 x2 y2] [-type seconds text] [-key seconds return|escape|backspace]",
         "play the game as the engine does, with no window: input at the times given, the picture saved "
         "when asked",
         cmdPlay},
    });

} // namespace
