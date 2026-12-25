// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Wheel of Fortune command that plays what tools/wof-re/screens.py
// recorded again, with the same keys, from the title on, and compares every
// screen and sound, when each came, and what the game kept at the end.

#include "common/events.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/wof/formats/champions.h"
#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game/game.h"
#include "engines/wof/game_data.h"
#include "engines/wof/tools/recording.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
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
    case wof::TuneId::kTitle:
        return "playTitle";
    default:
        return "?";
    }
}

// The original's timer is stopped now and then: its ticks are counted from the
// first screen after each time it's started, and there are none while it's stopped.
struct Moment {
    size_t part = 0; // how often it had been started or stopped
    bool timed = false;
    int tick = 0;
};

struct Shown {
    Moment at;
    int frame = 0;               // the original's
    std::vector<uint8_t> pixels; // Reluva's
};

struct Sound {
    Moment at;
    std::string name;
};

// Silencing it when nothing has played since the last time isn't heard.
void hear(std::vector<Sound> &sounds, Sound sound) {
    if (sound.name != kSilence || (!sounds.empty() && sounds.back().name != kSilence))
        sounds.push_back(std::move(sound));
}

struct Pressed {
    size_t shown = 0; // how many screens had been shown
    int tick = 0;     // since the last of them
    uint32_t key = 0;
    bool thrownAway = false; // it came while nothing was asked
    int seed = -1;           // what it gave the random numbers, if it did
};

// What was played, from the title on.
struct Recorded {
    std::vector<Shown> screens;
    std::vector<Sound> sounds;
    std::vector<Pressed> keys;
    bool left = false; // whether it was left, or only the recording ended
    int rest = 0;      // the ticks from the last screen to the last that was recorded
};

uint32_t keyOf(int code) {
    switch (code) {
    case 0x148:
        return key::kUp;
    case 0x14b:
        return key::kLeft;
    case 0x14f:
        return key::kEnd;
    case 0x150:
        return key::kDown;
    case 0x153:
        return key::kDelete;
    default:
        if (code >= 0x13b && code <= 0x144)
            return key::kF1 + uint32_t(code - 0x13b);
        return uint32_t(code >= 'A' && code <= 'Z' ? code - 'A' + 'a' : code);
    }
}

Recorded readGames(const wof::Recording &recording) {
    Recorded all;
    std::vector<Shown> &screens = all.screens;
    Moment now;
    int seed = -1;
    for (const wof::RecordedLine &line : recording.lines()) {
        const std::string &kind = line.kind();
        now.tick = line.number(1);
        if (kind == "timer") {
            ++now.part;
            now.timed = line.number(2) != 0;
        } else if (kind == "screen") {
            // One that was gone within its tick was never seen.
            if (now.timed && !screens.empty() && screens.back().at.part == now.part &&
                screens.back().at.tick == now.tick)
                screens.pop_back();
            if (screens.empty() || screens.back().frame != line.number(2))
                screens.push_back({now, line.number(2), {}});
        } else if (kind == "sound") {
            hear(all.sounds, {now, line.text(2)});
        } else if (kind == "seed") {
            seed = line.number(2);
        } else if (kind == "key" || kind == "typed") {
            size_t shown = screens.size();
            while (now.timed && shown > 0 && screens[shown - 1].at.part == now.part &&
                   screens[shown - 1].at.tick >= now.tick)
                --shown;
            const bool since = now.timed && shown > 0 && screens[shown - 1].at.part == now.part;
            const bool taken = kind == "key";
            all.keys.push_back({shown, since ? now.tick - screens[shown - 1].at.tick : 0, keyOf(line.number(2)), !taken,
                                taken ? seed : -1});
            if (taken)
                seed = -1;
        } else if (kind == "left" || kind == "stopped") {
            all.left = kind == "left";
            all.rest = screens.empty() ? 0 : now.tick - 1 - screens.back().at.tick;
        }
    }
    return all;
}

class Replay {
public:
    Replay(const wof::GameData &data, const wof::Recording &recording)
        : _recording(recording), _puzzles(data.puzzles), _champions(data.champions),
          _game(data, {[this](wof::TuneId id) { note(soundName(id)); }, [this] { note(kSilence); }},
                {[this](const wof::Puzzles &puzzles) { _puzzles = puzzles; },
                 [this](const std::vector<wof::Champion> &champions) { _champions = champions; }}) {}

    // Plays them, and says what first differs from the recorded ones, or nothing if they're the same.
    std::string play(const Recorded &recorded) {
        run(recorded);
        const std::vector<Shown> &theirs = recorded.screens;
        // What tick a part begins at, theirs and ours: its first screen's.
        std::vector<std::pair<int, int>> starts;
        const auto begins = [&](size_t part) { return part < starts.size() ? starts[part] : std::pair(0, 0); };
        for (size_t i = 0; i < std::min(theirs.size(), _shown.size()); ++i) {
            const Moment &at = theirs[i].at;
            while (starts.size() <= at.part)
                starts.emplace_back(at.tick, _shown[i].at.tick);
            const auto [from, ourFrom] = begins(at.part);
            const std::string where = described("screen", i, at, at.tick - from, _shown[i].at.tick - ourFrom);
            const Surface frame = _recording.frame(theirs[i].frame);
            int pixels = 0;
            for (size_t p = 0; p < frame.pixels.size(); ++p)
                pixels += frame.pixels[p] != _shown[i].pixels[p];
            if (pixels) {
                Surface ours = frame;
                ours.pixels = _shown[i].pixels;
                _recording.save("ours.png", ours);
                _recording.save("theirs.png", frame);
                return where + ": " + std::to_string(pixels) + " pixels";
            }
            if (at.timed && at.tick - from != _shown[i].at.tick - ourFrom)
                return where;
        }
        for (size_t i = 0; i < std::min(recorded.sounds.size(), _sounds.size()); ++i) {
            const Sound &sound = recorded.sounds[i];
            const auto [from, ourFrom] = begins(sound.at.part);
            const int tick = sound.at.tick - from;
            const int ours = _sounds[i].at.tick - ourFrom;
            if (sound.name != _sounds[i].name || (sound.at.timed && tick != ours))
                return described("sound", i, sound.at, tick, ours) + ": " + sound.name + ", ours " + _sounds[i].name;
        }
        if (theirs.size() != _shown.size())
            return std::to_string(theirs.size()) + " screens, ours " + std::to_string(_shown.size());
        if (recorded.sounds.size() != _sounds.size())
            return std::to_string(recorded.sounds.size()) + " sounds, ours " + std::to_string(_sounds.size());
        if (recorded.left != _game.left())
            return recorded.left ? "it was left, ours goes on" : "ours was left";
        return {};
    }

