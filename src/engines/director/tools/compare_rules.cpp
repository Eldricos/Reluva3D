// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Director command that checks Battlegammon's rules against
// the game's own library, Xtras/Notify.x32, run in the x86 emulator: both
// play the same games, and all they answer the scripts is compared.

#include "common/random.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "engines/director/battlegammon/rules.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::director;
using namespace reluva::director::battlegammon;

constexpr uint32_t kMemory = 64u << 20;
constexpr uint32_t kLinkedAt = 0x10000000;
constexpr uint32_t kState = 0x10033b00;
// Its random number, in the block its C runtime keeps for the thread (0x1000db80 gives it).
constexpr uint32_t kThreadBlock = 0x1000db80;
constexpr uint32_t kRandomInBlock = 0x14;

/** The game's library, its functions called by their addresses. */
class Original {
public:
    Error load(const std::filesystem::path &game, const std::filesystem::path &saves) {
        std::vector<uint8_t> dll;
        if (!readFile(game / "Xtras" / "Notify.x32", dll))
            return Error::fail("Xtras/Notify.x32 can't be read");
        _process.addDrive({'C', game, saves, 3, "", 0});
        _process.setProgram("Battlegammon.exe", "C:\\");
        _process.milliseconds = [this] { return seed; };
        provideForRuntime();
        const x86::Win32Process::Module *module = nullptr;
        if (Error err = _process.load("Notify.x32", dll, module))
            return err;
        _base = module->base;
        _text = _process.memory().alloc(kTextSize);
        return _process.attach(*module);
    }

    /** Calls a method of the game's state. A fault ends the comparison. */
    uint32_t call(uint32_t function, const std::vector<uint32_t> &arguments = {}) {
        uint32_t result = 0;
        _cpu.reg[x86::Cpu::ECX] = at(kState);
        if (const Error err = _cpu.call(at(function), arguments, result); err && !fault)
            fault = text::format("0x%08x: %s", function, err.message.c_str());
        return result;
    }
    /** Puts text in its memory: two at once at most. */
    uint32_t text(const std::string &text, int which = 0) {
        const uint32_t address = _text + uint32_t(which) * (kTextSize / 2);
        _cpu.writeString(address, text, kTextSize / 2);
        return address;
    }
    std::string textAt(uint32_t address) const { return address ? _cpu.string(address) : std::string(); }
    uint32_t random() {
        uint32_t block = 0;
        if (_cpu.call(at(kThreadBlock), {}, block))
            return 0;
        return _cpu.read32(block + kRandomInBlock);
    }

    uint32_t seed = 0;
    std::optional<std::string> fault;

private:
    static constexpr uint32_t kTextSize = 1024;

    // What its C runtime, a debug one, asks beside the usual. There's only one thread.
    void provideForRuntime() {
        const char *const kKernel = "KERNEL32.dll";
        _process.provideStdcall(kKernel, "TlsAlloc", 0, [this](x86::Cpu &) { return _values++; });
        _process.provideStdcall(kKernel, "TlsFree", 1, [](x86::Cpu &) { return 1u; });
        _process.provideStdcall(kKernel, "HeapValidate", 3, [](x86::Cpu &) { return 1u; });
        _process.provideStdcall(kKernel, "TlsGetValue", 1, [this](x86::Cpu &c) { return _threadValues[c.arg(0)]; });
        _process.provideStdcall(kKernel, "TlsSetValue", 2, [this](x86::Cpu &c) {
            _threadValues[c.arg(0)] = c.arg(1);
            return 1u;
        });
    }

    uint32_t at(uint32_t address) const { return address - kLinkedAt + _base; }

    x86::Cpu _cpu{kMemory};
    x86::Win32Process _process{_cpu};
    uint32_t _base = kLinkedAt;
    uint32_t _text = 0;
    uint32_t _values = 0;
    std::map<uint32_t, uint32_t> _threadValues;
};

/** Both, given the same commands. */
class Pair {
public:
    Pair(const std::filesystem::path &game, const std::filesystem::path &saves)
        : _saves(saves), _ours(game, saves, [this] { return theirs.seed; }) {}

    Value ask(const std::string &name, std::vector<Value> arguments = {}) {
        Value result;
        _ours.call(name, arguments, result);
        return result;
    }

