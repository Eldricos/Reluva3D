// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool starcraft play: the game played as the engine plays it
// (host/player.h), with no window.

#include "audio/mixer.h"
#include "audio/wav.h"
#include "backends/networking/sockets/socket_net.h"
#include "common/net.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/starcraft/host/controls.h"
#include "engines/starcraft/host/game_process.h"
#include "engines/starcraft/host/player.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::starcraft;

constexpr int kRate = 22050;
constexpr double kPressSeconds = 0.1; // how long a click or a key is held

struct Timed {
    double at = 0;
    Event event;
    std::string shot; // the file for a picture, in place of an event
};

bool addStep(const std::string &line, double base, std::vector<Timed> &steps) {
    std::istringstream words(line);
    double at = 0;
    std::string what;
    if (!(words >> at >> what))
        return false;
    at += base;
    Timed step{at, {}, {}};
    if (what == "shot")
        return bool(words >> step.shot) && (steps.push_back(step), true);
    if (what == "stop") {
        step.event.type = EventType::kQuit;
        steps.push_back(step);
        return true;
    }
    if (what == "key") {
        std::string name;
        if (!(words >> name))
            return false;
        const input::KeyChord chord = input::keyChord("key:" + name);
        if (!chord.key)
            return false;
        std::vector<uint32_t> keys;
        for (const auto &[bit, key] : {std::pair(keymod::kCtrl, key::kLCtrl), std::pair(keymod::kShift, key::kLShift),
                                       std::pair(keymod::kAlt, key::kLAlt)})
            if (chord.mods & bit)
                keys.push_back(key);
        keys.push_back(chord.key);
        step.event.type = EventType::kKeyDown;
        for (const uint32_t key : keys) {
            step.event.key = key;
            steps.push_back(step);
        }
        step.event.type = EventType::kKeyUp;
        step.at += kPressSeconds;
        for (auto key = keys.rbegin(); key != keys.rend(); ++key) {
            step.event.key = *key;
            steps.push_back(step);
        }
        return true;
    }
    if (what == "type") {
        std::string text;
        std::getline(words >> std::ws, text);
        for (const char c : text) {
            step.event.key = uint8_t(c);
            for (const EventType type : {EventType::kKeyDown, EventType::kKeyUp}) {
                step.event.type = type;
                steps.push_back(step);
                step.at += kPressSeconds / 2;
            }
        }
        return true;
    }
    if (!(words >> step.event.mouseX >> step.event.mouseY))
        return false;
    step.event.type = EventType::kMouseMove;
    steps.push_back(step);
    if (what == "move")
        return true;
    if (what != "click" && what != "right" && what != "drag")
        return false;
    step.event.button = what == "right" ? MouseButton::kRight : MouseButton::kLeft;
    step.event.type = EventType::kMouseDown;
    step.at += kPressSeconds;
    steps.push_back(step);
    if (what == "drag") {
        if (!(words >> step.event.mouseX >> step.event.mouseY))
            return false;
        step.event.type = EventType::kMouseMove;
        step.at += kPressSeconds;
        steps.push_back(step);
    }
    step.event.type = EventType::kMouseUp;
    step.at += kPressSeconds;
    steps.push_back(step);
    return true;
}

bool save(const std::string &file, const std::vector<uint32_t> &pixels, int width, int height) {
    image::Image picture;
    picture.w = width;
    picture.h = height;
    for (const uint32_t v : pixels)
        for (const int shift : {16, 8, 0, 24})
            picture.rgba.push_back(shift == 24 ? 255 : uint8_t(v >> shift));
    return writeFile(file, image::encodePng(picture));
}

