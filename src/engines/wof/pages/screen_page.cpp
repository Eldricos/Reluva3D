// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Screen page: a puzzle on the game's own screen, to see and hear its
// parts at work. It's no game: nobody's turn ends, and the scores are made
// up.
//   A letter: call it, if it hasn't been   Enter: show those still hidden
//   Space: spin the wheel   Left/Right: the puzzle   Up/Down: the wheel's round
// Keys but Left and Right wait for what's moving to end.

#include "engines/wof/pages/pages.h"

#include "common/events.h"
#include "engines/wof/game/screen.h"
#include "engines/wof/game/steps.h"

#include <algorithm>
#include <cstddef>

namespace reluva::wof {

namespace {

// The program's words for a turn's choices.
constexpr size_t kChoiceKeys = 0x194;
constexpr size_t kChoices = 0x1ae;

class ScreenPage : public Page {
public:
    ScreenPage(Surface &shown, const GameData &data, audio::PCSpeaker &speaker)
        : _shown(shown), _data(data), _speaker(speaker), _screen(data), _steps([this](TuneId id) {
              const Tune &tune = _data.program.tune(id);
              _speaker.play(tune.notes, tune.repeat);
          }) {
        _players = {Player{"FIRST", false, 1250, 0, 1}, Player{"SECOND", false, 300, 2400, 0},
                    Player{"THIRD", true, 0, 800, 0}};
    }

    void activate(uint64_t /*nowMs*/) override { begin(); }

    void deactivate() override {
        _steps.stop();
        _speaker.stop();
    }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        const int last = _data.puzzles.count() - 1;
        if (key == key::kLeft || key == key::kRight) {
            _puzzle = std::clamp(_puzzle + (key == key::kRight ? 1 : -1), 0, last);
            _steps.stop();
            return begin();
        }
        if (_steps.playing())
            return;
        if (key == key::kUp || key == key::kDown) {
            _round = (_round + (key == key::kDown ? 1 : kRounds - 1)) % kRounds;
            begin();
        } else if (key == key::kSpace) {
            // Each spin a step later than the last, for all of them to be seen.
            _first = (_first + 1) % kSpinStarts;
            _steps.start(_screen.spin(_round, _first), nowMs);
        } else if (key == key::kReturn) {
            _steps.start(_screen.reveal(_letters.rows, _left, Reveal::kRest), nowMs);
            _left.clear();
        } else if (key >= 'a' && key <= 'z') {
            const char letter = char(key - 'a' + 'A');
            const size_t at = _left.find(letter);
            if (at == std::string::npos)
                return;
            _left.erase(at, 1);
            _screen.eraseFromAlphabet(letter);
            _steps.start(_screen.reveal(_letters.rows, std::string(1, letter), Reveal::kCalled), nowMs);
        }
        show();
    }

    void update(uint64_t nowMs) override {
        if (_steps.update(nowMs))
            show();
    }

    std::string title() const override { return "Wheel of Fortune: Screen, Puzzle " + std::to_string(_puzzle); }

private:
    void begin() {
        _left = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        // A damaged one leaves the last there was.
        _data.puzzles.read(_puzzle, _data.program.rowKeys, _letters);
        uint32_t seed = 1;
        _screen.drawBoard(_letters.rows, _data.program.categories[size_t(_letters.category)], _round, seed);
        _screen.drawAlphabet();
        _screen.drawChecks();
        _screen.introduceWheel(_round);
        _screen.drawScores(_players);
        _screen.drawTurn(_players, 0);
        _screen.startClock(10);
        _screen.say(_data.program.text(kChoiceKeys), _data.program.text(kChoices));
        show();
    }

    void show() { _shown.pixels = _screen.surface().pixels; }

    Surface &_shown;
    const GameData &_data;
    audio::PCSpeaker &_speaker;
    Screen _screen;
    StepPlayer _steps;
    Players _players;
    Puzzle _letters = {0,
                       {std::string(kBoardColumns, ' '), std::string(kBoardColumns, ' '),
                        std::string(kBoardColumns, ' '), std::string(kBoardColumns, ' ')}};
    std::string _left; // the letters not yet called
    int _puzzle = 0;
    int _round = 0;
    int _first = 0;
};

} // namespace

std::unique_ptr<Page> makeScreenPage(Surface &screen, const GameData &data, audio::PCSpeaker &speaker) {
    return std::make_unique<ScreenPage>(screen, data, speaker);
}

} // namespace reluva::wof