    void start(int board, int black, int white) {
        static const char *const kNames[] = {"Canyon", "Desert", "Gothic"};
        ask("bgstart", {kNames[board - 1], black, "Player 1", white, "Computer"});
        theirs.call(0x10001a21, {1, uint32_t(board), uint32_t(black), theirs.text("Player 1"), uint32_t(white),
                                 theirs.text("Computer", 1)});
    }
    void changeView(bool is3D, bool right) {
        ask("bgchangeview", {is3D, right});
        theirs.call(0x10001db7, {is3D, right});
    }
    void changeTurn(bool onlyComputer) {
        ask("bgchangecourse", {onlyComputer});
        theirs.call(0x10004372, {onlyComputer});
    }
    void doubleStake(bool offers, bool takes) {
        ask("bgmaybedouble", {offers, takes});
        theirs.call(0x10004d86, {offers, takes});
    }
    void undo() {
        ask("bgprevstep");
        theirs.call(0x1000491c);
    }
    void next() {
        ask("bgnextstep");
        theirs.call(0x1000493b);
    }
    /** Tells where all pieces are, one of a player's somewhere else, and plays that. */
    void moveTo(int who, int number, const std::string &there) {
        for (int player = 0; player < kPlayers; ++player) {
            for (int i = 0; i < kPieces; ++i) {
                int x = 0;
                int y = 0;
                const std::string piece = ask("bggetstounposition", {player, i}).text();
                std::sscanf(piece.c_str(), "   Stone N%*d x= %d y= %d", &x, &y);
                const std::string at =
                    player == who && i == number ? there : std::to_string(x) + " " + std::to_string(y);
                ask("bgsetstounposition", {player, i, at});
                theirs.call(0x10005327, {uint32_t(player) + 1, uint32_t(i), theirs.text(at)});
            }
        }
        next();
    }

    /** The first thing they don't agree on; empty for none. */
    std::string difference() {
        if (theirs.fault)
            return "the library fails: " + *theirs.fault;
        const auto check = [this](const std::string &what, const std::string &own, const std::string &other) {
            if (_different.empty() && text::trim(own) != text::trim(other))
                _different = what + ": \"" + text::trim(own) + "\", the library \"" + text::trim(other) + "\"";
        };
        const auto theirText = [this](uint32_t function, const std::vector<uint32_t> &arguments = {}) {
            return theirs.textAt(theirs.call(function, arguments));
        };
        const auto theirNumber = [this](uint32_t function) { return std::to_string(theirs.call(function)); };
        _different.clear();
        check("the view", ask("bggetlabel").text(), theirText(0x1000522a));
        check("the message", ask("bggetmessage").text(), theirText(0x10005276));
        // The library's has a tenth number, of nothing: it gives its printf one too few.
        const std::string dice = theirText(0x10005263);
        check("the dice", ask("bggetrolldice").text(), dice.substr(0, text::trim(dice).rfind(' ')));
        check("the double", ask("bggetdouble").text(), theirText(0x10005250));
        check("the victory", ask("bggetwins").text(), theirText(0x1000523d));
        check("whether it goes on", ask("bggetautonext").text(), theirNumber(0x10005216));
        check("undo", ask("bggetundo").text(), theirNumber(0x1000344b));
        check("the piece moved", ask("bggetlastmovestoun").text(), theirText(0x100053a5));
        check("the random numbers", std::to_string(game().random()), std::to_string(theirs.random()));
        for (int i = 0; i < 4; ++i)
            check("a piece hit", ask("bggetlastbeatstoun", {i}).text(), theirText(0x10005385, {uint32_t(i)}));
        for (int who = 0; who < kPlayers; ++who) {
            check("a score", ask("bggetscopeplayer", {who}).text(), theirText(0x100052d5, {uint32_t(who) + 1}));
            for (int i = 0; i < kPieces; ++i)
                check("a piece", ask("bggetstounposition", {who, i}).text(),
                      theirText(0x1000534e, {uint32_t(who) + 1, uint32_t(i)}));
        }
        return _different;
    }

    /** Has both read the game ours wrote last. */
    void load() {
        ask("bgloadgame", {"ours.bbg"});
        theirs.call(0x10001e7e, {theirs.text("C:\\ours.bbg")});
    }
    /** Has both write the game, and compares the files. */
    std::string saveDifference() {
        ask("bgsavegame", {"ours"});
        theirs.call(0x1000227c, {theirs.text("C:\\theirs")});
        std::vector<uint8_t> own;
        std::vector<uint8_t> other;
        if (!readFile(_saves / "ours.bbg", own) || !readFile(_saves / "theirs.bbg", other))
            return "a saved game isn't there";
        clearAfterTexts(other);
        return own == other ? std::string() : "the saved games";
    }

    const Game &game() const { return _ours.game(); }
    Point placeOf(int who, int point) const { return _ours.placeOf(who, point, 0); }

    Original theirs;

private:
    // What follows a text's zero is left over from longer ones before it.
    static void clearAfterTexts(std::vector<uint8_t> &save) {
        const auto clear = [&save](size_t at, size_t size) {
            if (at + size > save.size())
                return;
            const auto end = save.begin() + ptrdiff_t(at + size);
            std::fill(std::find(save.begin() + ptrdiff_t(at), end, uint8_t{0}), end, uint8_t{0});
        };
        clear(24, 50);
        clear(82, 50);
        for (size_t position = 136; position < save.size(); position += 456)
            clear(position + 256, 200);
    }

    std::filesystem::path _saves;
    Rules _ours;
    std::string _different;
};

/** What was played. */
struct Tally {
    int commands = 0;
    int games = 0;
    int doubles = 0;
    int undone = 0;
    int loads = 0;
    int sevens = 0;
};

