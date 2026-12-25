// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Round page: a round of the game, played as it is there, by one to
// three people and the computer, or by the computer alone.
//   F1, F3, F5, the letters, Backspace, Enter: as the game asks for them
//   Page Up/Down: the puzzle   Up/Down: which round it's played as
//   F9: one person more, from none to three
// The last three start the round again.

#include "engines/wof/pages/pages.h"

#include "common/events.h"
#include "engines/wof/game/chance.h"
#include "engines/wof/game/round_play.h"
#include "engines/wof/game/screen.h"

#include <algorithm>
#include <cstddef>

namespace reluva::wof {

namespace {

constexpr uint32_t kPeopleKey = key::kF1 + 8;

class RoundPage : public Page {
public:
    RoundPage(Surface &shown, const GameData &data, audio::PCSpeaker &speaker)
        : _shown(shown), _data(data), _speaker(speaker), _screen(data),
          _play(_screen, data.program, _chance,
                {[this](TuneId id) {
                     const Tune &tune = _data.program.tune(id);
                     _speaker.play(tune.notes, tune.repeat);
                 },
                 [this] { _speaker.stop(); }}) {}

    void activate(uint64_t nowMs) override { begin(nowMs); }
    void deactivate() override { _speaker.stop(); }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        const int last = _data.puzzles.count() - 1;
        if (key == key::kPageUp || key == key::kPageDown)
            _puzzle = std::clamp(_puzzle + (key == key::kPageDown ? 1 : -1), 0, last);
        else if (key == key::kUp || key == key::kDown)
            _number = (_number + (key == key::kDown ? 1 : kRounds - 1)) % kRounds;
        else if (key == kPeopleKey)
            _people = (_people + 1) % int(_players.size() + 1);
        else
            return _play.handleKey(key, nowMs);
        begin(nowMs);
    }

    void update(uint64_t nowMs) override {
        _play.update(nowMs);
        _shown.pixels = _screen.surface().pixels;
    }

    std::string title() const override {
        return "Wheel of Fortune: Round " + std::to_string(_number + 1) + ", Puzzle " + std::to_string(_puzzle) + ", " +
               std::to_string(_people) + (_people == 1 ? " Person" : " People");
    }

private:
    void begin(uint64_t nowMs) {
        _speaker.stop();
        for (int seat = 0; seat < int(_players.size()); ++seat) {
            const bool computer = seat >= _people;
            _players[size_t(seat)] = {
                computer ? _data.program.computerNames[size_t(seat)] : "PLAYER " + std::to_string(seat + 1), computer};
        }
        // A damaged one leaves the last there was.
        _data.puzzles.read(_puzzle, _data.program.rowKeys, _letters);
        _play.start(_letters, _number, _players, nowMs);
        _shown.pixels = _screen.surface().pixels;
    }

    Surface &_shown;
    const GameData &_data;
    audio::PCSpeaker &_speaker;
    Screen _screen;
    Chance _chance;
    Players _players;
    RoundPlay _play;
    Puzzle _letters = {0,
                       {std::string(kBoardColumns, ' '), std::string(kBoardColumns, ' '),
                        std::string(kBoardColumns, ' '), std::string(kBoardColumns, ' ')}};
    int _puzzle = 0;
    int _number = 0;
    int _people = 1;
};

} // namespace

std::unique_ptr<Page> makeRoundPage(Surface &screen, const GameData &data, audio::PCSpeaker &speaker) {
    return std::make_unique<RoundPage>(screen, data, speaker);
}

} // namespace reluva::wof
