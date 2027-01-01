// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool ikusa run: Galaxy Angel's own code run in the x86 emulator
// with no window (docs/engines/ikusa/games/galaxyangel/systems/running.md).

#include "audio/mixer.h"
#include "audio/sound.h"
#include "audio/wav.h"
#include "common/code_page.h"
#include "common/events.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "emulation/x86/com.h"
#include "engines/ikusa/galaxyangel/formats/saved_game.h"
#include "engines/ikusa/galaxyangel/host/game_process.h"
#include "engines/ikusa/galaxyangel/host/resumer.h"
#include "engines/ikusa/tools/autoplay.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using ikusa::galaxyangel::GameProcess;

// A mouse button or key, pressed at one frame shown and let go at another.
struct Press {
    uint64_t frame = 0;
    uint64_t frames = 0; // held for
    int x = 0;           // of a click, in the game's picture
    int y = 0;
    int button = -1; // -1: a key
    uint32_t vk = 0;
    uint32_t scan = 0;
};

struct Options {
    std::filesystem::path game;
    std::filesystem::path save;
    std::filesystem::path shots;
    std::filesystem::path wav;
    std::vector<uint64_t> shotFrames; // these; if none, every `every`th
    uint64_t every = 100;
    uint64_t until = 0;
    uint64_t limit = 0;
    uint64_t instructionsPerMs = 0;
    uint64_t speed = 0;
    bool files = false;
    bool log = false;
    bool console = false;
    bool sketch = false;              // only the pictures kept are drawn
    std::optional<uint32_t> autoplay; // the seed of what AutoPlayer picks
    uint64_t playUntil = UINT64_MAX;  // its last frame, the presses given going on from there
    int from = 0;                     // the scene to go on with, from a saved game made for it
    std::vector<uint64_t> flags;      // the story's flags set in it
    int resume = 0;                   // the saved game's row to go on with first, as Continue Game does
    bool presentLate = false;         // DirectX::presentLate, as the player has it
    std::vector<Press> presses;
};

uint32_t keyNamed(const std::string &name) {
    static const std::map<std::string, uint32_t> kNames = {
        {"up", key::kUp},         {"down", key::kDown},         {"left", key::kLeft},     {"right", key::kRight},
        {"space", key::kSpace},   {"return", key::kReturn},     {"escape", key::kEscape}, {"tab", key::kTab},
        {"pageup", key::kPageUp}, {"pagedown", key::kPageDown}, {"home", key::kHome},     {"end", key::kEnd},
        {"ctrl", key::kLCtrl},    {"shift", key::kLShift},      {"alt", key::kLAlt},      {"kp+", key::kKpPlus},
        {"kp-", key::kKpMinus}};
    if (name.size() == 2 && name[0] == 'f' && name[1] >= '1' && name[1] <= '9')
        return key::kF1 + uint32_t(name[1] - '1');
    if (name.size() == 3 && name.starts_with("kp") && name[2] >= '0' && name[2] <= '9')
        return key::kKp0 + uint32_t(name[2] - '0');
    if (const auto it = kNames.find(name); it != kNames.end())
        return it->second;
    return name.size() == 1 ? uint32_t(uint8_t(name[0])) : 0;
}

// "frame@x,y[,frames]" for a mouse button, "frame@key[,frames]" for a key.
bool readPress(const char *text, int button, Press &out) {
    unsigned long long frame = 0;
    unsigned long long frames = 4;
    out.button = button;
    if (button >= 0) {
        if (std::sscanf(text, "%llu@%d,%d,%llu", &frame, &out.x, &out.y, &frames) < 3)
            return false;
    } else {
        char name[16] = {};
        if (std::sscanf(text, "%llu@%15[^,],%llu", &frame, name, &frames) < 2 ||
            !x86::windowsKey(keyNamed(name), out.vk, out.scan))
            return false;
    }
    out.frame = frame;
    out.frames = std::max(frames, 1ull);
    return true;
}

