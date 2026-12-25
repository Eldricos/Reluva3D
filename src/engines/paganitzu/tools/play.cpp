// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Paganitzu command that plays a part without a screen, so
// that the saved game it leaves can be compared with the original's
// (docs/engines/paganitzu/games/paganitzu1/TESTING.md).

#include "common/save_replace.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/game/part_rules.h"
#include "engines/paganitzu/game/part_show.h"
#include "engines/paganitzu/game/part_state.h"
#include "engines/paganitzu/part1/rules.h"
#include "engines/paganitzu/part1/show.h"
#include "engines/paganitzu/part1/state.h"
#include "engines/paganitzu/part2/rules.h"
#include "engines/paganitzu/part2/show.h"
#include "engines/paganitzu/part2/state.h"
#include "engines/paganitzu/part3/rules.h"
#include "engines/paganitzu/part3/show.h"
#include "engines/paganitzu/part3/state.h"
#include "engines/paganitzu/parts.h"
#include "engines/paganitzu/tools/support.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cinttypes>
#include <cstdio>
#include <functional>
#include <memory>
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
    bool usesThing = false; ///< Part 2's amulet put down.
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
        case 'A':
            key.usesThing = true;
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
class Teller : public virtual PartShow {
public:
    void wallBreaks(int cell) override { tell("a wall breaks in", cell); }
    void boulderMoves(int /*from*/, int to) override { tell("a boulder goes to", to); }
    void boulderSinks(int /*from*/, int to) override { tell("a boulder sinks in", to); }
    void doorOpens() override { std::printf("  the way out opens\n"); }
    void pointsWon(int points) override { std::printf("  %d points won\n", points); }
    void lifeWon() override { std::printf("  a life won\n"); }
    void alAppears() override { std::printf("  a room starts\n"); }
    void message(ProgramText text) override { std::printf("  the program's text %d\n", int(text)); }

protected:
    static void tell(const char *what, int cell) { std::printf("  %s cell %d\n", what, cell); }
};

class Teller1 : public Teller, public part1::Show {
public:
    void padMovesAl(int from) override { tell("a pad moves Al from", from); }
    void wigFlies(int cell) override { tell("the wig lands in", cell); }
    void gemAppears(int cell) override { tell("a trapped spider leaves a gem in", cell); }
    void alDies(part1::Death death) override {
        constexpr std::array kBy{"a spider", "a snake", "a spear", "a wall"};
        std::printf("  Al is killed by %s\n", kBy.at(size_t(death)));
    }
    using Teller::message;
    void message(int number) override { std::printf("  message %d\n", number); }
    void messageInMiddle(int number) override { message(number); }
    void inscriptionFound(int number) override { std::printf("  an inscription, message %d\n", number); }
};

/** A part played by its keys, a half step each, till the game's over or won. */
class Player {
public:
    virtual ~Player() = default;
    virtual PartState &state() = 0;
    virtual PartRules &rules() = 0;
    /** For what goes by the clock. */
    virtual void halfPasses() {}

    void startRoom(int number) {
        rules().startGame();
        if (number != state().roomNumber) {
            state().roomNumber = number;
            rules().startRoom();
        }
        rules().beginPass();
    }

    void resume() {
        rules().resume();
        rules().beginPass();
    }

    /** False once the game has ended. */
    bool half(const Key &key) {
        halfPasses();
        if (key.startAgain && !rules().alIsHalfWay()) {
            if (!rules().startAgain())
                return false;
            beginPass();
        }
        if (key.usesThing && !rules().alIsHalfWay())
            rules().useThing();
        if (!passGoesOn()) {
            rules().deadHalf();
            return true;
        }
        Outcome outcome = _second ? rules().secondHalf(key.step) : rules().firstHalf(key.step);
        if (outcome == Outcome::kGoesOn && _second)
            outcome = rules().endPass();
        if (outcome == Outcome::kMiddleScene)
            rules().startAfterScene();
        if (outcome == Outcome::kWon)
            return false;
        if (_second || outcome != Outcome::kGoesOn)
            beginPass();
        else
            _second = true;
        return true;
    }

private:
    bool passGoesOn() { return !state().dead || rules().playsOnDead(); }
    void beginPass() {
        _second = false;
        if (passGoesOn())
            rules().beginPass();
    }

    bool _second = false;
};

class Player1 : public Player {
public:
    explicit Player1(const Rooms &rooms) : _rules(_state, rooms, _teller, kSeed) {}
    PartState &state() override { return _state; }
    PartRules &rules() override { return _rules; }

private:
    part1::State _state;
    Teller1 _teller;
    part1::Rules _rules;
};