    // What's in the original's files at the end, against what Reluva would have saved.
    std::string compareKept(const std::filesystem::path &files) const {
        std::vector<uint8_t> bytes;
        const auto puzzles = fs::findFile(files, "ANSWERS.DAT");
        if (!puzzles || !readFile(*puzzles, bytes) || bytes != _puzzles.bytes())
            return "the puzzles marked as used differ";
        std::vector<wof::Champion> champions;
        const auto list = fs::findFile(files, "CLIST.DAT");
        if (list && (!readFile(*list, bytes) || wof::readChampions(bytes, champions)))
            return "its champions can't be read";
        const auto same = [](const wof::Champion &a, const wof::Champion &b) {
            return a.name == b.name && a.visits == b.visits && a.winnings == b.winnings;
        };
        if (!std::equal(champions.begin(), champions.end(), _champions.begin(), _champions.end(), same))
            return "the champions differ";
        return {};
    }

private:
    static std::string described(const std::string &what, size_t i, const Moment &at, int tick, int ours) {
        return what + " " + std::to_string(i) + ", part " + std::to_string(at.part) +
               (at.timed ? ", at tick " + std::to_string(tick) + ", ours at " + std::to_string(ours)
                         : std::string(", untimed"));
    }

    void note(const char *name) { hear(_sounds, {{0, true, _tick}, name}); }

    // Whether the original's timer is stopped, and nothing is timed: as it asks who plays.
    bool isUntimed() const {
        const wof::Question asked = _game.question();
        return asked == wof::Question::kPeople || asked == wof::Question::kReturning ||
               asked == wof::Question::kChampion || asked == wof::Question::kName;
    }

    void run(const Recorded &recorded) {
        _game.start(0);
        // Until it's stuck, too.
        constexpr int kStuck = 64 * 60;
        size_t pressed = 0;
        while (!_game.left()) {
            const uint64_t ms = wof::ticksToMs(uint64_t(_tick));
            while (pressed < recorded.keys.size() && isDue(recorded.keys[pressed]) && !_game.left())
                press(recorded.keys[pressed++], ms);
            _game.update(ms);
            look();
            const int quiet = _tick - _shown.back().at.tick;
            if (quiet >= kStuck || (!recorded.left && pressed == recorded.keys.size() && quiet >= recorded.rest &&
                                    _shown.size() >= recorded.screens.size()))
                return;
            ++_tick;
        }
    }

    void press(const Pressed &press, uint64_t ms) {
        // One that's thrown away came before what's begun in this tick.
        if (press.thrownAway && !isUntimed())
            return _game.handleKey(press.key, ms ? ms - 1 : 0);
        _game.update(ms);
        if (press.seed >= 0)
            _game.chance().waitedMs = uint64_t(press.seed);
        const bool untimed = isUntimed();
        _game.handleKey(press.key, ms);
        // Else only the last screen of a tick is seen.
        if (untimed || isUntimed())
            look();
    }

    void look() {
        if (_shown.empty() || _shown.back().pixels != _game.screen().pixels)
            _shown.push_back({{0, true, _tick}, 0, _game.screen().pixels});
    }

    bool isDue(const Pressed &press) const {
        return _shown.size() > press.shown ||
               (_shown.size() == press.shown && _tick >= press.tick + (press.shown ? _shown.back().at.tick : 0));
    }

    const wof::Recording &_recording;
    // As they were last saved.
    wof::Puzzles _puzzles;
    std::vector<wof::Champion> _champions;
    std::vector<Shown> _shown;
    std::vector<Sound> _sounds;
    int _tick = 0;
    wof::Game _game;
};

int cmdGames(int argc, char **argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool wof games <game folder> <recording folder>\n");
        return 2;
    }
    wof::GameData data;
    if (const Error e = data.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    const std::filesystem::path folder = argv[3];
    wof::Recording recording;
    if (!recording.open(folder, "games.txt")) {
        std::fprintf(stderr, "%s: holds no recording of a game\n", argv[3]);
        return 1;
    }
    const Recorded recorded = readGames(recording);
    Replay replay(data, recording);
    std::string difference = replay.play(recorded);
    if (difference.empty())
        difference = replay.compareKept(folder / "files");
    std::printf("%zu keys, %zu screens, %zu sounds, %s; %s%s\n", recorded.keys.size(), recorded.screens.size(),
                recorded.sounds.size(), recorded.left ? "left" : "cut short",
                difference.empty() ? "the same" : "differs: ", difference.c_str());
    return difference.empty() ? 0 : 1;
}

const Commands kCommands("wof", {{"games", "<game folder> <recording folder>",
                                  "play what tools/wof-re/screens.py recorded, and compare", cmdGames}});

} // namespace
