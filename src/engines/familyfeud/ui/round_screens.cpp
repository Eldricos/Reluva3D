// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/ui/round_screens.h"

#include "engines/familyfeud/ui/family_moves.h"

namespace reluva::familyfeud {

namespace {

constexpr int kAnswerLine = 176;

} // namespace

RoundScreens::RoundScreens(Stage &stage, Game &game, Random &random)
    : _stage(stage), _screen(stage.screen), _game(game), _round(game.round()), _computer(random), _random(random),
      _matcher(stage.program().pairSwaps(), stage.program().letterSwaps()),
      _question(stage.program().openers()[size_t(_round.question().opener)] + _round.question().text) {
}

// (0x0461)
void RoundScreens::play() {
    using Stage = Round::Stage;
    introduce();
    faceOff();
    if (_stage.left())
        return;
    if (_round.stage() == Stage::kChoice) {
        choose(true);
        _screen.clear();
        _screen.putBoardBack();
        showScores(_round.pot());
        _screen.familyAtDesk(_round.family());
    } else {
        eitherFamily();
        showScores(_round.pot());
    }
    if (_stage.left())
        return;
    writeWorth(18);
    _screen.clearDeskName(name(1 - _round.family()));
    playBoard();
    if (_stage.left())
        return;

    _game.endRound();
    showScores(0);
    clearMember();
    _screen.clearStrikeMarks();
    _stage.clearClock();
    _stage.wait(30);
    openRest();
    _stage.wait(30);
    _screen.clearScores();
    _screen.keepBoard();
}

void RoundScreens::introduce() {
    const std::string answers = std::to_string(_round.question().answers.size());
    _screen.clear();
    _screen.board(_round.question().answers.size());
    _screen.keepBoard();
    _screen.write(_stage.message(Message::kRound) + std::to_string(_game.roundNumber() + 1), Ink::kGreen, 131, 100);
    _screen.write(_stage.message(Message::kSurvey), Ink::kGreen, 51, 150);
    _stage.writeCentred(_stage.message(Message::kBoardHas) + answers + _stage.message(Message::kBoardAnswers),
                        Ink::kGreen, 160, 174);
    _stage.restartClock();
    _stage.waitForAnyKey();
    _screen.clear();
    _stage.writeCentred(memberName() + _stage.message(Message::kFaceOff), Ink::kGreen, 100);
    _stage.wait(54);
}

void RoundScreens::podium() {
    _screen.clear();
    _screen.faceOff(_game.roundNumber());
    writeWorth(10);
}

void RoundScreens::writeWorth(int x) {
    if (_game.roundNumber() >= 2)
        _screen.write(_stage.message(_game.roundNumber() == 2 ? Message::kDouble : Message::kTriple), Ink::kYellow, x,
                      10);
}

// On two lines if it's long, cut at a space (0x5b16).
void RoundScreens::askQuestion() {
    constexpr size_t kLine = 37;
    const size_t cut = _question.size() > kLine ? _question.rfind(' ', kLine) : std::string::npos;
    _screen.write(_question.substr(0, cut), Ink::kYellow, 1, 186);
    if (cut != std::string::npos)
        _screen.write(_question.substr(cut + 1), Ink::kYellow, 1, 196);
}

// (0x5f4e)
void RoundScreens::faceOff() {
    podium();
    _stage.dropKeys();
    askQuestion();
    const int rang = ringer();
    if (_stage.left())
        return;
    _round.ring(rang);
    _screen.ringing(_game.roundNumber(), rang);
    _stage.play(TuneId::kFaceOff);
    _stage.wait(18);
    answerAtPodium(true);
    if (_round.stage() == Round::Stage::kFaceOff && !_stage.left()) {
        askQuestion();
        answerAtPodium(false);
    }
}

int RoundScreens::ringer() {
    if (!isComputers(1)) {
        std::optional<int> rang;
        while (!rang && !_stage.left()) {
            const Key key = _stage.rawKey(Asked::kRing);
            if (key == 'A' || key == 'a')
                rang = 0;
            else if (key == 'L' || key == 'l')
                rang = 1;
        }
        _stage.dropKeys();
        return rang.value_or(0);
    }
    RingRace race(_random);
    while (true) {
        _stage.wait(RingRace::kTicksPerLook / 4);
        const auto pressed = _stage.pressed(Asked::kRing);
        if (pressed)
            _stage.dropKeys();
        const RingRace::Key key = !pressed          ? RingRace::Key::kNone
                                  : *pressed == ' ' ? RingRace::Key::kRing
                                                    : RingRace::Key::kOther;
        if (const auto family = race.look(key))
            return *family;
    }
}

void RoundScreens::answerAtPodium(bool first) {
    const int family = _round.family();
    for (const int line : {138, 148})
        _screen.clearLine(family == 0 ? 170 : 1, family == 0 ? 320 : 151, line);
    const int x = family == 0 ? 1 : 170;
    _screen.write(memberName(), Ink::kYellow, x, 138);
    _screen.write(name(family), Ink::kYellow, x, 148);

    std::optional<size_t> given;
    if (isComputers(family)) {
        const bool knows = _computer.knows();
        _stage.wait(18);
        if (knows)
            given = _computer.pick(_round);
    } else {
        given = typedAnswer(nullptr);
    }
    if (_stage.left())
        return;
    const bool nobodyYet = _round.openCount() == 0;
    _round.answer(given);

    _screen.clear();
    _screen.putBoardBack();
    if (given) {
        _stage.play(*given == 0 ? TuneId::kTopAnswer : TuneId::kAnswer);
        showAnswerOpened(*given);
        _screen.keepBoard();
    } else {
        _screen.crosses(1);
        _stage.play(TuneId::kWrong);
    }
    _stage.wait(45);
    // The two are shown again, but not once both were wrong; nor, against
    // the computer, after the player's top answer made good its wrong one
    // (0x67af), where the board stays as it is.
    const bool bothWrong = _round.stage() == Round::Stage::kEither;
    const bool boardStays = !first && nobodyYet && given == size_t(0) && family == 0 && isComputers(1);
    if (!bothWrong && !boardStays)
        podium();
}

// The families in turn, each as a whole (0x0698).
void RoundScreens::eitherFamily() {
    while (_round.stage() == Round::Stage::kEither && !_stage.left()) {
        const int family = _round.family();
        announce(family, Message::kTurnToGuess, false);
        _screen.familyAtDesk(family);
        takeTurn();
    }
    if (_stage.left())
        return;
    const int family = _round.family();
    choose(false);
    if (_round.family() != family) {
        announce(_round.family(), Message::kWillTakeOver, true);
        _screen.familyAtDesk(_round.family());
    }
}

void RoundScreens::choose(bool afterFaceOff) {
    const int family = _round.family();
    _stage.clearQuestion();
    if (isComputers(family)) {
        // (0x1e69)
        _screen.clearStrikeMarks();
        const bool plays = _computer.plays();
        _stage.play(TuneId::kKey);
        const std::string who = name(family) + _stage.message(Message::kPossessive) + " ";
        _screen.write(who, Ink::kYellow, 1, 186);
        _screen.write(_stage.message(plays ? Message::kWillPlay : Message::kWillPass), Ink::kYellow,
                      int(who.size()) * 8 + 11, 186);
        _stage.wait(54);
        _screen.clearLine(1, kScreenW, 186);
        _round.choose(plays);
        return;
    }
    // (0x1c2f)
    if (afterFaceOff) {
        for (const int line : {138, 148})
            for (const int x : {1, 170})
                _screen.clearLine(x, x + 150, line);
        _screen.write(memberName(), Ink::kYellow, 1, kAnswerLine);
        _screen.write(name(family), Ink::kYellow, int(memberName().size()) * 9 + 5, kAnswerLine);
    } else {
        _stage.clearClock();
        _screen.clearStrikeMarks();
        clearMember();
    }
    _screen.write(_stage.message(Message::kPlayOrPass), Ink::kYellow, 1, 186);
    _screen.write(_stage.message(Message::kPlayOrPassKeys), Ink::kYellow, 1, 196);
    const bool plays = _stage.choose("12", 152, 196, 9) == '1';
    _stage.clearQuestion();
    _round.choose(plays);
}

void RoundScreens::playBoard() {
    while (_round.stage() == Round::Stage::kBoard && !_stage.left())
        takeTurn();
    _screen.clearStrikeMarks();
    _stage.clearClock();
    if (_round.stage() != Round::Stage::kSteal || _stage.left())
        return;
    announce(_round.family(), Message::kChanceToSteal, true);
    _screen.familyAtDesk(_round.family());
    takeTurn();
}

// One member's answer, or the family's as a whole: a player's (0x1734), or the computer's (0x1f75).
void RoundScreens::takeTurn() {
    const Round::Stage stage = _round.stage();
    const bool together = stage == Round::Stage::kEither;
    const int family = _round.family();
    clearMember();
    _screen.deskName(name(family));
    askQuestion();
    if (together) {
        turnTogether(_stage, family);
    } else {
        turnToMember(_stage, family, _round.member());
        _screen.write(memberName(), Ink::kYellow, 1, 160);
    }

    std::optional<size_t> given;
    if (isComputers(family)) {
        const bool knows = _computer.knows();
        _stage.wait(30);
        if (knows)
            given = _computer.pick(_round);
    } else {
        int seconds = kAnswerSeconds;
        given = typedAnswer(together ? nullptr : &seconds);
    }
    if (_stage.left())
        return;
    const int strikes = _round.strikes();
    _round.answer(given);

    if (given) {
        const bool top = *given == 0;
        if (_round.cleared())
            _stage.play(top ? TuneId::kLastTopAnswer : TuneId::kLastAnswer);
        else
            _stage.play(top ? TuneId::kTopAnswer : TuneId::kAnswer);
        showAnswerOpened(*given);
        react(_stage, family, true);
        return;
    }
    const bool onBoard = stage == Round::Stage::kBoard;
    // The computer's failed steal gets a mark too (0x2286).
    if (onBoard || (stage == Round::Stage::kSteal && isComputers(family)))
        _screen.strikeMark(onBoard ? strikes : 0);
    _screen.keepBoard();
    _screen.crosses(onBoard ? strikes + 1 : 1);
    _stage.play(TuneId::kWrong);
    react(_stage, family, false);
    _screen.putBoardBack();
}

// Till it's one that isn't open already, or none (0x5666).
std::optional<size_t> RoundScreens::typedAnswer(int *seconds) {
    while (true) {
        TypedLine line;
        const bool typed = _stage.type(line, kAnswerLine, seconds);
        _screen.clearLine(1, kScreenW, kAnswerLine);
        if (!typed)
            return std::nullopt;
        const auto given = _matcher.find(_round.question().answers, line);
        if (!given || !_round.isOpen(*given))
            return given;
        _stage.clearQuestion();
        _screen.write(_stage.message(Message::kUsed), Ink::kYellow, 1, 196);
        _stage.wait(36);
        _screen.clearLine(1, 211, 196);
        askQuestion();
    }
}

void RoundScreens::showAnswerOpened(size_t place) {
    openAnswer(place);
    _screen.pot(_round.pot());
}

void RoundScreens::openAnswer(size_t place) {
    _screen.openAnswer(place, _round.question().answers[place]);
}

void RoundScreens::showScores(int32_t pot) {
    for (int family = 0; family < kFamilies; ++family)
        _screen.score(family, _game.family(family).score);
    _screen.pot(pot);
}

// (0x5c2a)
void RoundScreens::announce(int family, Message what, bool keepBoard) {
    if (keepBoard)
        _screen.keepBoard();
    _screen.clear();
    _stage.writeCentred(name(family) + _stage.message(what), Ink::kGreen, 100);
    _stage.wait(45);
    _screen.clear();
    _screen.putBoardBack();
}

// The answers nobody gave (0x5557).
void RoundScreens::openRest() {
    for (size_t i = 0; i < _round.question().answers.size(); ++i) {
        if (_round.isOpen(i))
            continue;
        _stage.play(TuneId::kReveal);
        openAnswer(i);
        _stage.wait(45);
    }
}

} // namespace reluva::familyfeud
