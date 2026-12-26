// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Jedi engine command for the missions' music: what it tells
// its synthesizer as the mission turns into a fight and calms down.

#include "audio/imuse.h"
#include "devtools/tool.h"
#include "engines/jedi/game/mission_music.h"
#include "engines/jedi/pages/describe.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace audio = reluva::audio;
namespace jedi = reluva::jedi;

constexpr const char *kUsage =
    "usage: reluva-tool jedi music <install> <mission> [--picks <number>,...] [--speed <times>]\n"
    "                              [--volume <number>] <mood>:<ms>...\n"
    "  mission: its number, from 1\n"
    "  --picks: which of the places that a marker names to take, from 0, one after another;\n"
    "           without it, and after the last, the first\n"
    "  --speed: how many times as fast as written; 1 otherwise\n"
    "  --volume: the player's, of 127, which it is otherwise\n"
    "  mood: stalk or fight, or - for no change, and how long to play on then\n"
    "It writes each MIDI message in a line: the milliseconds, and its bytes in hex; and\n"
    "each marker it comes to, after #.\n";

int cmdMusic(int argc, char **argv) {
    std::vector<int> picks;
    std::vector<std::string> parts;
    double speed = 1;
    int volume = audio::kImuseMaxVolume;
    for (int i = 4; i < argc; ++i) {
        if (std::strcmp(argv[i], "--picks") == 0 && i + 1 < argc) {
            std::istringstream numbers(argv[++i]);
            for (std::string number; std::getline(numbers, number, ',');)
                picks.push_back(std::atoi(number.c_str()));
        } else if (std::strcmp(argv[i], "--speed") == 0 && i + 1 < argc) {
            speed = std::atof(argv[++i]);
        } else if (std::strcmp(argv[i], "--volume") == 0 && i + 1 < argc) {
            volume = std::clamp(std::atoi(argv[++i]), 0, audio::kImuseMaxVolume);
        } else {
            parts.emplace_back(argv[i]);
        }
    }
    if (argc < 4 || parts.empty()) {
        std::fprintf(stderr, "%s", kUsage);
        return 2;
    }
    jedi::GameFiles files;
    if (Error err = files.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }

    double now = 0; // milliseconds
    audio::ImuseSequencer sequencer([&now](uint8_t status, uint8_t data1, uint8_t data2) {
        std::printf("%.1f %02x %02x", now, status, data1);
        const bool isShort = (status & 0xe0) == 0xc0;
        std::printf(isShort ? "\n" : " %02x\n", data2);
    });
    size_t picked = 0;
    jedi::MissionTunes tunes([&](int count) {
        const int pick = picked < picks.size() ? picks[picked] : 0;
        ++picked;
        return std::clamp(pick, 0, count - 1);
    });
    tunes.open(files, std::atoi(argv[3]));
    sequencer.setSpeed(speed);
    sequencer.setVolume(volume);
    sequencer.onMarker([&](const std::string &marker) {
        const audio::ImuseSequencer::Place at = sequencer.place();
        std::printf("# %.1f at %d.%d.%d.%d: %s\n", now, at.track, at.measure, at.beat, at.tick, marker.c_str());
        tunes.pass(sequencer, marker);
    });
    for (const std::string &part : parts) {
        const size_t colon = part.find(':');
        const std::string mood = part.substr(0, colon);
        if (colon == std::string::npos || (mood != "stalk" && mood != "fight" && mood != "-")) {
            std::fprintf(stderr, "no such mood: %s\n%s", part.c_str(), kUsage);
            return 2;
        }
        if (mood != "-")
            tunes.setMood(sequencer, mood == "fight" ? jedi::MissionMood::kFight : jedi::MissionMood::kStalk);
        for (const double end = now + std::atof(part.c_str() + colon + 1); now < end;) {
            constexpr double kLeast = 1e-4;
            const double step = std::min(end - now, std::max(sequencer.untilNext() * 1000, kLeast));
            now += step;
            sequencer.advance(step / 1000);
        }
    }
    return 0;
}

const Commands kCommands("jedi", {{"music",
                                   "<install> <mission> [--picks <number>,...] [--speed <times>] "
                                   "[--volume <number>] <mood>:<ms>...",
                                   "what a mission's music tells its synthesizer", cmdMusic}});

} // namespace
