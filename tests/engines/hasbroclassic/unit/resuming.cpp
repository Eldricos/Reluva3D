// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: the card games taken to a saved game
// (host/resuming.h), on a made-up program: its screens, and in place of
// each function called one that notes it was and brings up the next.

#include "emulation/x86/cpu.h"
#include "engines/hasbroclassic/host/resuming.h"

#include "tests/support/test.h"

#include <initializer_list>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::hasbroclassic;

namespace {

constexpr uint32_t kScreen = 0x701e9c;
constexpr uint32_t kSignIn = 0x6f5180;
constexpr uint32_t kGames = 0x7028ac;
constexpr uint32_t kStart = 0x7028e0;
constexpr uint32_t kMenu = 0x6f50b0;
constexpr uint32_t kBoxOpen = 0x6f514c;

constexpr uint32_t kGameObject = 0x200000;
constexpr uint32_t kGameFunctions = 0x210000;
constexpr uint32_t kMaySave = 0x220000; // a byte, for the game's answer
constexpr uint32_t kNotes = 0x230000;   // a count, and each function's letter
constexpr uint32_t kFrame = 0x2f0000;
constexpr uint32_t kStack = 0x300000;

class Program {
public:
    Program() : cpu(16u << 20) {
        cpu.write32(kScreen, kSignIn);
        cpu.write16(0x702886, 2); // players
        cpu.write16(0x5b0598, 9);
        function(0x560a1f, 'p', kScreen, kGames, 8);
        function(0x56457d, 'g', kScreen, kStart, 0);
        function(0x565494, 's', kScreen, kGameObject, 0);
        function(0x5604ed, 'o', kScreen, kMenu, 0);
        function(0x5606fd, 'c', kScreen, kGameObject, 0);
        function(0x55fe5e, 'l', kBoxOpen, 0, 0);
        cpu.write32(kGameObject, kGameFunctions);
        cpu.write32(kGameFunctions + 0x10, 0x240000);
        function(0x240000, 'd', kGameObject + 0x100, 0, 8);
        cpu.write32(kGameFunctions + 0x40, 0x250000);
        cpu.write8(0x250000, 0xa0); // mov al, [kMaySave]
        cpu.write32(0x250001, kMaySave);
        cpu.write8(0x250005, 0xc3);
        mainLoop();
    }

    // Whether what looks for a message is the main loop, or something else.
    void mainLoop(bool is = true) { cpu.write32(kFrame + 4, is ? 0x561762 : 0x5580a0); }

    // As many turns as asked, or until it's loaded or can't be; `ms` each.
    Error turns(Resuming &resuming, int count, uint32_t ms = 26) {
        for (int i = 0; i < count && !resuming.loaded(); ++i) {
            cpu.reg[x86::Cpu::ESP] = kStack;
            cpu.reg[x86::Cpu::EBP] = kFrame;
            if (Error e = resuming.turn(cpu, _clock += ms))
                return e;
        }
        return Error::success();
    }

    // The functions called so far.
    std::string called() const {
        std::string out;
        for (uint32_t i = 0; i < cpu.read32(kNotes); ++i)
            out += char(cpu.read8(kNotes + 4 + i));
        return out;
    }

    x86::Cpu cpu;

private:
    // At `at`, a function that notes `letter`, writes `value` to `to`, and
    // returns with `args` bytes off the stack.
    void function(uint32_t at, char letter, uint32_t to, uint32_t value, uint16_t args) {
        const auto bytes = [&](std::initializer_list<uint8_t> list) {
            for (const uint8_t b : list)
                cpu.write8(at++, b);
        };
        const auto word = [&](uint32_t v) {
            cpu.write32(at, v);
            at += 4;
        };
        bytes({0xa1}); // mov eax, [kNotes]
        word(kNotes);
        bytes({0xc6, 0x80}); // mov byte [eax + kNotes + 4], letter
        word(kNotes + 4);
        bytes({uint8_t(letter), 0xff, 0x05}); // inc dword [kNotes]
        word(kNotes);
        bytes({0xc7, 0x05}); // mov dword [to], value
        word(to);
        word(value);
        bytes({0xc2, uint8_t(args), 0});
    }

