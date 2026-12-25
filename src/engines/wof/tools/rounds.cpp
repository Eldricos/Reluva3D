// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Wheel of Fortune command that plays the rounds
// tools/wof-re/screens.py recorded again, with the same keys, and compares
// every screen and sound, and when it came.

#include "common/events.h"
#include "devtools/tool.h"
#include "engines/wof/game/round_play.h"
#include "engines/wof/game/screen.h"
#include "engines/wof/game_data.h"
#include "engines/wof/tools/recording.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

// The original's, as screens.py names them.
constexpr const char *kSilence = "silence";
const char *soundName(wof::TuneId id) {
    switch (id) {
    case wof::TuneId::kTick:
        return "playTick";
    case wof::TuneId::kDing:
        return "playDing";
    case wof::TuneId::kTurnLost:
        return "playWrong";
    case wof::TuneId::kSolved:
        return "playApplause";
    default:
        return "?";
    }
}

struct Shown {
    int tick = 0;
    int frame = 0;               // the original's
    std::vector<uint8_t> pixels; // Reluva's
};

struct Sound {
    int tick = 0;
    std::string name;
};

struct Pressed {
    size_t shown = 0; // how many screens had been shown
    int tick = 0;     // since the last of them
    uint32_t key = 0;
    int seed = -1; // what it gave the random numbers, if it did
};

// A round as it was played.
struct Recorded {
    wof::RecordedLine start;
    std::vector<Shown> screens;
    std::vector<Sound> sounds;
    std::vector<Pressed> keys;
    int end = -1; // -1 if the recording ended first
};

uint32_t keyOf(int code) {
    if (code >= 0x13b && code <= 0x144)
        return key::kF1 + uint32_t(code - 0x13b);
    if (code >= 'A' && code <= 'Z')
        return uint32_t(code - 'A' + 'a');
    return code == 0x14b ? key::kLeft : code == 0x153 ? key::kDelete : code < 0x100 ? uint32_t(code) : key::kUp;
}

std::vector<Recorded> readRounds(const wof::Recording &recording) {
    std::vector<Recorded> rounds;
    int seed = -1;
    int start = 0;
    for (const wof::RecordedLine &line : recording.lines()) {
        const std::string &kind = line.kind();
        if (kind == "round")
            rounds.push_back({line, {}, {}, {}, -1});
        if (rounds.empty())
            continue;
        // Its time is from when it's first seen.
        if (kind == "screen" && rounds.back().screens.empty())
            start = line.number(1);
        Recorded &round = rounds.back();
        const int tick = line.number(1) - start;
        std::vector<Shown> &screens = round.screens;
        if (kind == "screen") {
            // One that was gone within its tick was never seen.
            if (!screens.empty() && screens.back().tick == tick)
                screens.pop_back();
            if (screens.empty() || screens.back().frame != line.number(2))
                screens.push_back({tick, line.number(2), {}});
        } else if (kind == "sound") {
            round.sounds.push_back({tick, line.text(2)});
        } else if (kind == "seed") {
            seed = line.number(2);
        } else if (kind == "key") {
            size_t shown = screens.size();
            while (shown > 0 && screens[shown - 1].tick >= tick)
                --shown;
            round.keys.push_back({shown, tick - (shown ? screens[shown - 1].tick : 0), keyOf(line.number(2)), seed});
            seed = -1;
        } else if (kind == "over") {
            round.end = tick;
        }
    }
    return rounds;
}