bool readOptions(int argc, char **argv, Options &o) {
    if (argc < 3)
        return false;
    o.game = argv[2];
    for (int i = 3; i < argc; ++i) {
        const std::string arg = argv[i];
        static const std::map<std::string, bool Options::*> kSwitches = {{"-files", &Options::files},
                                                                         {"-log", &Options::log},
                                                                         {"-console", &Options::console},
                                                                         {"-sketch", &Options::sketch},
                                                                         {"-present-late", &Options::presentLate}};
        if (const auto it = kSwitches.find(arg); it != kSwitches.end()) {
            o.*it->second = true;
            continue;
        }
        if (++i >= argc)
            return false;
        const char *value = argv[i];
        const uint64_t number = std::strtoull(value, nullptr, 0);
        if (arg == "-save")
            o.save = value;
        else if (arg == "-shots")
            o.shots = value;
        else if (arg == "-wav")
            o.wav = value;
        else if (arg == "-shot")
            o.shotFrames.push_back(number);
        else if (arg == "-every")
            o.every = std::max<uint64_t>(1, number);
        else if (arg == "-until")
            o.until = number;
        else if (arg == "-limit")
            o.limit = number;
        else if (arg == "-fixed-clock")
            o.instructionsPerMs = std::max<uint64_t>(1, number);
        else if (arg == "-speed")
            o.speed = number;
        else if (arg == "-play")
            o.autoplay = uint32_t(number);
        else if (arg == "-play-until")
            o.playUntil = number;
        else if (arg == "-from")
            o.from = int(number);
        else if (arg == "-continue")
            o.resume = int(number);
        else if (arg == "-flag")
            o.flags.push_back(number);
        else if (arg == "-click" || arg == "-rightclick" || arg == "-key") {
            Press p;
            if (!readPress(value, arg == "-key" ? -1 : arg == "-click" ? 0 : 1, p))
                return false;
            o.presses.push_back(p);
        } else
            return false;
    }
    return !o.from || (o.autoplay && !o.save.empty());
}

// The first saved game, made to go on with a scene as its chapter starts.
bool saveScene(const std::filesystem::path &folder, int scene, const std::vector<uint64_t> &flags) {
    ikusa::galaxyangel::SavedGame game;
    game.scene = scene;
    game.chapter = std::clamp(scene / 100, 1, 11);
    // The fourth number is their mood, and the fifth how much they like the
    // player. In so good a mood, they can be counted on to win.
    game.pilots.assign(6, {0, 0, 0, 40, 8 * game.chapter, 80});
    for (const uint64_t flag : flags)
        if (flag / 8 < game.flags.size())
            game.flags[flag / 8] |= uint8_t(1 << flag % 8);
    std::error_code ec;
    std::filesystem::create_directories(folder / "save", ec);
    return writeFile(folder / "save" / "ga01.sav", ikusa::galaxyangel::writeSavedGame(game));
}

// An address as module+offset.
std::string where(GameProcess &game, uint32_t address) {
    char text[96];
    for (const auto *m : game.process().modules())
        if (address >= m->base && address < m->base + m->size) {
            std::snprintf(text, sizeof text, "%s+0x%x", m->name.c_str(), address - m->base);
            return text;
        }
    std::snprintf(text, sizeof text, "0x%08x", address);
    return text;
}

void savePicture(const x86::DirectX::Frame &f, const std::filesystem::path &path) {
    image::Image picture;
    picture.w = f.width;
    picture.h = f.height;
    picture.rgba.reserve(f.pixels.size() * 4);
    for (const uint32_t argb : f.pixels)
        picture.rgba.insert(picture.rgba.end(), {uint8_t(argb >> 16), uint8_t(argb >> 8), uint8_t(argb), 255});
    writeFile(path, image::encodeTga(picture));
}