    uint32_t _clock = 1000;
};

SavedGame gameOf(int game) {
    SavedGame save;
    save.player = "Tom";
    save.game = game;
    save.variation = 1;
    save.players = 4;
    save.level = 2;
    return save;
}

void testToTheGame() {
    Program p;
    Resuming resuming(gameOf(0), 1);
    p.cpu.write16(0x70288c, 0);
    CHECK(!p.turns(resuming, 200));
    CHECK(p.called() == "pgs"); // the game isn't to be saved yet
    CHECK(p.cpu.read16(0x702884) == 1);
    CHECK(p.cpu.read16(0x702ff8) == 1 && p.cpu.read16(0x702ffc) == 4 && p.cpu.read16(0x5b0598) == 2);
    p.cpu.write8(kMaySave, 1);
    CHECK(!p.turns(resuming, 1));
    CHECK(p.called() == "pgso");
    // The menu stays until it's drawn.
    CHECK(!p.turns(resuming, 5));
    CHECK(p.called() == "pgso");
    CHECK(!p.turns(resuming, 20));
    CHECK(resuming.loaded());
    CHECK(p.called() == "pgsocl");
}

// Nothing is done from within a movie, or while a box is up.
void testOnlyFromTheMainLoop() {
    Program p;
    Resuming resuming(gameOf(0), 0);
    p.mainLoop(false);
    CHECK(!p.turns(resuming, 20));
    p.mainLoop();
    p.cpu.write8(kBoxOpen, 1);
    CHECK(!p.turns(resuming, 20));
    CHECK(p.called().empty());
    p.cpu.write8(kBoxOpen, 0);
    CHECK(!p.turns(resuming, 1));
    CHECK(p.called() == "p");
}

// Solitaire may be saved while it deals, but isn't loaded over then.
void testStillDealing() {
    Program p;
    Resuming resuming(gameOf(8), 0);
    p.cpu.write16(0x70288c, 8);
    p.cpu.write8(kMaySave, 1);
    p.cpu.write8(kGameObject + 8, 1);
    CHECK(!p.turns(resuming, 500));
    CHECK(p.called() == "pgs");
    p.cpu.write8(kGameObject + 8, 0);
    CHECK(!p.turns(resuming, 100));
    CHECK(p.called() == "pgsocl");
}

// Cribbage waits for two cards for the crib: they're chosen, and it's
// loaded over once it's the player's turn.
void testFirstDecision() {
    Program p;
    Resuming resuming(gameOf(6), 0);
    p.cpu.write16(0x70288c, 6);
    p.cpu.write16(kGameObject + 0xcc, 1);
    CHECK(!p.turns(resuming, 53)); // the three screens, and 50 turns for it to get going
    CHECK(p.called() == "pgsddd");
    p.cpu.write16(kGameObject + 0xcc, 2);
    CHECK(!p.turns(resuming, 200));
    CHECK(p.called() == "pgsddd");
    p.cpu.write8(kMaySave, 1);
    CHECK(!p.turns(resuming, 100));
    CHECK(p.called() == "pgsdddocl");
}

void testCantBe() {
    {
        Program p;
        Resuming resuming(gameOf(0), 2); // of two players, 0 and 1
        CHECK(bool(p.turns(resuming, 10)));
    }
    {
        // A box comes up instead: the file couldn't be read.
        Program p;
        Resuming resuming(gameOf(0), 0);
        p.cpu.write8(kMaySave, 1);
        p.cpu.write32(0x55fe5e + 0x18, 1); // what the load writes to kBoxOpen
        CHECK(bool(p.turns(resuming, 200)));
    }
    {
        Program p;
        Resuming resuming(gameOf(0), 0);
        CHECK(!p.turns(resuming, 80, 1000));
        CHECK(bool(p.turns(resuming, 20, 1000))); // a minute and a half, and still not the player's
        CHECK(p.called() == "pgs");
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("hasbroclassic.unit.resuming",
           {
               {"to the game", [](const std::filesystem::path &) { testToTheGame(); }},
               {"only from the main loop", [](const std::filesystem::path &) { testOnlyFromTheMainLoop(); }},
               {"still dealing", [](const std::filesystem::path &) { testStillDealing(); }},
               {"first decision", [](const std::filesystem::path &) { testFirstDecision(); }},
               {"can't be", [](const std::filesystem::path &) { testCantBe(); }},
           });
