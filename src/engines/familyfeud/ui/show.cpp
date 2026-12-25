// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/ui/show.h"

#include "engines/familyfeud/ui/family_names.h"
#include "engines/familyfeud/ui/round_screens.h"

#include <utility>

namespace reluva::familyfeud {

Show::Show(Host &host, const GameData &data, const ShowOptions &options, Records &records, std::function<void()> asked)
    : _stage(host, data, options), _host(host), _data(data), _records(records), _asked(std::move(asked)),
      _random([&host] { return host.ticks(); }) {
}

// (0x02f9)
Error Show::run() {
    credits();
    bool first = true;
    while (!_stage.left()) {
        Game game(
            [this](bool fastMoney, int number, QuestionFile &out) { return _data.questions(fastMoney, number, out); },
            _data.program(), _random, _records);
        if (const Error err = game.start())
            return err;
        _asked();
        if (std::exchange(first, false))
            title();
        play(game);
        _host.stopClock();
    }
    return Error::success();
}

// (0x54a4)
void Show::credits() {
    const auto line = [this](Message what, Ink ink, int x, int y) {
        _stage.screen.write(_stage.message(what), ink, x, y);
    };
    line(Message::kPublisher, Ink::kYellow, 99, 30);
    line(Message::kPresents, Ink::kGreen, 124, 45);
    line(Message::kTitle, Ink::kRed, 108, 61);
    _stage.screen.writeSmall(_stage.message(Message::kTrademark), Ink::kRed, 202, 57);
    line(Message::kShowsCopyright, Ink::kYellow, 46, 150);
    line(Message::kProgramCredit, Ink::kYellow, 78, 160);
    line(Message::kPublishersCopyright, Ink::kYellow, 46, 170);
}

// The credits' time is by the PC's own clock, which isn't set yet: 3.5 seconds.
void Show::title() {
    _stage.wait(16);
    _stage.screen.clear();
    _stage.screen.draw(PictureId::kTitle);
    _host.startClock();
    _stage.play(TuneId::kTitle);
    _stage.wait(_stage.sound() ? 178 : 54);
    _host.stopClock();
}

void Show::play(Game &game) {
    _stage.screen.clear();
    _host.startClock();
    askFamilies(_stage, game, _records.champions);
    do {
        if (_stage.left())
            return;
        RoundScreens(_stage, game, _random).play();
    } while (game.nextRound());
    // Fast Money comes next, which has no screens yet: the last board stays
    // till a key is pressed, and another game begins.
    _stage.dropKeys();
    (void)_stage.key(Asked::kAnything);
}

} // namespace reluva::familyfeud