// Plays by hand, a few frames at a time: what -console reads from the
// standard input when the frames it was last given are over.
class Console {
public:
    bool quit() const { return _quit; }
    // Whether AutoPlayer is to play on: until the screen asked for, and not
    // while the presses are given here.
    bool letsPlay() const { return _screen != 0; }
    // Whether it stops after this frame, whose picture may then be kept.
    bool stopsAt(uint64_t frame) const { return !_screen && frame >= _until; }
    // Asks what to do after this frame: presses are added to `presses`, and
    // said as the options that would repeat them. False to stop the game.
    bool ask(uint64_t frame, const x86::Cpu &cpu, const x86::DirectX::Frame &picture, std::vector<Press> &presses) {
        if (frame < _until || (_screen && ikusa::galaxyangel::shownScreen(cpu).kind != _screen))
            return true;
        _screen = 0;
        std::printf("[console] frame %llu\n", static_cast<unsigned long long>(frame));
        std::fflush(stdout);
        for (std::string line; next(line);) {
            std::istringstream words(line);
            std::string command;
            std::string rest;
            words >> command >> std::ws;
            std::getline(words, rest);
            const std::string at = std::to_string(frame + 2) + "@" + rest;
            const int button = command == "key" ? -1 : command == "rightclick" ? 1 : 0;
            Press press;
            if (command.empty() || command[0] == '#')
                continue;
            if (command == "go") {
                _until = frame + std::max<uint64_t>(1, std::strtoull(rest.c_str(), nullptr, 0));
                return true;
            }
            if (command == "screen") {
                _screen = uint32_t(std::strtoul(rest.c_str(), nullptr, 0));
                return true;
            }
            if (command == "quit") {
                _quit = true;
                return false;
            }
            if (command == "shot")
                savePicture(picture, rest);
            else if (command == "peek")
                peek(cpu, rest);
            else if (command == "repeat")
                repeat(rest);
            else if ((command == "click" || command == "rightclick" || command == "key") &&
                     readPress(at.c_str(), button, press)) {
                presses.push_back(press);
                std::printf("-%s %s\n", command.c_str(), at.c_str());
            } else
                std::printf(
                    "go <frames>, click or rightclick <x,y[,frames]>, key <key[,frames]>, shot <file>, "
                    "peek <address> [dwords], screen <number> to go on until it's shown, with -play by its clicks, "
                    "repeat <times> <command>; <command>..., quit\n");
            std::fflush(stdout);
        }
        return false;
    }

private:
    uint64_t _until = 0;
    uint32_t _screen = 0; // or until this is shown
    bool _quit = false;
    std::deque<std::string> _waiting; // what repeat has still to do

    bool next(std::string &line) {
        if (_waiting.empty())
            return bool(std::getline(std::cin, line));
        line = _waiting.front();
        _waiting.pop_front();
        return true;
    }

    static void peek(const x86::Cpu &cpu, const std::string &what) {
        char *end = nullptr;
        const uint32_t address = uint32_t(std::strtoul(what.c_str(), &end, 0));
        const uint32_t count = std::max<uint32_t>(1, uint32_t(std::strtoul(end, nullptr, 0)));
        for (uint32_t i = 0; i < count && cpu.valid(address + 4 * i, 4); ++i) {
            if (i % 8 == 0)
                std::printf("%s%08x:", i ? "\n" : "", address + 4 * i);
            std::printf(" %08x", cpu.read32(address + 4 * i));
        }
        std::printf("\n");
    }

    void repeat(const std::string &what) {
        std::istringstream in(what);
        size_t times = 0;
        in >> times;
        std::vector<std::string> commands;
        for (std::string each; std::getline(in, each, ';');)
            commands.push_back(each);
        for (; times > 0; --times)
            _waiting.insert(_waiting.end(), commands.begin(), commands.end());
    }
};

// What the game's sound card and its movies play, by the game's clock: a
// hundredth of a second asked for each time one starts, as a card does. It's
// looked at as each stand-in is called and as the clock is moved on, so
// before the game writes anything new.
class SoundRecorder {
public:
    SoundRecorder(GameProcess &game, audio::Mixer &movies) : _output(game.directSound().output()), _movies(movies) {
        _sound.rate = 44100;
        _sound.channels = 2;
    }

    void recordTo(uint64_t ms) {
        constexpr int kBlock = 441;
        const std::lock_guard<std::mutex> lock(_mutex);
        while (_sound.frames() * 1000 <= ms * uint64_t(_sound.rate)) {
            const size_t had = _sound.samples.size();
            _sound.samples.resize(had + size_t(kBlock) * 2);
            _output->read(_sound.samples.data() + had, kBlock, _sound.rate);
            std::array<int16_t, size_t(kBlock) * 2> movie{};
            _movies.mix(movie.data(), kBlock);
            for (size_t i = 0; i < movie.size(); ++i) {
                int16_t &sample = _sound.samples[had + i];
                sample = int16_t(std::clamp(sample + movie[i], -32768, 32767));
            }
        }
    }

    const audio::Sound &sound() const { return _sound; }

private:
    std::shared_ptr<audio::OutputStream> _output;
    audio::Mixer &_movies;
    std::mutex _mutex;
    audio::Sound _sound;
};