int cmdPlay(int argc, char **argv) {
    std::vector<std::filesystem::path> cds;
    std::string saveFolder;
    std::string script;
    std::string wavFile;
    double seconds = 60;
    std::map<std::string, std::string> settings;
    Network network;
    bool log = false;
    bool usage = argc < 3;
    for (int a = 3; a < argc; ++a) {
        const std::string option = argv[a];
        if (option == "-log")
            log = true;
        else if (a + 1 >= argc)
            usage = true;
        else if (option == "-cd")
            cds.emplace_back(argv[++a]);
        else if (option == "-save")
            saveFolder = argv[++a];
        else if (option == "-script")
            script = argv[++a];
        else if (option == "-wav")
            wavFile = argv[++a];
        else if (option == "-net" || option == "-peer") {
            net::Address address;
            usage |= !net::parseAddress(argv[++a], 0, address);
            network.sockets = net::systemSockets();
            if (option == "-net")
                network.address = address.ip;
            else
                network.broadcastTo.push_back(address.ip);
        } else if (option == "-set") {
            const std::string setting = argv[++a];
            const size_t equals = setting.find('=');
            usage |= equals == std::string::npos;
            settings[setting.substr(0, equals)] = equals == std::string::npos ? "" : setting.substr(equals + 1);
        } else if (option == "-for")
            seconds = std::atof(argv[++a]);
        else
            usage = true;
    }
    if (usage || saveFolder.empty()) {
        std::fprintf(
            stderr,
            "usage: reluva-tool starcraft play <game folder> -save <folder> [-cd <folder>]... "
            "[-for seconds] [-script file] [-set name=value] [-wav file] [-net this copy's address] [-peer another's] [-log]\n");
        return 2;
    }
    audio::Mixer mixer(kRate);
    std::vector<int16_t> sound;
    std::vector<uint32_t> pixels;
    int width = 0;
    int height = 0;
    int shown = 0;
    int counted = 0;
    double countedAt = 0;
    std::string error;
    std::vector<Timed> steps;
    std::ifstream commands;
    std::string unread;
    std::mutex logging;
    std::set<std::string> logged;
    const auto start = std::chrono::steady_clock::now();
    const auto now = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
    {
        if (log)
            network.log = [&](const std::string &line) {
                const std::lock_guard lock(logging);
                std::printf("%.1f network %s\n", now(), line.c_str());
            };
        Player player(argv[2], cds, saveFolder, &mixer, network);
        player.setSetup([&](GameProcess &game) {
            if (!log)
                return;
            game.process().fileOpened = [&](const std::string &path, bool found) {
                const std::lock_guard lock(logging);
                const std::string line = path + (found ? "" : " (not found)");
                if (logged.insert(line).second)
                    std::printf("%.1f file %s\n", now(), line.c_str());
            };
            game.process().output = [&](const std::string &text) {
                const std::lock_guard lock(logging);
                std::printf("%.1f says %s\n", now(), text.c_str());
            };
        });
        Controls controls(settings, [&player](const Event &ev) { player.input(ev); });
        player.start();
        while (now() < seconds && !player.finished(error)) {
            // The script is read as it's written to, each line's seconds counted from then.
            if (!script.empty() && !commands.is_open())
                commands.open(script);
            commands.clear();
            std::string line;
            const double read = now();
            for (char c = 0; commands.get(c);) {
                if (c != '\n') {
                    unread += c;
                    continue;
                }
                if (!unread.empty() && !addStep(unread, read, steps))
                    std::printf("not a step: %s\n", unread.c_str());
                unread.clear();
            }
            std::stable_sort(steps.begin(), steps.end(), [](const Timed &a, const Timed &b) { return a.at < b.at; });
            shown += player.frame(pixels, width, height);
            while (!steps.empty() && steps.front().at <= now()) {
                const Timed &step = steps.front();
                if (step.event.type == EventType::kQuit)
                    seconds = 0;
                else if (step.shot.empty())
                    controls.event(step.event);
                else if (!save(step.shot, pixels, width, height))
                    std::printf("can't write %s\n", step.shot.c_str());
                steps.erase(steps.begin());
            }
            if (width)
                controls.update(uint64_t(now() * 1000), {}, player.takesCommands(), width, height);
            if (const size_t due = size_t(now() * kRate); due > sound.size() / 2) {
                const size_t had = sound.size();
                sound.resize(due * 2);
                mixer.mix(&sound[had], int(due - had / 2));
            }
            if (now() - countedAt >= 10) {
                std::printf("%.0f: %.1f pictures a second, %d x %d\n", now(), (shown - counted) / (now() - countedAt),
                            width, height);
                std::fflush(stdout);
                counted = shown;
                countedAt = now();
            }
            player.waitForFrame(std::chrono::milliseconds(5));
        }
        std::printf("%s after %.1f s%s%s\n", player.finished(error) ? "ended" : "stopping", now(),
                    error.empty() ? "" : ": ", error.c_str());
    }
    std::printf("closed after %.1f s\n", now());
    audio::Sound heard;
    heard.rate = kRate;
    heard.channels = 2;
    heard.samples = std::move(sound);
    if (!wavFile.empty() && !writeFile(wavFile, audio::encodePcmWav(heard)))
        std::printf("can't write %s\n", wavFile.c_str());
    return error.empty() ? 0 : 1;
}

const tool::Commands kCommands(
    "starcraft",
    {
        {"play",
         "<game folder> -save <folder> [-cd <folder>]... [-for seconds] [-script file] [-set name=value] [-wav file] "
         "[-log]",
         "play the game as the engine does, with no window. A script's lines are a time and what to do: \"2 click x y\", "
         "right, move, \"drag x y x y\", \"key Enter\" (named as in Game Controls, Ctrl+1 too), \"type text\", \"shot file.png\", stop; lines "
         "can be added as it runs, their seconds counted from then",
         cmdPlay},
    });

} // namespace
