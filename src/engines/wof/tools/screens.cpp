// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Wheel of Fortune commands that compare Reluva's drawing
// with the original's memory, as tools/wof-re/screens.py records it.

#include "common/random.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/wof/game/screen.h"
#include "engines/wof/game_data.h"
#include "engines/wof/tools/recording.h"
#include "graphics/pc_font.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

// The letters as the PC has them in its ROM: 128 characters of 8 bytes.
int cmdFont(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool wof font <output file>\n");
        return 2;
    }
    std::vector<uint8_t> letters;
    for (int c = 0; c < 128; ++c)
        letters.insert(letters.end(), pc_font::glyph(char(c)).begin(), pc_font::glyph(char(c)).end());
    if (!writeFile(argv[2], letters)) {
        std::fprintf(stderr, "%s: couldn't be written\n", argv[2]);
        return 1;
    }
    return 0;
}

struct Shown {
    int frame = 0;
    int ticks = 0; // 0 for the last, which has no end
};

// One of the original's drawing functions as it ran.
struct Call : wof::RecordedLine {
    int before = 0;
    std::vector<Shown> shown = {};
};

std::vector<Call> readCalls(const wof::Recording &recording) {
    std::vector<Call> calls;
    for (const wof::RecordedLine &line : recording.lines()) {
        if (line.kind() != "<" && line.kind() != ">")
            calls.push_back({line, 0});
        else if (calls.empty())
            continue;
        else if (line.kind() == "<")
            calls.back().before = line.number(1);
        else
            calls.back().shown.push_back({line.number(1), line.number(2)});
    }
    return calls;
}

// Has Reluva draw the same. False if it doesn't know how.
bool drawCall(wof::Screen &screen, const Call &call, wof::Steps &steps) {
    const std::string &name = call.kind();
    if (name == "board") {
        auto seed = uint32_t(call.number(4));
        screen.drawBoard(call.board(1), call.text(2), call.number(3), seed);
    } else if (name == "alphabet") {
        screen.drawAlphabet();
    } else if (name == "scores") {
        screen.drawScores(call.players(1));
    } else if (name == "score") {
        screen.drawScore(call.players(2), call.number(1));
    } else if (name == "free") {
        screen.drawFreeSpins(call.players(2), call.number(1));
    } else if (name == "turn") {
        screen.drawTurn(call.players(2), call.number(1));
    } else if (name == "message") {
        screen.say(call.text(1));
    } else if (name == "messages") {
        screen.say(call.text(1), call.text(2));
    } else if (name == "bottom") {
        screen.sayAtFoot(call.text(1), call.text(2));
    } else if (name == "clock") {
        screen.startClock(call.number(1));
    } else if (name == "second") {
        screen.setClock(call.number(1));
        steps.push_back({[] {}, 0, wof::TuneId::kTick});
    } else if (name == "no-clock") {
        screen.clearClock();
    } else if (name == "mark") {
        if (call.number(1) == 6)
            screen.markTotal(call.number(2));
        else
            screen.mark(wof::Choice(call.number(1)));
    } else if (name == "entered") {
        screen.answerQuestion(call.text(1)[0], call.number(2) == 0);
    } else if (name == "checks") {
        screen.drawChecks();
    } else if (name == "wheel") {
        screen.introduceWheel(call.number(1));
    } else if (name == "spin") {
        auto seed = uint32_t(call.number(2));
        steps = screen.spin(call.number(1), random::msvcRand(seed) % wof::kSpinStarts);
    } else if (name == "call") {
        const std::string letter = call.text(2);
        if (!letter.empty())
            screen.eraseFromAlphabet(letter[0]);
        if (!letter.empty())
            steps = screen.reveal(call.board(1), letter, wof::Reveal::kCalled);
    } else if (name == "rest" || name == "chosen") {
        steps = screen.reveal(call.board(1), call.text(2), name == "rest" ? wof::Reveal::kRest : wof::Reveal::kChosen);
    } else if (name == "answer") {
        const std::string shown = call.text(2);
        screen.drawAnswer(call.board(1), [&](int column, int row) {
            return shown[size_t(row) * wof::kBoardColumns + size_t(column)] == 'S';
        });
    } else if (name == "type") {
        screen.drawTyped(call.number(2), call.number(1), call.text(3)[0]);
    } else if (name == "cursor") {
        if (!call.number(1)) {
            screen.eraseCursor(call.number(3), call.number(2));
            screen.drawGap(call.number(5), call.number(4));
        }
        screen.drawCursor(call.number(5), call.number(4));
    } else {
        return false;
    }
    return true;
}

