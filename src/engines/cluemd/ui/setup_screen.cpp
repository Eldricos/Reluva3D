// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/setup_screen.h"

#include "common/events.h"

#include <algorithm>

namespace reluva::cluemd {

namespace {

// Where everything is (0452:0005 draws it, 0452:00a0 acts on it): two rows
// of five suspects, each a card with who plays them and a name below.
constexpr int kPerRow = 5;
constexpr int kSuspectColumns = kColumns / kPerRow;
constexpr int kCardLeft = 16; // in the first's columns
constexpr int kCardTops[] = {16, 112};
constexpr int kKindRows[] = {9, 21};
constexpr int kStartColumn = 16;
constexpr int kStartRow = 12;
constexpr Rect kStartArea = {128, 96, 192, 104};
constexpr uint8_t kColour = 2;

constexpr int kSuspectWidth = kSuspectColumns * kLetterSize;

Rect cardArea(int suspect) {
    const int left = suspect % kPerRow * kSuspectWidth + kCardLeft;
    const int top = kCardTops[suspect / kPerRow];
    return {left, top, left + kCardW, top + kCardH};
}

// The whole width of a suspect's columns, one row of letters high.
Rect rowArea(int suspect, int row) {
    return Cells(suspect % kPerRow * kSuspectColumns, row, (suspect % kPerRow + 1) * kSuspectColumns, row + 1).pixels();
}

int kindRow(int suspect) {
    return kKindRows[suspect / kPerRow];
}

} // namespace

Outcome SetupScreen::run() {
    for (const Command command : {Command::kAccuse, Command::kShowNotes, Command::kShowCards, Command::kAutoReply})
        _desk.menus().setEnabled(command, false);
    _desk.setState([this](SavedGame &game) { game.players = _players; });
    draw();
    Outcome outcome = _desk.wait();
    while (outcome == Outcome::kGoOn && !press())
        outcome = _desk.wait();
    _desk.setState(nullptr);
    return outcome;
}

void SetupScreen::draw() {
    _desk.clear();
    for (int suspect = 0; suspect < kSuspects; ++suspect) {
        const Rect card = cardArea(suspect);
        _desk.stage().canvas().picture(_desk.data().pictures.cards[size_t(kFirstSuspectCard + suspect)], card.left,
                                       card.top);
        drawPlayer(suspect);
    }
    _desk.stage().canvas().write(kStartColumn, kStartRow, kColour, message(_desk.data().program.text, Message::kStart));
}

void SetupScreen::drawPlayer(int suspect) {
    const Player &player = _players[size_t(suspect)];
    _desk.stage().canvas().write(suspect % kPerRow * kSuspectColumns, kindRow(suspect), kColour,
                                 _desk.data().program.text.players[size_t(player.kind)]);
    drawName(suspect, player.name);
}

void SetupScreen::drawName(int suspect, const std::string &name) {
    std::string padded = name;
    padded.resize(kLongestName, '.');
    _desk.stage().canvas().write(suspect % kPerRow * kSuspectColumns + 1, kindRow(suspect) + 1, kColour, padded);
}

bool SetupScreen::press() {
    const Point at = _desk.stage().pointer();
    const GameText &text = _desk.data().program.text;
    if (kStartArea.contains(at)) {
        const auto playing = [](const Player &player) { return player.kind != PlayerKind::kNeutral; };
        if (std::ranges::count_if(_players, playing) >= kFewestPlayers)
            return true;
        ask(_desk.stage(), message(text, Message::kTooFewPlayers));
        return false;
    }
    for (int suspect = 0; suspect < kSuspects; ++suspect) {
        if (cardArea(suspect).contains(at)) {
            ask(_desk.stage(), "[0][|" + text.introductions[size_t(suspect)] + "][Ok]");
        } else if (rowArea(suspect, kindRow(suspect)).contains(at)) {
            PlayerKind &kind = _players[size_t(suspect)].kind;
            kind = PlayerKind((int(kind) + 1) % kPlayerKinds);
            drawPlayer(suspect);
        } else if (rowArea(suspect, kindRow(suspect) + 1).contains(at)) {
            typeName(suspect);
        }
    }
    return false;
}

// Typed after what's there (0152:127b), until Enter, Escape or a press.
void SetupScreen::typeName(int suspect) {
    using enum Input::Kind;
    Stage &stage = _desk.stage();
    std::string &name = _players[size_t(suspect)].name;
    stage.setTyping(true);
    stage.setPointerShown(false);
    for (bool done = false; !done;) {
        drawName(suspect, name.size() < kLongestName ? name + '_' : name);
        const Input input = stage.next();
        if (input.kind == kLetter && name.size() < kLongestName)
            name += input.letter;
        else if (input.kind == kKey && input.key == key::kBackspace && !name.empty())
            name.pop_back();
        else if (input.kind == kPress || input.kind == kLeave)
            stage.putBack(input);
        done = input.kind == kPress || input.kind == kLeave ||
               (input.kind == kKey && (input.key == key::kReturn || input.key == key::kEscape));
    }
    stage.setPointerShown(true);
    stage.setTyping(false);
    drawName(suspect, name);
}

} // namespace reluva::cluemd
