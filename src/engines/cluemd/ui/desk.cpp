// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/desk.h"

#include <string>

namespace reluva::cluemd {

namespace {

// Reluva's own, in the game's form.
constexpr const char *kNotYet = "[0][|Reluva can't do this yet.][Ok]";

} // namespace

Desk::Desk(Stage &stage, const GameData &data) : _stage(stage), _data(data), _menus(data.program.text.menus) {
    _menus.setTicked(Command::kComments, true);
    _menus.setTicked(Command::kSounds, true);
}

void Desk::clear() {
    _stage.canvas().clear();
    _menus.draw(_stage.canvas());
}

Outcome Desk::wait() {
    for (;;) {
        const Input input = _stage.next();
        if (input.kind == Input::Kind::kLeave)
            return Outcome::kLeave;
        if (input.kind == Input::Kind::kPress)
            return Outcome::kPressed;
        const int menu = input.kind == Input::Kind::kRelease ? _menus.menuAt(_stage.pointer()) : 0;
        if (!menu)
            continue;
        if (const Outcome outcome = choose(_menus.choose(_stage, menu)); outcome != Outcome::kPressed)
            return outcome;
    }
}

Outcome Desk::choose(Command command) {
    const GameText &text = _data.program.text;
    switch (command) {
    case Command::kAbout:
        return showAbout();
    case Command::kNewGame:
        return ask(_stage, message(text, Message::kNewGame)) == 1 ? Outcome::kNewGame : Outcome::kPressed;
    case Command::kQuit:
        return ask(_stage, message(text, Message::kReallyQuit)) == 1 ? Outcome::kLeave : Outcome::kPressed;
    case Command::kComments:
    case Command::kSounds:
    case Command::kFastGame:
        _menus.setTicked(command, !_menus.ticked(command));
        break;
    case Command::kPointer:
        _stage.changePointer();
        break;
    case Command::kNone:
        break;
    default:
        ask(_stage, kNotYet);
        break;
    }
    return Outcome::kPressed;
}

// About's own screen (011f:010c), with the menus still working in it.
Outcome Desk::showAbout() {
    constexpr uint8_t kTextColour = 3;
    constexpr uint8_t kExitColour = 2;
    constexpr int kExitColumn = 15;
    constexpr int kExitRow = 22;
    constexpr Rect kExit = {120, 176, 184, 184};

    Canvas &canvas = _stage.canvas();
    const Surface behind = canvas.surface();
    clear();
    int row = 2;
    for (const std::string &line : _data.program.text.about)
        canvas.write(1, row++, kTextColour, line);
    canvas.write(kExitColumn, kExitRow, kExitColour, message(_data.program.text, Message::kExit));

    Outcome outcome = wait();
    while (outcome == Outcome::kPressed && !kExit.contains(_stage.pointer()))
        outcome = wait();
    canvas.picture(behind, 0, 0);
    return outcome;
}

} // namespace reluva::cluemd
