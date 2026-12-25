// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/desk.h"

#include "engines/cluemd/game/printing.h"
#include "engines/cluemd/ui/save_dialog.h"

#include <string>
#include <utility>

namespace reluva::cluemd {

Desk::Desk(Stage &stage, const GameData &data, std::filesystem::path saves)
    : _stage(stage), _data(data), _menus(data.program.text.menus), _saves(std::move(saves)) {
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
            return Outcome::kGoOn;
        if (const Outcome outcome = heard(input); outcome != Outcome::kGoOn)
            return outcome;
    }
}

Outcome Desk::hold(uint64_t ms) {
    const uint64_t until = _stage.now() + ms;
    for (;;) {
        const Input input = _stage.next(until);
        if (input.kind == Input::Kind::kLeave)
            return Outcome::kLeave;
        if (input.kind == Input::Kind::kNone)
            return Outcome::kGoOn;
        if (const Outcome outcome = heard(input); outcome != Outcome::kGoOn)
            return outcome;
    }
}

Outcome Desk::heard(const Input &input) {
    if (input.kind == Input::Kind::kCommand && _menus.enabled(input.command))
        return choose(input.command);
    const int menu = input.kind == Input::Kind::kRelease ? _menus.menuAt(_stage.pointer()) : 0;
    return menu ? choose(_menus.choose(_stage, menu)) : Outcome::kGoOn;
}

Outcome Desk::choose(Command command) {
    const GameText &text = _data.program.text;
    switch (command) {
    case Command::kAbout:
        return showAbout();
    case Command::kNewGame:
        return ask(_stage, message(text, Message::kNewGame)) == 1 ? Outcome::kNewGame : Outcome::kGoOn;
    case Command::kSaveGame:
        askToSave();
        break;
    case Command::kLoadGame:
        return askToLoad();
    case Command::kQuit:
        return ask(_stage, message(text, Message::kReallyQuit)) == 1 ? Outcome::kLeave : Outcome::kGoOn;
    case Command::kComments:
    case Command::kSounds:
    case Command::kFastGame:
        _menus.setTicked(command, !_menus.ticked(command));
        break;
    case Command::kPointer:
        _stage.changePointer();
        break;
    case Command::kAccuse:
    case Command::kShowNotes:
    case Command::kShowCards:
    case Command::kAutoReply:
        return _play ? _play(command) : Outcome::kGoOn;
    case Command::kPrintNote:
        print("Notes", printedNotes(text));
        break;
    case Command::kPrintGame:
        printGame();
        break;
    case Command::kNone:
        break;
    }
    return Outcome::kGoOn;
}

void Desk::printGame() {
    SavedGame game;
    if (_state)
        _state(game);
    const std::optional<Match> &match = game.match ? game.match : _last;
    const std::string text = match ? printedGame(_data.program.text, *match) : "";
    if (text.empty())
        ask(_stage, "[0][|Nothing has been|suggested yet.][Ok]");
    else
        print("Game", text);
}

void Desk::print(const std::string &name, const std::string &text) {
    const std::string file = storePrinted(_saves, name, text);
    ask(_stage, file.empty() ? "[0][|It couldn't be written.][Ok]" : "[0][|It's in the save folder:|" + file + "][Ok]");
}

Error Desk::load(const std::string &name) {
    if (Error err = loadSavedGame(_saves, name, _data.program.board, _loaded))
        return err;
    _saveName = name;
    _menus.setTicked(Command::kComments, _loaded.comments);
    _menus.setTicked(Command::kFastGame, _loaded.fast);
    return Error::success();
}

// 042c:0093.
void Desk::askToSave() {
    const GameText &text = _data.program.text;
    if (!chooseSave(_stage, text, message(text, Message::kSaveGame), saveNames(_saves, _data.program.board), _saveName))
        return;
    SavedGame game;
    game.comments = _menus.ticked(Command::kComments);
    game.fast = _menus.ticked(Command::kFastGame);
    if (_state)
        _state(game);
    if (storeSavedGame(_saves, _saveName, game))
        ask(_stage, "[0][|" + _saveName + "|couldn't be saved.][Ok]");
}

// 042c:0147.
Outcome Desk::askToLoad() {
    const GameText &text = _data.program.text;
    if (!chooseSave(_stage, text, message(text, Message::kLoadGame), saveNames(_saves, _data.program.board), _saveName))
        return Outcome::kGoOn;
    if (!load(_saveName))
        return Outcome::kLoaded;
    ask(_stage, "[0][|" + _saveName + "|isn't there, or isn't|a saved game.][Ok]");
    return Outcome::kGoOn;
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
    while (outcome == Outcome::kGoOn && !kExit.contains(_stage.pointer()))
        outcome = wait();
    canvas.picture(behind, 0, 0);
    return outcome;
}

} // namespace reluva::cluemd
