// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/host/resuming.h"

#include <array>
#include <string>
#include <vector>

namespace reluva::hasbroclassic {

namespace {

// The screens, each an object of the program's, and which is up.
constexpr uint32_t kScreen = 0x701e9c;
constexpr uint32_t kSignInScreen = 0x6f5180;
constexpr uint32_t kGamesScreen = 0x7028ac;
constexpr uint32_t kStartScreen = 0x7028e0;
constexpr uint32_t kQuestionMenu = 0x6f50b0;

// What the screens have been set to, 16 bits each.
constexpr uint32_t kPlayer = 0x702884;
constexpr uint32_t kPlayerCount = 0x702886;
constexpr uint32_t kGame = 0x70288c;
constexpr uint32_t kVariation = 0x702ff8;
constexpr uint32_t kPlayersAtTable = 0x702ffc;
constexpr uint32_t kLevel = 0x5b0598;

constexpr uint32_t kBoxOpen = 0x6f514c; // a byte: one of its message boxes is up

// A button pressed on each: its menu's number and its own, or its own alone.
constexpr uint32_t kSignInPressed = 0x560a1f;
constexpr uint32_t kGamesPressed = 0x56457d;
constexpr uint32_t kStartPressed = 0x565494;
constexpr uint32_t kSignInMenu = 0x64;
constexpr uint32_t kSignInOn = 11;
constexpr uint32_t kFirstGame = 0x13; // and ten more for each after it (0x5b0230)
constexpr uint32_t kSinglePlayer = 10;

constexpr int kHearts = 4;
constexpr int kCribbage = 6;

// The ? menu, which has to be opened for it to see what may be done.
constexpr uint32_t kOpenQuestionMenu = 0x5604ed;
constexpr uint32_t kCloseQuestionMenu = 0x5606fd;
constexpr uint32_t kLoadGame = 0x55fe5e;

// In a screen's functions.
constexpr uint32_t kScreenPressed = 0x10; // given the menu and the button of it
constexpr uint32_t kScreenMaySave = 0x40; // whether its game is at a point to save

struct Button {
    uint16_t menu;
    uint16_t button;
};

// How a game just started is taken to a point where its own Load may be
// pressed, besides waiting until it may be saved. Places are in the game's
// object.
struct Opening {
    uint32_t dealing = 0; // a byte, set while it deals, for those that may be saved even then
    // The player's first decision is made for them, as the bid box or the
    // like would stay over the saved table: what the game is at then (16
    // bits), and what to press.
    uint32_t state = 0;
    uint16_t deciding = 0;
    std::vector<Button> decision = {}; // none: the saved table replaces it all
};

const Opening &openingOf(int game) {
    static const std::array<Opening, 9> kOpenings = {{
        {},                                                             // Gin Rummy
        {},                                                             // Free Parking
        {.state = 0x1b30, .deciding = 0x10, .decision = {{0x1b55, 1}}}, // Spades: Bid Is Nil
        {.dealing = 0x2ee},                                             // Rack-O
        {.state = 0x1de, .deciding = 4},                                // Hearts: the cards to pass
        {.state = 0x10, .deciding = 2, .decision = {{0x3ed, 4}}},       // Rook: Pass
        {.state = 0xcc,
         .deciding = 1,
         .decision = {{0x1ef, 0x13}, {0x1ef, 0x14}, {0x1ef, 2}}}, // Cribbage: two cards for the crib, Play
        {},                                                       // Mille Bornes
        {.dealing = 0x8},                                         // Solitaire
    }};
    return kOpenings[size_t(game)];
}

// Turns of the main loop for a game to get going after it's started, and
// after a decision: Rack-O isn't marked as dealing for its first 16 or so.
constexpr int kTurnsToSettle = 50;

// The menu is left open until it has been drawn: it's putting back what was
// under it that has the table drawn afresh, without which Solitaire's keeps
// the cards it had just dealt.
constexpr int kMenuTurns = 10;

// Where the main loop's own look for a message goes back to (0x561760).
constexpr uint32_t kMainLoop = 0x561762;

// The program's clock: far past the longest a game has taken to its first
// turn, as a computer player may have the first few.
constexpr uint32_t kLongest = 90000;

Error call(x86::Cpu &cpu, uint32_t function, uint32_t object, const std::vector<uint32_t> &args, uint32_t &result) {
    const uint32_t before = cpu.reg[x86::Cpu::ECX];
    cpu.reg[x86::Cpu::ECX] = object;
    const Error e = cpu.call(function, args, result);
    cpu.reg[x86::Cpu::ECX] = before;
    return e;
}

} // namespace

Error Resuming::turn(x86::Cpu &cpu, uint32_t ms) {
    if (_acting || loaded())
        return Error::success();
    if (!_begun) {
        _begun = true;
        _begunAt = ms;
    }
    if (ms - _begunAt > kLongest)
        return Error::fail("the game never came to where a saved game can be loaded");
    // Its movies and its changes of screen look for messages too, midway through something.
    const uint32_t caller = cpu.read32(cpu.reg[x86::Cpu::EBP] + 4);
    if (caller != kMainLoop || cpu.read8(kBoxOpen) != 0)
        return Error::success();
    _acting = true;
    Error e = act(cpu);
    _acting = false;
    return e;
}

Error Resuming::act(x86::Cpu &cpu) {
    const uint32_t screen = cpu.read32(kScreen);
    uint32_t result = 0;
    switch (_step) {
    case Step::kSignIn:
        if (screen != kSignInScreen)
            return Error::success();
        if (_player < 0 || _player >= cpu.read16(kPlayerCount))
            return Error::fail("its player isn't among those who have signed in");
        cpu.write16(kPlayer, uint16_t(_player));
        _step = Step::kChooseGame;
        return call(cpu, kSignInPressed, kSignInScreen, {kSignInMenu, kSignInOn}, result);
    case Step::kChooseGame:
        if (screen != kGamesScreen)
            return Error::success();
        _step = Step::kStartGame;
        return call(cpu, kGamesPressed, 0, {kFirstGame + 10 * uint32_t(_save.game)}, result);
    case Step::kStartGame:
        if (screen != kStartScreen || cpu.read16(kGame) != _save.game)
            return Error::success();
        cpu.write16(kVariation, uint16_t(_save.variation));
        cpu.write16(kPlayersAtTable, uint16_t(_save.players));
        cpu.write16(kLevel, uint16_t(_save.level));
        _step = Step::kDeal;
        return call(cpu, kStartPressed, 0, {kSinglePlayer}, result);
    case Step::kDeal:
        if (screen != 0 && screen != kStartScreen) {
            bool settled = false;
            if (Error e = settle(cpu, screen, settled); e || !settled)
                return e;
            _step = Step::kLoad;
            return call(cpu, kOpenQuestionMenu, kQuestionMenu, {}, result);
        }
        return Error::success();
    case Step::kLoad:
        if (++_turnsOfMenu < kMenuTurns)
            return Error::success();
        _step = Step::kLoaded;
        for (const uint32_t function : {kCloseQuestionMenu, kLoadGame})
            if (Error e = call(cpu, function, kQuestionMenu, {}, result))
                return e;
        // A box is up to say why not.
        return cpu.read8(kBoxOpen) != 0 ? Error::fail("the game wouldn't load it") : Error::success();
    case Step::kLoaded:
        break;
    }
    return Error::success();
}

Error Resuming::settle(x86::Cpu &cpu, uint32_t game, bool &settled) {
    settled = false;
    if (++_turnsOfGame < kTurnsToSettle)
        return Error::success();
    const Opening &opening = openingOf(_save.game);
    if (opening.dealing != 0 && cpu.read8(game + opening.dealing) != 0)
        return Error::success();

    const uint32_t functions = cpu.read32(game);
    uint32_t result = 0;
    if (Error e = call(cpu, cpu.read32(functions + kScreenMaySave), game, {}, result))
        return e;
    const bool maySave = (result & 0xff) != 0;
    if (opening.state == 0 || cpu.read16(game + opening.state) != opening.deciding) {
        settled = maySave;
        return Error::success();
    }
    // Hearts and Cribbage may not be saved at theirs; in the others it's the player's turn once they may.
    if (!maySave && _save.game != kHearts && _save.game != kCribbage)
        return Error::success();
    settled = opening.decision.empty();
    for (const Button &b : opening.decision)
        if (Error e = call(cpu, cpu.read32(functions + kScreenPressed), game, {b.menu, b.button}, result))
            return e;
    _turnsOfGame = 0;
    return Error::success();
}

} // namespace reluva::hasbroclassic
