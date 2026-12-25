// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Wheel of Fortune commands for whole games: one plays what tools/wof-re/screens.py
// recorded again, with the same keys, from the title on, and compares every
// screen and sound, when each came, and what the game kept at the end. It can
// save the keys, for the one that plays them without the recording.

#include "common/events.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/wof/formats/champions.h"
#include "engines/wof/formats/puzzles.h"
#include "engines/wof/game_data.h"
#include "engines/wof/tools/recording.h"
#include "engines/wof/tools/replay.h"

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

// What was played, from the title on.
struct Recorded {
    std::vector<wof::Shown> screens;
    std::vector<wof::Heard> sounds;
    wof::Session session;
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
    std::vector<wof::Shown> &screens = all.screens;
    wof::Moment now;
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
            wof::hear(all.sounds, {now, line.text(2)});
        } else if (kind == "seed") {
            seed = line.number(2);
        } else if (kind == "key" || kind == "typed") {
            size_t shown = screens.size();
            while (now.timed && shown > 0 && screens[shown - 1].at.part == now.part &&
                   screens[shown - 1].at.tick >= now.tick)
                --shown;
            const bool since = now.timed && shown > 0 && screens[shown - 1].at.part == now.part;
            const bool taken = kind == "key";
            all.session.keys.push_back({shown, since ? now.tick - screens[shown - 1].at.tick : 0, keyOf(line.number(2)),
                                        !taken, taken ? seed : -1});
            if (taken)
                seed = -1;
        } else if (kind == "left" || kind == "stopped") {
            all.session.left = kind == "left";
            all.session.rest = screens.empty() ? 0 : now.tick - 1 - screens.back().at.tick;
        }
    }
    all.session.screens = screens.size();
    return all;
}

std::string described(const std::string &what, size_t i, const wof::Moment &at, int tick, int ours) {
    return what + " " + std::to_string(i) + ", part " + std::to_string(at.part) +
           (at.timed ? ", at tick " + std::to_string(tick) + ", ours at " + std::to_string(ours)
                     : std::string(", untimed"));
}

// What first differs from the recorded games, or nothing if they're the same.
std::string compare(const Recorded &recorded, const wof::Recording &recording, const wof::Replay &replay) {
    const std::vector<wof::Shown> &theirs = recorded.screens;
    const std::vector<wof::Shown> &shown = replay.shown();
    const std::vector<wof::Heard> &heard = replay.heard();
    // What tick a part begins at, theirs and ours: its first screen's.
    std::vector<std::pair<int, int>> starts;
    const auto begins = [&](size_t part) { return part < starts.size() ? starts[part] : std::pair(0, 0); };
    for (size_t i = 0; i < std::min(theirs.size(), shown.size()); ++i) {
        const wof::Moment &at = theirs[i].at;
        while (starts.size() <= at.part)
            starts.emplace_back(at.tick, shown[i].at.tick);
        const auto [from, ourFrom] = begins(at.part);
        const std::string where = described("screen", i, at, at.tick - from, shown[i].at.tick - ourFrom);
        const Surface frame = recording.frame(theirs[i].frame);
        int pixels = 0;
        for (size_t p = 0; p < frame.pixels.size(); ++p)
            pixels += frame.pixels[p] != shown[i].pixels[p];
        if (pixels) {
            Surface ours = frame;
            ours.pixels = shown[i].pixels;
            recording.save("ours.png", ours);
            recording.save("theirs.png", frame);
            return where + ": " + std::to_string(pixels) + " pixels";
        }
        if (at.timed && at.tick - from != shown[i].at.tick - ourFrom)
            return where;
    }
    for (size_t i = 0; i < std::min(recorded.sounds.size(), heard.size()); ++i) {
        const wof::Heard &sound = recorded.sounds[i];
        const auto [from, ourFrom] = begins(sound.at.part);
        const int tick = sound.at.tick - from;
        const int ours = heard[i].at.tick - ourFrom;
        if (sound.name != heard[i].name || (sound.at.timed && tick != ours))
            return described("sound", i, sound.at, tick, ours) + ": " + sound.name + ", ours " + heard[i].name;
    }
    if (theirs.size() != shown.size())
        return std::to_string(theirs.size()) + " screens, ours " + std::to_string(shown.size());
    if (recorded.sounds.size() != heard.size())
        return std::to_string(recorded.sounds.size()) + " sounds, ours " + std::to_string(heard.size());
    if (recorded.session.left != replay.left())
        return recorded.session.left ? "it was left, ours goes on" : "ours was left";
    return {};
}

