// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool scoobydoo play: the game played as the engine plays it
// (host/player.h), with no window: input given by the clock, and the
// picture saved when asked.

#include "audio/mixer.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/host/game_process.h"
#include "engines/scoobydoo/host/player.h"
#include "engines/scoobydoo/host/preferences.h"
#include "engines/scoobydoo/host/speech.h"
#include "graphics/subtitle_overlay.h"
#include "image/image.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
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
    bool done = false;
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

// With what Reluva draws over the picture, as a window shows it, where there's an overlay.
void writeShot(const std::vector<uint32_t> &pixels, const std::string &file, const System::ScreenOverlay &overlay) {
    Surface frame;
    frame.create(Player::kWidth, Player::kHeight, PixelFormat::kRGBA32);
    for (size_t i = 0; i < pixels.size(); ++i) {
        frame.pixels[i * 4] = uint8_t(pixels[i] >> 16);
        frame.pixels[i * 4 + 1] = uint8_t(pixels[i] >> 8);
        frame.pixels[i * 4 + 2] = uint8_t(pixels[i]);
        frame.pixels[i * 4 + 3] = 255;
    }
    if (overlay) {
        Surface over;
        over.create(Player::kWidth, Player::kHeight, PixelFormat::kRGBA32);
        if (overlay(over))
            blendOverlay(frame, over);
    }
    image::Image picture;
    picture.w = Player::kWidth;
    picture.h = Player::kHeight;
    picture.rgba = std::move(frame.pixels);
    if (!writeFile(file, image::encodeTga(picture)))
        std::fprintf(stderr, "can't write %s\n", file.c_str());
}

// A Windows cursor by its resource number (Player::cursor()).
std::string cursorName(uint32_t cursor) {
    switch (cursor) {
    case 0:
        return "none";
    case 32512:
        return "the arrow";
    case 32513:
        return "the text beam";
    case 32514:
        return "the hourglass";
    default:
        return std::to_string(cursor);
    }
}

void press(Player &player, uint32_t key, bool down) {
    Event ev;
    ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    ev.key = key;
    player.input(ev);
}

// Does one step: the picture saved, or its input given.
void doStep(Player &player, const Step &s, const std::vector<uint32_t> &pixels, const System::ScreenOverlay &overlay) {
    if (s.kind == Step::Kind::kShot) {
        writeShot(pixels, s.text, overlay);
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
        const uint32_t key = s.text == "return" ? key::kReturn : s.text == "escape" ? key::kEscape : key::kBackspace;
        press(player, key, true);
        press(player, key, false);
    }
}