int cmdRun(int argc, char **argv) {
    Options o;
    if (!readOptions(argc, argv, o)) {
        std::fprintf(stderr, "Those aren't its options: reluva-tool help ikusa lists them\n");
        return 2;
    }
    if (!o.wav.empty() && !o.instructionsPerMs) {
        std::fprintf(stderr, "-wav needs -fixed-clock: its sound goes by the game's clock\n");
        return 2;
    }
    // A line at a time: a long run is often stopped, and what it said so far is wanted.
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    if (!o.shots.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(o.shots, ec);
    }
    if (o.from && !saveScene(o.save, o.from, o.flags)) {
        std::fprintf(stderr, "can't write a saved game in %s\n", o.save.string().c_str());
        return 1;
    }
    audio::Mixer movies(44100);
    GameProcess game(o.game, o.save, &movies);
    x86::Cpu &cpu = game.cpu();
    x86::Win32Process &process = game.process();
    if (o.limit)
        cpu.setInstructionLimit(o.limit);
    const auto shown = [&process](const std::string &text) { return text::toUtf8(process.codePage(), text); };
    process.output = [&](const std::string &text) { std::printf("[program] %s\n", shown(text).c_str()); };
    process.messageBox = [&](const std::string &caption, const std::string &text) {
        std::printf("[message box] %s: %s\n", shown(caption).c_str(), shown(text).c_str());
    };
    if (o.files)
        process.fileOpened = [&](const std::string &path, bool found) {
            std::printf("[file] %s%s\n", shown(path).c_str(), found ? "" : "  (not found)");
        };
    std::atomic<uint64_t> idleMs{0};
    std::unique_ptr<SoundRecorder> recorder;
    if (!o.wav.empty())
        recorder = std::make_unique<SoundRecorder>(game, movies);
    if (o.instructionsPerMs) {
        process.milliseconds = [&] { return uint32_t(cpu.executed() / o.instructionsPerMs + idleMs); };
        process.idleTick = [&] {
            ++idleMs;
            if (recorder)
                recorder->recordTo(process.milliseconds());
        };
        process.fixedDate = x86::Win32Process::kTestDate;
    }
    game.directX().presentLate = o.presentLate;
    Console console;
    std::optional<ikusa::galaxyangel::AutoPlayer> player;
    if (o.autoplay)
        player.emplace(cpu, *o.autoplay, std::filesystem::exists(o.save / "save" / "ga01.sav"));
    std::optional<ikusa::galaxyangel::Resumer> resumer;
    if (o.resume > 0)
        resumer.emplace(o.resume);
    std::atomic<uint64_t> frames{0};
    auto speedFrom = std::chrono::steady_clock::now();
    game.directX().presented = [&](const x86::DirectX::Frame &f) {
        const uint64_t frame = ++frames;
        // On the fixed clock each frame waits for the screen's refresh, 60 a second.
        idleMs += frame * 1000 / 60 - (frame - 1) * 1000 / 60;
        if (o.speed && frame % o.speed == 0) {
            const auto now = std::chrono::steady_clock::now();
            std::printf("[speed] to frame %llu: %.1f a second; %u ms by the game's clock\n",
                        static_cast<unsigned long long>(frame),
                        double(o.speed) / std::max(std::chrono::duration<double>(now - speedFrom).count(), 1e-6),
                        process.milliseconds ? process.milliseconds() : 0);
            speedFrom = now;
        }
        if (player) {
            o.presses.erase(std::remove_if(o.presses.begin(), o.presses.end(),
                                           [&](const Press &p) { return p.frame + p.frames < frame; }),
                            o.presses.end());
            if (const auto press = player->next(frame);
                press && frame <= o.playUntil && (!o.console || console.letsPlay())) {
                Press p{frame + 2, press->frames, press->x, press->y, press->button};
                if (!press->key.empty()) {
                    p.button = -1;
                    x86::windowsKey(keyNamed(press->key), p.vk, p.scan);
                }
                o.presses.push_back(p);
            }
        }
        if (resumer) {
            using State = ikusa::galaxyangel::Resumer::State;
            if (const auto click = resumer->next(cpu))
                o.presses.push_back({frame + 2, 2, click->x, click->y, 0});
            if (resumer->state() != State::kLoading) {
                std::printf("saved game %d %s at frame %llu\n", o.resume,
                            resumer->state() == State::kLoaded ? "loaded" : "couldn't be loaded",
                            static_cast<unsigned long long>(frame));
                resumer.reset();
            }
        }
        for (const Press &p : o.presses) {
            const bool down = frame == p.frame;
            if (p.button >= 0 && frame + 1 == p.frame) {
                const auto area = process.clientArea(process.mainWindow());
                process.mouseMoveTo((area ? (*area)[0] : 0) + p.x, (area ? (*area)[1] : 0) + p.y);
            }
            if (!down && frame != p.frame + p.frames)
                continue;
            if (p.button >= 0)
                process.mouseButton(p.button, down);
            else
                process.key(p.vk, p.scan, down);
        }
        const auto wanted = [&o](uint64_t which) {
            return !o.shots.empty() && (o.shotFrames.empty() ? which % o.every == 0
                                                             : std::find(o.shotFrames.begin(), o.shotFrames.end(),
                                                                         which) != o.shotFrames.end());
        };
        game.directX().drawNothing = o.sketch && !wanted(frame + 1) && !(o.console && console.stopsAt(frame + 1));
        if (wanted(frame) && f.width > 0) {
            char name[32];
            std::snprintf(name, sizeof name, "frame_%05llu.tga", static_cast<unsigned long long>(frame));
            savePicture(f, o.shots / name);
        }
        if ((o.until && frame >= o.until) || (o.console && !console.ask(frame, cpu, f, o.presses)))
            cpu.requestStop();
    };
    // The last stand-ins called, for where a failure was; with -log, every one.
    std::mutex callsMutex;
    std::deque<std::string> calls;
    cpu.nativeTrace = [&](x86::Cpu &c, const std::string &name) {
        if (recorder)
            recorder->recordTo(process.milliseconds());
        const std::lock_guard<std::mutex> lock(callsMutex);
        if (calls.empty() || calls.back() != name) {
            if (o.log)
                std::printf("[call] %s from %s\n", name.c_str(), where(game, c.read32(c.reg[x86::Cpu::ESP])).c_str());
            calls.push_back(name);
        }
        if (calls.size() > 30)
            calls.pop_front();
    };

    if (Error e = game.load()) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    std::printf("not stood in for: %zu functions", process.missingImports().size());
    for (const std::string &name : process.missingImports())
        std::printf(" %s", name.c_str());
    std::printf("\n");
    uint32_t exitCode = 0;
    const Error e = game.run(exitCode);
    const unsigned long long count = frames.load();
    if (recorder) {
        if (!writeFile(o.wav, audio::encodePcmWav(recorder->sound())))
            std::fprintf(stderr, "can't write %s\n", o.wav.string().c_str());
        std::printf("sound: %.3f seconds\n", double(recorder->sound().frames()) / recorder->sound().rate);
    }
    if (console.quit() || (o.until && count >= o.until)) {
        std::printf("stopped at frame %llu\n", count);
        return 0;
    }
    if (e) {
        std::printf("failed after %llu instructions and %llu frames, at %s: %s\nlast stand-ins called:",
                    static_cast<unsigned long long>(cpu.executed()), count,
                    where(game, cpu.faultEip ? cpu.faultEip : cpu.eip).c_str(), e.message.c_str());
        for (const std::string &name : calls)
            std::printf(" %s", name.c_str());
        std::printf("\n");
        return 1;
    }
    std::printf("the program exited with %u after %llu frames\n", exitCode, count);
    return 0;
}

const tool::Commands kCommands(
    "ikusa",
    {
        {"run",
         "<game folder> [-save folder] [-until frame] [-click frame@x,y[,frames]]... [-rightclick frame@x,y[,frames]]... "
         "[-key frame@key[,frames]]... [-shots folder] [-every frames] [-shot frame]... [-fixed-clock instructions-per-ms] "
         "[-wav file] (what it plays, with -fixed-clock) "
         "[-limit instructions] [-speed frames] [-present-late] [-sketch] [-files] [-log] [-console] "
         "[-play seed [-play-until frame] [-from scene [-flag number]...]] "
         "[-continue row]",
         "run Galaxy Angel's program in the x86 emulator, input given by the frame, and "
         "say how far it gets; -console asks what to press every few frames, and -present-late "
         "draws each frame while the program makes the next, as the player has it; -sketch leaves undrawn what isn't kept; "
         "-play has it play itself from the first saved game, or a new one if there's none, its answers picked by the "
         "seed, to -play-until's frame; -from starts it at a scene, by its number, with the story's flags given by "
         "-flag set, from a saved game it writes in the save folder; -continue loads the saved game in that row first, "
         "as Continue Game does",
         cmdRun},
    });

} // namespace