bool sameChampions(const std::vector<wof::Champion> &a, const std::vector<wof::Champion> &b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const wof::Champion &one, const wof::Champion &other) {
        return one.name == other.name && one.visits == other.visits && one.winnings == other.winnings;
    });
}

// What's in the original's files at the end, against what Reluva would have saved.
std::string compareKept(const std::filesystem::path &files, const wof::Replay &replay) {
    std::vector<uint8_t> bytes;
    const auto puzzles = fs::findFile(files, "ANSWERS.DAT");
    if (!puzzles || !readFile(*puzzles, bytes) || bytes != replay.puzzles().bytes())
        return "the puzzles marked as used differ";
    std::vector<wof::Champion> champions;
    const auto list = fs::findFile(files, "CLIST.DAT");
    if (list && (!readFile(*list, bytes) || wof::readChampions(bytes, champions)))
        return "its champions can't be read";
    return sameChampions(champions, replay.champions()) ? "" : "the champions differ";
}

// How many of its games have been played.
int countUsed(const wof::Puzzles &puzzles) {
    int used = 0;
    for (int game = 0; game < puzzles.games(); ++game)
        used += puzzles.used(game);
    return used;
}

// Saves what was pressed, to be played from the same start again.
bool saveSession(const char *file, const wof::GameData &data, const Recorded &recorded, const wof::Replay &replay) {
    const int used = countUsed(data.puzzles);
    if (used && used != data.puzzles.games()) {
        std::fprintf(stderr, "not saved: some of the puzzles were used before; fresh.py makes a copy without\n");
        return false;
    }
    wof::Session session = recorded.session;
    session.keys = replay.pressed();
    session.allUsed = used > 0;
    session.champions = data.champions;
    if (!session.write(file)) {
        std::fprintf(stderr, "can't write %s\n", file);
        return false;
    }
    return true;
}

int cmdGames(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool wof games <game folder> <recording folder> [<session file>]\n");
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
    wof::Replay replay(data);
    replay.play(recorded.session);
    std::string difference = compare(recorded, recording, replay);
    if (difference.empty())
        difference = compareKept(folder / "files", replay);
    std::printf("%zu keys, %zu screens, %zu sounds, %s; %s%s\n", recorded.session.keys.size(), recorded.screens.size(),
                recorded.sounds.size(), recorded.session.left ? "left" : "cut short",
                difference.empty() ? "the same" : "differs: ", difference.c_str());
    if (!difference.empty())
        return 1;
    return argc == 4 || saveSession(argv[4], data, recorded, replay) ? 0 : 1;
}

int cmdReplay(int argc, char **argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool wof replay <game folder> <session file>\n");
        return 2;
    }
    wof::GameData data;
    if (const Error e = data.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    wof::Session session;
    if (!session.read(argv[3])) {
        std::fprintf(stderr, "%s isn't what the games command saves\n", argv[3]);
        return 1;
    }
    for (int game = 0; game < data.puzzles.games(); ++game)
        data.puzzles.setUsed(game, session.allUsed);
    data.champions = session.champions;
    wof::Replay replay(data);
    replay.play(session);
    size_t heard = 0;
    for (size_t i = 0; i < replay.shown().size(); ++i) {
        const wof::Shown &shown = replay.shown()[i];
        for (; heard < replay.heard().size() && replay.heard()[heard].at.tick < shown.at.tick; ++heard)
            std::printf("%6d  %s\n", replay.heard()[heard].at.tick, replay.heard()[heard].name.c_str());
        std::printf("%6d  screen %s\n", shown.at.tick, wof::checksum(shown.pixels).c_str());
    }
    for (; heard < replay.heard().size(); ++heard)
        std::printf("%6d  %s\n", replay.heard()[heard].at.tick, replay.heard()[heard].name.c_str());
    for (const wof::Champion &champion : replay.champions())
        std::printf("champion %s, %d won, $%d\n", champion.name.c_str(), champion.visits, int(champion.winnings));
    std::printf("%zu keys, %zu screens, %zu sounds, %d games marked, %zu champions, %s\n", replay.pressed().size(),
                replay.shown().size(), replay.heard().size(), countUsed(replay.puzzles()), replay.champions().size(),
                replay.left() ? "left" : "cut short");
    return 0;
}

const Commands kCommands("wof",
                         {
                             {"games", "<game folder> <recording folder> [<session file>]",
                              "play what tools/wof-re/screens.py recorded, and compare; if it's the same, save its "
                              "keys for replay",
                              cmdGames},
                             {"replay", "<game folder> <session file>",
                              "play the keys the games command saved, and print a checksum of each screen", cmdReplay},
                         });

} // namespace