// Reads one input or shot from args at a, moving a past it, with its
// seconds counted from base. False if args[a] isn't one.
bool parseStep(const std::vector<std::string> &args, size_t &a, double base, std::vector<Step> &steps) {
    const std::string &arg = args[a];
    const size_t n = args.size();
    if (arg == "-shot" && a + 2 < n) {
        steps.push_back({base + std::atof(args[a + 1].c_str()), Step::Kind::kShot, args[a + 2]});
        a += 2;
    } else if (arg == "-click" && a + 3 < n) {
        // A button held a moment, as a hand would.
        const double at = base + std::atof(args[a + 1].c_str());
        const int x = std::atoi(args[a + 2].c_str());
        const int y = std::atoi(args[a + 3].c_str());
        steps.push_back({at, Step::Kind::kClick, {}, x, y});
        steps.push_back({at + 0.3, Step::Kind::kRelease, {}, x, y});
        a += 3;
    } else if (arg == "-drag" && a + 5 < n) {
        // Pressed, carried across over a second and a half, and held on
        // the target a second, stirring, before it's let go: slowly, as a
        // hand would, for a game drawing about 12 frames a second here.
        const double at = base + std::atof(args[a + 1].c_str());
        const int x1 = std::atoi(args[a + 2].c_str());
        const int y1 = std::atoi(args[a + 3].c_str());
        const int x2 = std::atoi(args[a + 4].c_str());
        const int y2 = std::atoi(args[a + 5].c_str());
        steps.push_back({at, Step::Kind::kClick, {}, x1, y1});
        constexpr int kSteps = 15;
        for (int i = 1; i <= kSteps; ++i)
            steps.push_back(
                {at + 0.3 + 0.1 * i, Step::Kind::kMove, {}, x1 + (x2 - x1) * i / kSteps, y1 + (y2 - y1) * i / kSteps});
        for (int i = 1; i <= 5; ++i)
            steps.push_back({at + 1.8 + 0.2 * i, Step::Kind::kMove, {}, x2 + i % 2 * 2, y2});
        steps.push_back({at + 3.0, Step::Kind::kRelease, {}, x2, y2});
        a += 5;
    } else if (arg == "-move" && a + 3 < n) {
        steps.push_back({base + std::atof(args[a + 1].c_str()),
                         Step::Kind::kMove,
                         {},
                         std::atoi(args[a + 2].c_str()),
                         std::atoi(args[a + 3].c_str())});
        a += 3;
    } else if (arg == "-type" && a + 2 < n) {
        steps.push_back({base + std::atof(args[a + 1].c_str()), Step::Kind::kType, args[a + 2]});
        a += 2;
    } else if (arg == "-key" && a + 2 < n) {
        steps.push_back({base + std::atof(args[a + 1].c_str()), Step::Kind::kKey, args[a + 2]});
        a += 2;
    } else {
        return false;
    }
    return true;
}

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool scoobydoo play <game folder> [-save folder] [-log file] [-wav file] [-for seconds] "
            "[-shot seconds file.tga] [-move seconds x y] [-click seconds x y] [-drag seconds x1 y1 x2 y2] [-type seconds text] "
            "[-key seconds return|escape|backspace] [-commands file] [-ini Key=VALUE] "
            "[-fixed-clock instructions-per-ms] [-watch address] [-translation pack] [-subtitles off|on|speaker]...\n");
        return 2;
    }
    std::string saveDir;
    std::string logFile;
    std::string wavFile;
    double seconds = 120;
    std::string commandsFile;
    std::vector<uint32_t> watch; // instructions whose registers are printed as each is reached
    uint64_t instructionsPerMs = 0;
    std::string translation; // a pack whose subtitles are drawn into the shots
    std::string subtitlesMode;
    Preferences preferences;
    std::vector<Step> steps;
    const std::vector<std::string> args(argv, argv + argc);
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
        } else if (arg == "-watch" && a + 1 < argc) {
            watch.push_back(uint32_t(std::strtoul(argv[++a], nullptr, 16)));
        } else if (arg == "-translation" && a + 1 < argc) {
            translation = argv[++a];
        } else if (arg == "-subtitles" && a + 1 < argc) {
            subtitlesMode = argv[++a];
        } else if (arg == "-commands" && a + 1 < argc) {
            commandsFile = argv[++a];
        } else if (arg == "-fixed-clock" && a + 1 < argc) {
            instructionsPerMs = std::max<uint64_t>(1, std::strtoull(argv[++a], nullptr, 0));
        } else if (const std::string next = a + 1 < argc ? argv[a + 1] : "";
                   arg == "-ini" && next.find('=') != std::string::npos) {
            preferences[next.substr(0, next.find('='))] = next.substr(next.find('=') + 1);
            ++a;
        } else if (size_t i = size_t(a); parseStep(args, i, 0, steps)) {
            a = int(i);
        } else {
            std::fprintf(stderr, "unknown option %s\n", arg.c_str());
            return 2;
        }
    }

    // Read as they're written, commands come when the clock says, which a
    // run that repeats can't have.
    if (instructionsPerMs && !commandsFile.empty()) {
        std::fprintf(stderr, "-commands can't go with -fixed-clock\n");
        return 2;
    }

    // Scooby.ini goes in the save folder, so only with one; without -ini,
    // any it has is taken away.
    if (saveDir.empty() && !preferences.empty()) {
        std::fprintf(stderr, "-ini needs -save\n");
        return 2;
    }
    if (!saveDir.empty())
        if (Error e = writePreferences(saveDir, preferences)) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            return 1;
        }

    // The sound is mixed as a device would take it, at its rate, to say
    // how loud it got.
    constexpr int kRate = 22050;
    audio::Mixer mixer(kRate);
    std::vector<int16_t> mixed;
    int64_t mixedFrames = 0;
    int loudest = 0; // in all
    uint32_t cursor = 0;
    int lately = 0; // since the last step
    // On a fixed clock, the seconds are the program's, and each step is
    // done on the game's thread as it takes input, so that the run
    // repeats: without the sound, which is mixed by the host's clock.
    Player player(argv[2], saveDir, instructionsPerMs ? nullptr : &mixer);
    // -translation: the pack's subtitles, as the engine starts them, drawn
    // into the shots; each line printed as it comes up.
    HeadlessSystem sys;
    std::shared_ptr<SubtitleTrack> subtitles;
    if (!translation.empty()) {
        GameTarget target;
        target.path = argv[2];
        target.settings["translation-pack"] = translation;
        if (!subtitlesMode.empty())
            target.settings["subtitles"] = subtitlesMode;
        std::vector<std::string> told;
        subtitles = startSpeech(sys, target, {}, player, &told);
        for (const std::string &line : told)
            std::printf("subtitles: %s\n", line.c_str());
    }
    const System::ScreenOverlay &overlay = sys.screenOverlay();
    std::string lastShown;
    const auto printShown = [&subtitles, &lastShown](uint32_t ms) {
        if (!subtitles)
            return;
        std::string shown;
        for (const ShownSubtitle &line : subtitles->shown(ms))
            shown += (shown.empty() ? "" : " / ") + line.text;
        if (shown != lastShown)
            std::printf("%.2f s: %s%s\n", ms / 1000.0, shown.empty() ? "no subtitle" : "subtitle: ", shown.c_str());
        lastShown = shown;
    };
    std::atomic<uint32_t> programMs{0};
    if (instructionsPerMs) {
        player.setFixedClock(instructionsPerMs);
        player.setOnTurn([&](uint32_t ms, const std::vector<uint32_t> &picture) {
            programMs = ms;
            printShown(ms);
            const double now = ms / 1000.0;
            for (Step &s : steps) {
                if (s.done || now < s.at)
                    continue;
                s.done = true;
                doStep(player, s, picture, overlay);
                if (s.kind == Step::Kind::kShot)
                    std::printf("%.2f s: saved %s\n", s.at, s.text.c_str());
            }
            return now < seconds;
        });
    }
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
    player.setSetup([log, watch, start = std::chrono::steady_clock::now()](GameProcess &game) {
        // Tracing each instruction slows the run: only when asked for.
        if (!watch.empty())
            game.cpu().trace = [&game, watch](x86::Cpu &c) {
                if (std::find(watch.begin(), watch.end(), c.eip) == watch.end())
                    return;
                auto at = [&c](uint32_t a) { return c.valid(a, 4) ? c.read32(a) : 0u; };
                std::printf(
                    "%.2f s at %08x: eax %08x ecx %08x edx %08x esi %08x edi %08x, on the stack %08x %08x %08x %08x\n",
                    double(game.process().now()) / 1000.0, c.eip, c.reg[0], c.reg[1], c.reg[2], c.reg[6], c.reg[7],
                    at(c.reg[4]), at(c.reg[4] + 4), at(c.reg[4] + 8), at(c.reg[4] + 12));
            };
        if (log) {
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
        }
    });
    player.start();
    const auto start = std::chrono::steady_clock::now();
    std::vector<uint32_t> pixels(size_t(Player::kWidth) * Player::kHeight, 0);
    size_t frames = 0;
    // -commands: a file whose lines, each of options as above, are taken
    // as they're written to it, their seconds counted from then; so that
    // what to do next can be chosen from the shots, as a player would.
    std::FILE *commands = commandsFile.empty() ? nullptr : std::fopen(commandsFile.c_str(), "rb");
    std::string unread; // what's been read of a line not yet ended
    while (instructionsPerMs) {
        bool ended = false;
        std::string error;
        if (player.finished(ended, error)) {
            const double now = programMs / 1000.0;
            if (!ended && error.empty())
                std::printf("stopped after %.0f s of the program's\n", std::min(now, seconds));
            else
                std::printf("the game %s after %.2f s of the program's%s%s\n", ended ? "exited" : "stopped", now,
                            error.empty() ? "" : ": ", error.c_str());
            return error.empty() ? 0 : 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    while (true) {
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (commands) {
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
                for (size_t a = 0; a < words.size(); ++a) {
                    if (!parseStep(words, a, now, steps)) {
                        std::fprintf(stderr, "unknown command %s\n", words[a].c_str());
                        break;
                    }
                }
            }
        }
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
        if (const uint32_t c = player.cursor(); c != cursor) {
            cursor = c;
            std::printf("%.1f s: the cursor %s\n", now, cursorName(c).c_str());
        }
        for (Step &s : steps) {
            if (s.done || now < s.at)
                continue;
            s.done = true;
            doStep(player, s, pixels, overlay);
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
         "[-click seconds x y] [-drag seconds x1 y1 x2 y2] [-type seconds text] [-key seconds return|escape|backspace] "
         "[-commands file] [-ini Key=VALUE] [-fixed-clock instructions-per-ms]",
         "play the game as the engine does, with no window: input at the times given, the picture saved "
         "when asked, and Scooby.ini's preferences given; on a fixed clock, by the program's seconds, a run "
         "repeats exactly",
         cmdPlay},
    });

} // namespace