class Teller2 : public Teller, public part2::Show {
public:
    uint64_t tick() const override { return _tick; }
    void halfPasses() { _tick += kHalfTicks; }

    void cellsTurn(std::span<const int> cells) override {
        for (const int cell : cells)
            tell("something else is in", cell);
    }
    void leverMoves(int cell) override { tell("a lever moves in", cell); }
    void alDies() override { std::printf("  Al dies\n"); }
    void hintFound(int room) override { std::printf("  room %d's hint\n", room); }
    void wallCloses(int cell) override { tell("a wall closes in", cell); }
    void alDreams(const std::function<bool()> & /*half*/) override { std::printf("  Al dreams\n"); }

private:
    static constexpr uint64_t kHalfTicks = 2;
    uint64_t _tick = 0;
};

class Player2 : public Player {
public:
    explicit Player2(const Rooms &rooms) : _rules(_state, rooms, _teller) {}
    PartState &state() override { return _state; }
    PartRules &rules() override { return _rules; }
    void halfPasses() override { _teller.halfPasses(); }

private:
    part2::State _state;
    Teller2 _teller;
    part2::Rules _rules;
};

class Teller3 : public Teller, public part3::Show {
public:
    using Teller::message;
    void message(int number) override { std::printf("  message %d\n", number); }
    void ballTaken(int cell) override { tell("a ball is taken from", cell); }
    void oozeGoes(int cell) override { tell("the ooze is gone from", cell); }
    void oneWayTurns(int cell) override { tell("a one-way passage turns in", cell); }
    void statueMoves(int /*from*/, int to) override { tell("a statue goes to", to); }
    void statuesBreak(std::span<const int> cells) override {
        for (const int cell : cells)
            tell("a statue breaks in", cell);
    }
    void curseTurns() override { std::printf("  the curse comes or goes\n"); }
    void alShoved(int from) override { tell("Al is shoved from", from); }
    void worldTurns() override { std::printf("  another world\n"); }
    void shooterFires(int cell) override { tell("a shot from", cell); }
    void alDies() override { std::printf("  Al dies\n"); }
    void wallsVanish(std::span<const int> cells) override {
        for (const int cell : cells)
            tell("a wall vanishes from", cell);
    }
    void oozeDrains() override { std::printf("  the ooze drains\n"); }
};

class Player3 : public Player {
public:
    explicit Player3(const Rooms &rooms) : _rules(_state, rooms, _teller, kSeed) {}
    PartState &state() override { return _state; }
    PartRules &rules() override { return _rules; }

private:
    part3::State _state;
    Teller3 _teller;
    part3::Rules _rules;
};

std::unique_ptr<Player> makePlayer(int part, const Rooms &rooms) {
    if (part == 1)
        return std::make_unique<Player1>(rooms);
    if (part == 2)
        return std::make_unique<Player2>(rooms);
    return std::make_unique<Player3>(rooms);
}

int cmdPlay(int argc, char **argv) {
    if (argc != 5 && argc != 6)
        return usage("play <game folder> <room or saved game> <keys> [<out.SAV>]");
    const Folder folder(argv[2]);
    if (!folder.part)
        return 1;
    Rooms rooms;
    if (!folder.read(".007", [&](const std::vector<uint8_t> &file) { return rooms.read(file); }))
        return 1;
    const auto keys = readKeys(argv[4]);
    if (!keys)
        return fail("a key is U, D, L or R, F to start the room again, A for an amulet, or . for none, with how many "
                    "half steps");

    const std::unique_ptr<Player> player = makePlayer(folder.part->number, rooms);
    PartState &state = player->state();
    const std::string start = argv[3];
    if (start.find_first_not_of("0123456789") == std::string::npos) {
        const int number = int(parseNumber(argv[3]));
        if (number < 1 || number > 20)
            return fail("there's no room " + start);
        player->startRoom(number);
    } else {
        std::vector<uint8_t> file;
        if (Error err =
                reluva::readFile(std::filesystem::path(start), file) ? state.load(file) : Error::fail("can't be read"))
            return fail(start + ": " + err.message);
        player->resume();
    }
    size_t played = 0;
    while (played < keys->size() && player->half((*keys)[played]))
        ++played;

    const std::vector<uint8_t> save = state.save();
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
                              "play a part without a screen: keys as \"R5 .3 F\", each for so many half steps",
                              cmdPlay},
                         });

} // namespace