struct Tally {
    int calls = 0;
    int screens = 0;
    int differing = 0;
    int pixels = 0;
    int ticks = 0;    // the most a screen stood longer or shorter
    int allTicks = 0; // the most a whole call took longer or shorter
};

int cmdScreens(int argc, char **argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool wof screens <game folder> <recording folder>\n");
        return 2;
    }
    wof::GameData data;
    if (const Error e = data.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    wof::Recording recording;
    if (!recording.open(argv[3], "calls.txt")) {
        std::fprintf(stderr, "%s: holds no recording\n", argv[3]);
        return 1;
    }
    const std::vector<Call> calls = readCalls(recording);

    wof::Screen screen(data);
    std::map<std::string, Tally> tallies;
    int differing = 0;
    for (const Call &call : calls) {
        Tally &tally = tallies[call.kind()];
        ++tally.calls;
        // What the game drew since by itself isn't Reluva's to answer for here.
        const Surface before = recording.frame(call.before);
        if (before.pixels.empty())
            continue;
        screen.surface().pixels = before.pixels;

        wof::Steps steps;
        if (!drawCall(screen, call, steps)) {
            std::fprintf(stderr, "%s: not known\n", call.kind().c_str());
            continue;
        }
        // Reluva's screens, each as long as it stands; steps that change nothing only add to it.
        std::vector<std::pair<std::vector<uint8_t>, int>> drawn = {{before.pixels, 0}};
        const auto look = [&](int ticks) {
            if (drawn.back().first != screen.surface().pixels) {
                // One that didn't stand was never seen.
                if (drawn.back().second == 0 && drawn.size() > 1)
                    drawn.pop_back();
                drawn.emplace_back(screen.surface().pixels, 0);
            }
            drawn.back().second += ticks;
        };
        if (steps.empty())
            look(0);
        for (const wof::Step &step : steps) {
            step.draw();
            look(step.ticks);
        }
        if (drawn.size() > 1)
            drawn.erase(drawn.begin());
        else if (call.shown.empty())
            drawn.clear();
        // The recording's end can cut its last call short.
        if (drawn.size() != call.shown.size() && &call != &calls.back())
            std::printf("%s: %zu screens, not %zu\n", call.kind().c_str(), drawn.size(), call.shown.size());
        int longer = 0;
        for (size_t i = 0; i < std::min(drawn.size(), call.shown.size()); ++i) {
            const Surface theirs = recording.frame(call.shown[i].frame);
            int pixels = 0;
            for (size_t p = 0; p < std::min(theirs.pixels.size(), drawn[i].first.size()); ++p)
                pixels += theirs.pixels[p] != drawn[i].first[p];
            ++tally.screens;
            tally.pixels += pixels;
            if (call.shown[i].ticks) {
                const int by = drawn[i].second - call.shown[i].ticks;
                tally.ticks = std::max(tally.ticks, std::abs(by));
                longer += by;
                tally.allTicks = std::max(tally.allTicks, std::abs(longer));
            }
            if (!pixels)
                continue;
            ++tally.differing;
            if (differing++ < 4) {
                Surface ours = theirs;
                ours.pixels = drawn[i].first;
                recording.save("ours-" + std::to_string(differing) + ".png", ours);
                recording.save("theirs-" + std::to_string(differing) + ".png", theirs);
                std::printf("%s, screen %zu: %d pixels differ (ours-%d.png)\n", call.kind().c_str(), i, pixels,
                            differing);
            }
        }
    }
    for (const auto &[name, tally] : tallies)
        std::printf("%-9s %4d calls, %5d screens: %d differ, by %d pixels in all; "
                    "times differ by up to %d ticks a screen, %d a call\n",
                    name.c_str(), tally.calls, tally.screens, tally.differing, tally.pixels, tally.ticks,
                    tally.allTicks);
    std::printf("%d screens differ\n", differing);
    return differing ? 1 : 0;
}

const Commands kCommands("wof", {{"font", "<output file>",
                                  "save Reluva's letters as the PC's ROM has its own, for tools/wof-re/", cmdFont},
                                 {"screens", "<game folder> <recording folder>",
                                  "draw what tools/wof-re/screens.py recorded, and compare", cmdScreens}});

} // namespace
