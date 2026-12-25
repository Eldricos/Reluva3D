// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/new_players.h"

#include "engines/wof/game/keys.h"

#include <cstddef>
#include <utility>

namespace reluva::wof {

NewPlayers::NewPlayers(Stage &stage, std::vector<Champion> &champions)
    : _stage(stage), _flow(stage.flow), _panels(stage.screen.surface(), stage.data), _champions(champions) {
}

// 0x1b11
void NewPlayers::start(Flow::Next done) {
    _done = std::move(done);
    _seat = 0;
    _panels.askPeople();
    _flow.ask(Question::kPeople, [this](uint32_t key) {
        if (key != kF1 && key != kF3 && key != kF5)
            return;
        _people = int(key - kF1) / 2 + 1;
        askNext();
    });
}

void NewPlayers::askNext() {
    if (_seat == _people)
        return nameComputers();
    if (_champions.empty())
        return askName();
    // 0x373c
    _panels.askReturning(_seat);
    _flow.ask(Question::kReturning, [this](uint32_t key) {
        if (key == kF1)
            askChampion();
        else if (key == kF3)
            askName();
    });
}

// Their place in the list (0x3802, 0x467d).

void NewPlayers::askChampion() {
    _panels.drawChampions(_champions);
    _panels.askChampion();
    _chosen = 0;
    _panels.markChampion(_chosen);
    _flow.ask(Question::kChampion, [this](uint32_t key) { choose(key); });
}

void NewPlayers::choose(uint32_t key) {
    const int count = int(_champions.size());
    if (key == key::kUp || key == key::kDown) {
        _panels.markChampion(_chosen);
        _chosen = (_chosen + (key == key::kDown ? 1 : count - 1)) % count;
        _panels.markChampion(_chosen);
    } else if (isReturn(key)) {
        const auto at = _champions.begin() + _chosen;
        const Champion person = std::exchange(*at, {});
        _champions.erase(at);
        _panels.clear();
        _stage.screen.restoreBoard();
        seat(person);
    } else if (key == kF1) {
        // The board is gone from here on, as in the original.
        _panels.clear();
        askName();
    }
}

// A new one's name (0x39fb).

void NewPlayers::askName() {
    _panels.askName(_seat);
    _letters.clear();
    _panels.drawStar(0);
    _flow.ask(Question::kName, [this](uint32_t key) { type(key); });
}

void NewPlayers::type(uint32_t key) {
    const int at = int(_letters.size());
    const char letter = letterOf(key);
    if (letter && at < int(kLongestChampion)) {
        _panels.eraseStar(at);
        _panels.drawLetter(at, letter);
        _letters += letter;
    } else if (key == key::kSpace && at < int(kLongestChampion) - 1) {
        _panels.eraseStar(at);
        _letters += ' ';
    } else if (!at) {
        return;
    } else if (isReturn(key)) {
        _panels.clearName();
        return seat({_letters});
    } else if (takesBack(key)) {
        _panels.eraseStar(at);
        _panels.eraseLetter(at - 1, _letters.back());
        _letters.pop_back();
    }
    _panels.drawStar(int(_letters.size()));
}

void NewPlayers::seat(const Champion &person) {
    // Free spins stay with the seat, from game to game.
    Player &player = _stage.players[size_t(_seat)];
    player = {person.name, false, 0, 0, player.freeSpins, person.visits, person.winnings};
    ++_seat;
    askNext();
}

// 0x392b
void NewPlayers::nameComputers() {
    const auto &names = _stage.data.program.computerNames;
    size_t next = size_t(_stage.chance.between(0, int(names.size()) - 1));
    for (size_t seat = size_t(_people); seat < _stage.players.size(); ++seat) {
        // Past any a person has, each looked at once.
        for (size_t person = 0; person < size_t(_people); ++person)
            while (names[next] == _stage.players[person].name)
                next = (next + 1) % names.size();
        Player &player = _stage.players[seat];
        player = {names[next], true, 0, 0, player.freeSpins};
        next = (next + 1) % names.size();
    }
    _done();
}

} // namespace reluva::wof