/** Whether the library is about to throw a 7, which ours doesn't. */
bool throwsSeven(uint32_t seed) {
    const int first = random::msvcRand(seed);
    const int second = random::msvcRand(seed);
    return first == 32767 || second == 32767;
}

/** A person's move: one of those allowed, or now and then one that needn't be. */
void movePiece(Pair &pair, std::mt19937 &luck) {
    const Game &game = pair.game();
    const int who = game.turn();
    Turn turn;
    turn.board = game.board();
    turn.dice.setLeft(game.diceLeft());
    const std::vector<Play> plays = turn.plays(who);
    const int number = int(random::below(luck, kPieces));
    if (plays.empty() || random::below(luck, 8) == 0) {
        const int x = int(random::below(luck, 640));
        const int y = int(random::below(luck, 480));
        pair.moveTo(who, number, std::to_string(x) + " " + std::to_string(y));
        return;
    }
    Play play = random::pick(luck, plays);
    // Both dice with one piece, at times.
    if (play.second.from == play.first.to && play.second.any() && random::below(luck, 2) == 0)
        play.first.to = play.second.to;
    const Point there = pair.placeOf(who, play.first.to);
    pair.moveTo(who, game.board().piecesBefore(who, play.first.from),
                std::to_string(there.x) + " " + std::to_string(there.y));
}

/** One command to both, such as the scripts would give now. */
void act(Pair &pair, std::mt19937 &luck, Tally &tally) {
    const Shown &shown = pair.game().shown();
    const uint32_t chance = random::below(luck, 100);
    if (shown.isWon) {
        pair.changeTurn(false);
    } else if (shown.isAsked) {
        pair.doubleStake(false, chance < 70);
        ++tally.doubles;
    } else if (chance < 2) {
        const bool is3D = random::below(luck, 2) != 0;
        const bool right = random::below(luck, 2) != 0;
        pair.changeView(is3D, right);
    } else if (chance < 6 && pair.game().canUndo()) {
        pair.undo();
        ++tally.undone;
    } else if (chance < 10 && shown.mayDouble) {
        pair.doubleStake(true, false);
        ++tally.doubles;
    } else if (pair.game().turnIsOver()) {
        pair.changeTurn(chance < 20);
    } else if (shown.goesOn) {
        pair.moveTo(kBlack, -1, {});
    } else {
        movePiece(pair, luck);
    }
}

/** Plays one game after another with the same players till two are won. False if they differ. */
bool playGames(Pair &pair, int number, Tally &tally) {
    std::mt19937 luck(static_cast<uint32_t>(number) + 1);
    pair.theirs.seed = uint32_t(number) * 7919 + 1;
    // Two people, one and the computer, or two computers, at each level.
    pair.start(number % 3 + 1, number / 4 % 4, number % 4);
    int won = 0;
    for (int step = 0; step < 4000 && won < 2; ++step) {
        std::string different = pair.difference();
        const bool isSaved = step % 40 == 39 || pair.game().shown().isWon;
        if (different.empty() && isSaved)
            different = pair.saveDifference();
        if (!different.empty()) {
            std::printf("game %d, after %d commands: %s\n", number, step, different.c_str());
            return false;
        }
        if (throwsSeven(pair.theirs.random())) {
            ++tally.sevens;
            break;
        }
        // Not at a turn's end: from there the library goes on with the opening board (rules.md, Saved games).
        if (isSaved && !pair.game().turnIsOver()) {
            pair.load();
            ++tally.loads;
        } else {
            act(pair, luck, tally);
        }
        ++tally.commands;
        won += pair.game().shown().isWon;
    }
    tally.games += won;
    return true;
}

int cmdRules(int argc, char **argv) {
    const int count = argc > 3 ? std::atoi(argv[3]) : 32;
    const int first = argc > 4 ? std::atoi(argv[4]) : 0;
    const std::filesystem::path saves =
        std::filesystem::temp_directory_path() / ("reluva-rules-" + std::to_string(first));
    std::error_code ignored;
    std::filesystem::create_directories(saves, ignored);
    Pair pair(argv[2], saves);
    if (const Error err = pair.theirs.load(argv[2], saves)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    Tally tally;
    bool isSame = true;
    for (int number = first; number < first + count; ++number)
        isSame = playGames(pair, number, tally) && isSame;
    std::filesystem::remove_all(saves, ignored);
    std::printf("%d games won, %d commands (%d doubles, %d undone, %d loaded), %d left at a 7: %s\n", tally.games,
                tally.commands, tally.doubles, tally.undone, tally.loads, tally.sevens,
                isSame ? "all as the library" : "not all as the library");
    return isSame ? 0 : 1;
}

const tool::Commands
    kCommands("director", {
                              {"rules", "<Battlegammon's folder> [games [first]]",
                               "play games by our rules and by the game's own library, and compare them", cmdRules},
                          });

} // namespace