class Replay {
public:
    Replay(const wof::GameData &data, const wof::Recording &recording)
        : _data(data), _recording(recording), _screen(data) {
        // The title goes before a game: its letters are shown, which takes the hostess across.
        uint32_t seed = 1;
        _screen.drawBoard(data.program.titleBoard, "", -1, seed);
        for (const wof::Step &step :
             _screen.reveal(data.program.titleBoard, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", wof::Reveal::kRest))
            step.draw();
    }

    // Plays a round and says what first differs from the recorded one, or nothing if they're the same.
    std::string play(const Recorded &recorded, int number) {
        run(recorded);
        const auto at = [](const std::string &what, size_t i, int tick, int ours) {
            return what + " " + std::to_string(i) + " at tick " + std::to_string(tick) + ", ours at " +
                   std::to_string(ours);
        };
        const std::vector<Shown> &theirs = recorded.screens;
        for (size_t i = 0; i < std::min(theirs.size(), _shown.size()); ++i) {
            const std::string where = at("screen", i, theirs[i].tick, _shown[i].tick);
            const Surface frame = _recording.frame(theirs[i].frame);
            int pixels = 0;
            for (size_t p = 0; p < frame.pixels.size(); ++p)
                pixels += frame.pixels[p] != _shown[i].pixels[p];
            if (pixels) {
                const std::string name = "round-" + std::to_string(number);
                Surface ours = frame;
                ours.pixels = _shown[i].pixels;
                _recording.save(name + "-ours.png", ours);
                _recording.save(name + "-theirs.png", frame);
                return where + ": " + std::to_string(pixels) + " pixels";
            }
            if (theirs[i].tick != _shown[i].tick)
                return where;
        }
        for (size_t i = 0; i < std::min(recorded.sounds.size(), _sounds.size()); ++i) {
            const Sound &sound = recorded.sounds[i];
            if (sound.name != _sounds[i].name || sound.tick != _sounds[i].tick)
                return at("sound", i, sound.tick, _sounds[i].tick) + ": " + sound.name + ", ours " + _sounds[i].name;
        }
        if (theirs.size() != _shown.size())
            return std::to_string(theirs.size()) + " screens, ours " + std::to_string(_shown.size());
        if (recorded.sounds.size() != _sounds.size())
            return std::to_string(recorded.sounds.size()) + " sounds, ours " + std::to_string(_sounds.size());
        if (recorded.end >= 0 && recorded.end != _end)
            return "over at tick " + std::to_string(recorded.end) + ", ours at " + std::to_string(_end);
        return {};
    }

private:
    void run(const Recorded &recorded) {
        _shown.clear();
        _sounds.clear();
        _end = -1;
        int tick = 0;
        const auto note = [&](const char *name) { _sounds.push_back({tick, name}); };
        wof::RoundPlay play(_screen, _data.program, _chance,
                            {[&](wof::TuneId id) { note(soundName(id)); }, [&] { note(kSilence); }});
        wof::Puzzle puzzle;
        puzzle.rows = recorded.start.board(5);
        const auto &names = _data.program.categories;
        puzzle.category = int(std::find(names.begin(), names.end(), recorded.start.text(6)) - names.begin());
        if (size_t(puzzle.category) == names.size())
            return;
        wof::Players players = recorded.start.players(7);
        _chance.seed = uint32_t(recorded.start.number(3));
        play.start(puzzle, recorded.start.number(2), players, 0);

        // As far as the original's went, or until Reluva's is stuck.
        int last = recorded.screens.empty() ? 0 : recorded.screens.back().tick;
        if (!recorded.sounds.empty())
            last = std::max(last, recorded.sounds.back().tick);
        if (recorded.end >= 0)
            last = recorded.end + 1000;
        size_t pressed = 0;
        for (; tick <= last; ++tick) {
            const uint64_t ms = wof::ticksToMs(uint64_t(tick));
            play.update(ms);
            while (pressed < recorded.keys.size() && isDue(recorded.keys[pressed], tick)) {
                const Pressed &press = recorded.keys[pressed++];
                if (press.seed >= 0)
                    _chance.waitedMs = uint64_t(press.seed);
                play.handleKey(press.key, ms);
            }
            if (_shown.empty() || _shown.back().pixels != _screen.surface().pixels)
                _shown.push_back({tick, 0, _screen.surface().pixels});
            if (play.over()) {
                _end = tick;
                return;
            }
        }
    }

    bool isDue(const Pressed &press, int tick) const {
        return _shown.size() > press.shown ||
               (_shown.size() == press.shown && tick >= press.tick + (press.shown ? _shown.back().tick : 0));
    }

    const wof::GameData &_data;
    const wof::Recording &_recording;
    wof::Screen _screen;
    wof::Chance _chance;
    std::vector<Shown> _shown;
    std::vector<Sound> _sounds;
    int _end = -1;
};

int cmdRounds(int argc, char **argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool wof rounds <game folder> <recording folder>\n");
        return 2;
    }
    wof::GameData data;
    if (const Error e = data.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    wof::Recording recording;
    if (!recording.open(argv[3], "rounds.txt")) {
        std::fprintf(stderr, "%s: holds no recording of a round\n", argv[3]);
        return 1;
    }
    Replay replay(data, recording);
    int differing = 0;
    int number = 0;
    for (const Recorded &round : readRounds(recording)) {
        const std::string difference = replay.play(round, ++number);
        std::printf("round %d: %zu keys, %zu screens, %zu sounds, %s; %s%s\n", round.start.number(2) + 1,
                    round.keys.size(), round.screens.size(), round.sounds.size(),
                    round.end < 0 ? "cut short" : "solved",
                    difference.empty() ? "the same" : "differs: ", difference.c_str());
        differing += !difference.empty();
    }
    std::printf("%d rounds differ\n", differing);
    return differing ? 1 : 0;
}

const Commands kCommands("wof", {{"rounds", "<game folder> <recording folder>",
                                  "play the rounds tools/wof-re/screens.py recorded, and compare", cmdRounds}});

} // namespace
