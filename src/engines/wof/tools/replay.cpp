// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/tools/replay.h"

#include "common/events.h"
#include "engines/wof/game/keys.h"
#include "engines/wof/game/steps.h"

#include <array>
#include <cstdio>
#include <fstream>
#include <ios>
#include <sstream>
#include <utility>

namespace reluva::wof {

namespace {

// As tools/wof-re/screens.py names the original's.
constexpr const char *kSilence = "silence";
const char *soundName(TuneId id) {
    switch (id) {
    case TuneId::kTick:
        return "playTick";
    case TuneId::kDing:
        return "playDing";
    case TuneId::kTurnLost:
        return "playWrong";
    case TuneId::kSolved:
        return "playApplause";
    case TuneId::kTitle:
        return "playTitle";
    default:
        return "?";
    }
}

struct KeyName {
    uint32_t key;
    const char *name;
};
// As tools/wof-re/pc.py has them; the others are themselves.
constexpr std::array<KeyName, 11> kKeyNames = {{{kF1, "F1"},
                                                {key::kF1 + 1, "F2"},
                                                {kF3, "F3"},
                                                {kF5, "F5"},
                                                {key::kUp, "UP"},
                                                {key::kLeft, "LEFT"},
                                                {key::kDown, "DOWN"},
                                                {key::kEnd, "END"},
                                                {key::kDelete, "DEL"},
                                                {key::kReturn, "RET"},
                                                {key::kSpace, "SPC"}}};
constexpr const char *kBackspaceName = "BS";

std::string nameOf(uint32_t key) {
    if (key == key::kBackspace)
        return kBackspaceName;
    for (const KeyName &known : kKeyNames)
        if (known.key == key)
            return known.name;
    const char letter = letterOf(key);
    return {letter ? letter : char(key)};
}

uint32_t keyNamed(const std::string &name) {
    if (name == kBackspaceName)
        return key::kBackspace;
    for (const KeyName &known : kKeyNames)
        if (name == known.name)
            return known.key;
    if (name.size() != 1)
        return 0;
    return uint32_t(name[0] >= 'A' && name[0] <= 'Z' ? name[0] - 'A' + 'a' : name[0]);
}

} // namespace

std::string checksum(const std::vector<uint8_t> &pixels) {
    uint64_t sum = 0xcbf29ce484222325;
    for (const uint8_t pixel : pixels)
        sum = (sum ^ pixel) * 0x100000001b3;
    char hex[17];
    std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(sum));
    return hex;
}

void hear(std::vector<Heard> &sounds, Heard sound) {
    if (sound.name != kSilence || (!sounds.empty() && sounds.back().name != kSilence))
        sounds.push_back(std::move(sound));
}

bool Session::read(const std::filesystem::path &file) {
    *this = {};
    std::ifstream in(file);
    std::string line;
    bool ended = false;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string kind;
        if (!(words >> kind) || kind[0] == '#')
            continue;
        if (ended)
            return false;
        if (kind == "used") {
            allUsed = true;
        } else if (kind == "champion") {
            Champion champion;
            if (!(words >> champion.visits >> champion.winnings >> std::ws) || !std::getline(words, champion.name))
                return false;
            champions.push_back(champion);
        } else if (kind == "key" || kind == "away") {
            Pressed press;
            std::string name;
            if (!(words >> press.shown >> press.tick >> name))
                return false;
            press.key = keyNamed(name);
            press.thrownAway = kind == "away";
            if (!press.key)
                return false;
            words >> name;
            if (name == "seed" && !(words >> press.seed))
                return false;
            keys.push_back(press);
        } else if (kind == "left" || kind == "stopped") {
            left = kind == "left";
            if (!(words >> screens >> rest))
                return false;
            ended = true;
        } else {
            return false;
        }
    }
    return ended;
}

bool Session::write(const std::filesystem::path &file) const {
    std::ofstream out(file, std::ios::binary);
    if (allUsed)
        out << "used\n";
    for (const Champion &champion : champions)
        out << "champion " << champion.visits << ' ' << champion.winnings << ' ' << champion.name << '\n';
    for (const Pressed &press : keys) {
        out << (press.thrownAway ? "away " : "key ") << press.shown << ' ' << press.tick << ' ' << nameOf(press.key);
        if (press.seed >= 0)
            out << " seed " << press.seed;
        out << '\n';
    }
    out << (left ? "left " : "stopped ") << screens << ' ' << rest << '\n';
    return bool(out.flush());
}

Replay::Replay(const GameData &data)
    : _puzzles(data.puzzles), _champions(data.champions),
      _game(data,
            {[this](TuneId id) { hear(_heard, {{0, true, _tick}, soundName(id)}); },
             [this] { hear(_heard, {{0, true, _tick}, kSilence}); }},
            {[this](const Puzzles &puzzles) { _puzzles = puzzles; },
             [this](const std::vector<Champion> &champions) { _champions = champions; }}) {
}

void Replay::play(const Session &session) {
    _game.start(0);
    constexpr int kStuck = 64 * 60;
    while (!_game.left()) {
        const uint64_t ms = ticksToMs(uint64_t(_tick));
        while (_pressed.size() < session.keys.size() && isDue(session.keys[_pressed.size()]) && !_game.left())
            press(session.keys[_pressed.size()], ms);
        _game.update(ms);
        look();
        const int quiet = _tick - _shown.back().at.tick;
        if (quiet >= kStuck || (!session.left && _pressed.size() == session.keys.size() && quiet >= session.rest &&
                                _shown.size() >= session.screens))
            return;
        ++_tick;
    }
}

// Whether nothing is timed in the original, as it asks who plays.
bool Replay::isUntimed() const {
    const Question asked = _game.question();
    return asked == Question::kPeople || asked == Question::kReturning || asked == Question::kChampion ||
           asked == Question::kName;
}

void Replay::press(Pressed press, uint64_t ms) {
    // One that's thrown away came before what's begun in this tick.
    if (press.thrownAway && !isUntimed()) {
        _pressed.push_back(press);
        return _game.handleKey(press.key, ms ? ms - 1 : 0);
    }
    _game.update(ms);
    if (press.seed >= 0)
        _game.chance().waitedMs = uint64_t(press.seed);
    const Answer *answer = _game.answer();
    uint32_t key = press.key;
    if (answer && !answer->full()) {
        const uint32_t right = keyNamed({answer->nextLetter()});
        if (key == kRightLetter)
            key = right;
        else if (key == right)
            press.key = kRightLetter;
    }
    _pressed.push_back(press);
    const bool untimed = isUntimed();
    _game.handleKey(key, ms);
    // Else only the last screen of a tick is seen.
    if (untimed || isUntimed())
        look();
}

void Replay::look() {
    if (_shown.empty() || _shown.back().pixels != _game.screen().pixels)
        _shown.push_back({{0, true, _tick}, 0, _game.screen().pixels});
}

bool Replay::isDue(const Pressed &press) const {
    return _shown.size() > press.shown ||
           (_shown.size() == press.shown && _tick >= press.tick + (press.shown ? _shown.back().at.tick : 0));
}

} // namespace reluva::wof
