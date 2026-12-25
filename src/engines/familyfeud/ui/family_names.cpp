// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/ui/family_names.h"

#include <optional>
#include <string>

namespace reluva::familyfeud {

namespace {

constexpr size_t kNoAnswers = 12; // the board all covered, as no question is asked yet

/** The champions' list, with a dot beside the one that would be picked. */
class ChampionsList {
public:
    ChampionsList(Stage &stage, const std::vector<Champion> &champions) : _stage(stage), _champions(champions) {}

    /** The one picked for a family that's to have it; nothing if the player wants none, or has left. */
    std::optional<size_t> pick(Game &game, int family) {
        draw();
        while (!_stage.left()) {
            switch (_stage.key(Asked::kChampion)) {
            case kUpKey:
                if (_at > 0)
                    move(_at - 1);
                break;
            case kDownKey:
                if (_at + 1 < _champions.size())
                    move(_at + 1);
                break;
            case kEscapeKey:
                _stage.play(TuneId::kKey);
                return std::nullopt;
            case kReturnKey:
                _stage.play(TuneId::kKey);
                if (game.setChampion(family, _at))
                    return _at;
                refuse();
                break;
            default:
                break;
            }
        }
        return std::nullopt;
    }

private:
    static constexpr int kRowStep = 8;

    void draw() {
        Screen &screen = _stage.screen;
        screen.clear();
        screen.write(_stage.message(Message::kChampionsList), Ink::kRed, 100, 30);
        for (size_t i = 0; i < _champions.size(); ++i) {
            const int y = 60 + int(i) * kRowStep;
            screen.write(_champions[i].name, Ink::kGreen, 60, y);
            screen.write(std::to_string(_champions[i].winnings), Ink::kGreen, 220, y);
        }
        dot(Ink::kRed);
        screen.write(_stage.message(Message::kSelect), Ink::kYellow, 1, 176);
        screen.write(_stage.message(Message::kSelectKey), Ink::kYellow, 1, 186);
        screen.write(_stage.message(Message::kSelectNone), Ink::kYellow, 1, 196);
    }

    void move(size_t to) {
        _stage.play(TuneId::kKey);
        dot(Ink::kBlack);
        _at = to;
        dot(Ink::kRed);
    }

    // (0x4d02)
    void refuse() {
        dot(Ink::kBlack);
        _stage.screen.write(_stage.message(Message::kNameTaken), Ink::kYellow, 1, 166);
        _stage.wait(45);
        _stage.screen.clearLine(1, kScreenW, 166);
        dot(Ink::kRed);
    }

    void dot(Ink ink) {
        constexpr int kHalf = 3;
        const int y = 56 + int(_at) * kRowStep;
        for (int row = -kHalf; row <= kHalf; ++row) {
            const int half = row == -kHalf || row == kHalf ? 1 : row == 1 - kHalf || row == kHalf - 1 ? 2 : kHalf;
            _stage.screen.fill(50 - half, y + row, 50 + half, y + row, ink);
        }
    }

    Stage &_stage;
    const std::vector<Champion> &_champions;
    size_t _at = 0;
};

void typeName(Stage &stage, Game &game, int family) {
    constexpr int kLine = 196;
    const Message who = family == 0 ? Message::kFamilyOne : Message::kFamilyTwo;
    stage.screen.write(stage.message(who), Ink::kYellow, 1, 176);
    stage.screen.write(stage.message(Message::kTypeName), Ink::kYellow, 1, 186);
    while (!stage.left()) {
        TypedLine line(kChampionNameRoom);
        if (!stage.type(line, kLine))
            return;
        stage.screen.clearLine(1, kScreenW, kLine);
        if (line.text().empty())
            continue;
        if (game.setName(family, line.text()))
            break;
        stage.screen.write(stage.message(Message::kNameTaken), Ink::kYellow, 1, kLine);
        stage.wait(27);
        stage.screen.clearLine(1, kScreenW, kLine);
    }
    stage.screen.clearLine(1, 91, 176);
    stage.clearQuestion();
}

// (0x47c9)
void askName(Stage &stage, Game &game, const std::vector<Champion> &champions, int family) {
    Screen &screen = stage.screen;
    stage.restartClock();
    if (family == 0) {
        screen.family(family);
    } else {
        screen.board(kNoAnswers);
        screen.fill(0, 70, kScreenW - 1, 115, Ink::kBlack);
        screen.familyAtDesk(family);
    }
    if (!champions.empty()) {
        screen.write(stage.message(family == 0 ? Message::kFamilyOne : Message::kFamilyTwo), Ink::kYellow, 1, 176);
        screen.write(stage.message(Message::kReturning), Ink::kYellow, 1, 186);
        const bool returning = stage.choose("YN", 291, 186, 3) == 'Y';
        screen.clearLine(1, 91, 176);
        screen.clearLine(1, kScreenW, 186);
        if (stage.left())
            return;
        if (returning) {
            const auto picked = ChampionsList(stage, champions).pick(game, family);
            screen.clear();
            if (picked || stage.left())
                return;
            screen.board(kNoAnswers);
            screen.familyAtDesk(family);
        }
    }
    typeName(stage, game, family);
}

} // namespace

// (0x46cf)
int askFamilies(Stage &stage, Game &game, const std::vector<Champion> &champions) {
    stage.screen.board(kNoAnswers);
    stage.screen.draw(PictureId::kFamilyDesk);
    stage.screen.write(stage.message(Message::kHowManyFamilies), Ink::kYellow, 39, 186);
    const int players = stage.choose("12", 274, 186, 3) - '0';
    stage.screen.clearLine(1, kScreenW, 186);
    game.setPlayers(players);
    for (int family = 0; family < players && !stage.left(); ++family)
        askName(stage, game, champions, family);
    return players;
}

} // namespace reluva::familyfeud
