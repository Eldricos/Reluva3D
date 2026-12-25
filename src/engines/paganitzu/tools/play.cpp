// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Paganitzu command that plays Part 1 without a screen, so
// that the saved game it leaves can be compared with the original's
// (docs/engines/paganitzu/games/paganitzu1/TESTING.md).

#include "common/save_replace.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/game/rules.h"
#include "engines/paganitzu/game/saved_game.h"
#include "engines/paganitzu/game/show.h"
#include "engines/paganitzu/game/state.h"
#include "engines/paganitzu/tools/support.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cinttypes>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::paganitzu;
using namespace reluva::tool;

constexpr uint32_t kSeed = 1;

/** What to do in one half step. */
struct Key {
    int step = 0;
    bool startAgain = false;
};

/** "R5 .3 F": a letter for a key, and in how many half steps on end it's held. */
std::optional<std::vector<Key>> readKeys(std::string_view text) {
    std::vector<Key> keys;
    for (size_t at = 0; at < text.size();) {
        Key key;
        switch (text[at++]) {
        case ' ':
            continue;
        case '.':
            break;
        case 'U':
            key.step = kStepUp;
            break;
        case 'D':
            key.step = kStepDown;
            break;
        case 'L':
            key.step = kStepLeft;
            break;
        case 'R':
            key.step = kStepRight;
            break;
        case 'F':
            key.startAgain = true;
            break;
        default:
            return std::nullopt;
        }
        int times = 0;
        while (at < text.size() && std::isdigit(static_cast<unsigned char>(text[at])))
            times = std::min(times * 10 + (text[at++] - '0'), 100000);
        keys.insert(keys.end(), size_t(std::max(times, 1)), key);
    }
    return keys;
}

/** Says what happens as it does. */
class Teller : public Show {
public:
    void wallBreaks(int cell) override { tell("a wall breaks in", cell); }
    void boulderMoves(int /*from*/, int to) override { tell("a boulder goes to", to); }
    void boulderSinks(int /*from*/, int to) override { tell("a boulder sinks in", to); }
    void doorOpens() override { std::printf("  the way out opens\n"); }
    void padMovesAl(int from) override { tell("a pad moves Al from", from); }
    void wigFlies(int cell) override { tell("the wig lands in", cell); }
    void pointsWon(int points) override { std::printf("  %d points won\n", points); }
    void lifeWon() override { std::printf("  a life won\n"); }
    void gemAppears(int cell) override { tell("a trapped spider leaves a gem in", cell); }
    void alAppears() override { std::printf("  a room starts\n"); }
    void alDies(Death death) override {
        constexpr std::array kBy{"a spider", "a snake", "a spear", "a wall"};
        std::printf("  Al is killed by %s\n", kBy.at(size_t(death)));
    }
    void message(int number) override { std::printf("  message %d\n", number); }
    void message(ProgramText text) override { std::printf("  the program's text %d\n", int(text)); }
    void messageInMiddle(int number) override { message(number); }
    void inscriptionFound(int number) override { std::printf("  an inscription, message %d\n", number); }

private:
    static void tell(const char *what, int cell) { std::printf("  %s cell %d\n", what, cell); }
};

/** Plays the keys, a half step each, to the last or till the game's over or won. */
class Player {
public:
    Player(const Rooms &rooms, State &state) : _state(state), _rules(state, rooms, _teller, kSeed) {}

    void startRoom(int number) {
        constexpr int kRoomCodes = 700;
        _rules.startGame();
        if (number != _state.roomNumber)
            _rules.enterCode(kRoomCodes + number);
        _rules.beginPass();
    }

    void resume() {
        _rules.resume();
        _rules.beginPass();
    }

    /** False once the game has ended. */
    bool half(const Key &key) {
        if (key.startAgain && !_rules.alIsHalfWay()) {
            if (!_rules.startAgain())
                return false;
            beginPass();
        }
        if (_state.dead) {
            _rules.deadHalf();
            return true;
        }
        Outcome outcome = _second ? _rules.secondHalf(key.step) : _rules.firstHalf(key.step);
        if (outcome == Outcome::kGoesOn && _second)
            outcome = _rules.endPass();
        if (outcome == Outcome::kWon)
            return false;
        if (_second || outcome != Outcome::kGoesOn)
            beginPass();
        else
            _second = true;
        return true;
    }

private:
    void beginPass() {
        _second = false;
        if (!_state.dead)
            _rules.beginPass();
    }

    State &_state;
    Teller _teller;
    Rules _rules;
    bool _second = false;
};

int cmdPlay(int argc, char **argv) {
    if (argc != 5 && argc != 6)
        return usage("play <game folder> <room or saved game> <keys> [<out.SAV>]");
    const Folder folder(argv[2]);
    if (!folder.part)
        return 1;
    if (folder.part->number != 1)
        return fail("only Part 1 can be played yet");
    Rooms rooms;
    if (!folder.read(".007", [&](const std::vector<uint8_t> &file) { return rooms.read(file); }))
        return 1;
    const auto keys = readKeys(argv[4]);
    if (!keys)
        return fail("a key is U, D, L or R, F to start the room again, or . for none, with how many half steps");

    State state;
    Player player(rooms, state);
    const std::string start = argv[3];
    if (start.find_first_not_of("0123456789") == std::string::npos) {
        const int number = int(parseNumber(argv[3]));
        if (number < 1 || number > 20)
            return fail("there's no room " + start);
        player.startRoom(number);
    } else {
        std::vector<uint8_t> file;
        if (Error err = reluva::readFile(std::filesystem::path(start), file) ? readState(file, state)
                                                                             : Error::fail("can't be read"))
            return fail(start + ": " + err.message);
        player.resume();
    }
    size_t played = 0;
    while (played < keys->size() && player.half((*keys)[played]))
        ++played;

    const std::vector<uint8_t> save = writeState(state);
    Checksum sum;
    std::ranges::for_each(save, [&](uint8_t byte) { sum.add(byte); });
    std::printf("%zu half steps: room %d, Al %s cell %d, score %d, lives %d, bonus %d, sum %016" PRIx64 "\n", played,
                state.roomNumber, state.dead ? "dead in" : "in", state.al, state.score, state.lives, state.bonus,
                sum.sum);
    if (argc == 6 && !replaceSaveFile(argv[5], save))
        return fail(std::string(argv[5]) + " can't be written");
    return 0;
}

const Commands kCommands("paganitzu",
                         {
                             {"play", "<game folder> <room or saved game> <keys> [<out.SAV>]",
                              "play Part 1 without a screen: keys as \"R5 .3 F\", each for so many half steps",
                              cmdPlay},
                         });

} // namespace
