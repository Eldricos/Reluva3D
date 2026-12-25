// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/familyfeud/formats/pictures.h"
#include "engines/familyfeud/formats/questions.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// What Family Feud keeps in its program, menu.exe: tables, tunes and words
// (docs/engines/familyfeud/formats/menu-exe.md).

namespace reluva::familyfeud {

constexpr int kFamilies = 2;
constexpr int kPeoplePerFamily = 5;
constexpr int kPeople = kFamilies * kPeoplePerFamily;
constexpr int kFaceOffMembers = 4; // those who have pictures for a face-off: dad, mom, brother and sister
constexpr int kComputerNames = 5;
constexpr int kTicksPerSecond = 64; // the game's clock, which its tunes and delays count in

/** One of the ten people behind the desks: the frames f1.cut and f2.cut have of them. */
struct Person {
    /** The first, in both files end to end; the others follow it, all at the same place. */
    PictureSpec picture;
    int frames = 0;

    /** Where one of the frames is, from 0. */
    PictureSpec frame(int index) const {
        PictureSpec spec = picture;
        spec.offset += spec.size() * size_t(index);
        return spec;
    }
};

/** A family member at the face-off's podium, in a file for the two families' both. */
struct FaceOffMember {
    const char *file = nullptr;
    size_t fileSize = 0;
    /** The pictures that make up each family's one, standing. */
    std::array<std::vector<PictureSpec>, kFamilies> standing;
    /** What's drawn over them, in turn, as one family's rings in: the other's turning to look among it. */
    std::array<std::vector<PictureSpec>, kFamilies> moves;
};

/** A tune or an effect, for the PC's speaker. */
struct Tune {
    struct Note {
        uint16_t divisor = 0; // of the PC timer's 1,193,182 Hz; 0 for a rest
        int ticks = 0;
    };
    std::vector<Note> notes;
    bool loops = false; // from its start, till the game stops it
};

/** The tunes, by when they're played. */
enum class TuneId {
    kTitle,
    kTheme,         // the champions, the winnings and the computer's excuse
    kTopAnswer,     // the board's first answer
    kAnswer,        // another one
    kLastTopAnswer, // the one that clears the board, when it's the first
    kLastAnswer,    // and when it's another
    kReveal,        // an answer nobody gave, or one in Fast Money
    kWrong,
    kFaceOff, // two family members step up
    kAsk,     // the game waits for an answer
    kSecond,  // one gone of the time for it
    kKey,     // a choice made
    kCount
};

/** The game's messages, by what they're for. */
enum class Message {
    kPublisher, // the credits, a line each
    kPresents,
    kTitle,
    kTrademark, // small, after the title
    kShowsCopyright,
    kProgramCredit,
    kPublishersCopyright,
    kHowManyFamilies,
    kFamilyOne, // who the next questions are for
    kFamilyTwo,
    kReturning, // whether it's one of the champions
    kChampionsList,
    kSelect, // how to pick one, a line each
    kSelectKey,
    kSelectNone,
    kTypeName,
    kNameTaken,
    kRound, // the round's number follows
    kSurvey,
    kBoardHas, // how many answers follows, and then the next
    kBoardAnswers,
    kAnyKey,
    kFaceOff, // after a member's name
    kDouble,  // what an answer is worth in the last two rounds
    kTriple,
    kPossessive, // after a family's name, as the next three
    kTurnToGuess,
    kChanceToSteal,
    kWillTakeOver,
    kPlayOrPass,
    kPlayOrPassKeys,
    kWillPlay, // what the computer's family chooses
    kWillPass,
    kUsed,      // an answer that's open already
    kDidNotWin, // after the family's name, with fewer points
    kPointsWon, // those points follow
    kGetReady,  // after the other's
    kForFastMoney,
    kPlaysFirst, // after a member's name
    kPlaysNow,
    kExcusesFamily, // before the computer's family's name in an excuse, whose lines follow
    kLottery,
    kLotteryWon,
    kLotteryFamily, // after the name, as the next two that are the family's
    kLotteryEnd,
    kBirth,
    kBirthFamily,
    kBirthEnd,
    kTax,
    kTaxFamily,
    kTaxEnd,
    kBigMoney,
    kGrandTotal, // the total follows on the next line, in both
    kTotal,
    kPlayAgain,
    kCount
};

/** The game's tables, tunes and words, from the player's copy of its program. */
class Program {
public:
    /**
     * Reads menu.exe. Fails if it isn't a DOS program, or if any of the
     * tables isn't where the release Reluva knows has it.
     */
    Error load(std::span<const uint8_t> file);

    /** The people, one family's five and then the other's. */
    const std::array<Person, kPeople> &people() const { return _people; }
    /** The size of f1.cut and f2.cut together, by the people's frames. */
    size_t peopleSize() const { return _peopleSize; }
    /**
     * The frames a family shows one after another, counted through all ten
     * people: as they're glad of an answer, sorry for a wrong one, and turn
     * to the one who's asked.
     */
    ///@{
    std::span<const int> gladFrames(int family) const { return _glad[size_t(family)]; }
    std::span<const int> sorryFrames(int family) const { return _sorry[size_t(family)]; }
    std::span<const int> turningFrames(int family) const { return _turning[size_t(family)]; }
    ///@}
    /** Those who face off, in the order they do. */
    const std::array<FaceOffMember, kFaceOffMembers> &faceOffMembers() const { return _members; }

    /** What the members of a family are called, in their order. */
    const std::array<std::string, kPeoplePerFamily> &memberNames() const { return _memberNames; }
    /** The names the computer's family may have. */
    const std::array<std::string, kComputerNames> &computerNames() const { return _computerNames; }
    /** What comes before a question's text, with its space ("NAME A "): by Question::opener. */
    const std::array<std::string, kOpeners> &openers() const { return _openers; }
    /** Letters exchanged in a typed answer that isn't right as it is: a letter, then what it's tried as. */
    const std::vector<std::string> &letterSwaps() const { return _letterSwaps; }
    /** The same for pairs of letters: a pair, then what it's tried as. */
    const std::vector<std::string> &pairSwaps() const { return _pairSwaps; }

    /** A message, as it's shown. */
    const std::string &message(Message id) const { return _messages[size_t(id)]; }
    /** A tune. */
    const Tune &tune(TuneId id) const { return _tunes[size_t(id)]; }
    /** Its name, for the viewer. */
    static const char *tuneName(TuneId id);

private:
    std::array<Person, kPeople> _people;
    size_t _peopleSize = 0;
    std::array<std::array<int, 7>, kFamilies> _glad{};
    std::array<std::array<int, 7>, kFamilies> _sorry{};
    std::array<std::array<int, 8>, kFamilies> _turning{};
    std::array<FaceOffMember, kFaceOffMembers> _members;
    std::array<std::string, kPeoplePerFamily> _memberNames;
    std::array<std::string, kComputerNames> _computerNames;
    std::array<std::string, kOpeners> _openers;
    std::vector<std::string> _letterSwaps;
    std::vector<std::string> _pairSwaps;
    std::array<std::string, size_t(Message::kCount)> _messages;
    std::array<Tune, size_t(TuneId::kCount)> _tunes;
};

} // namespace reluva::familyfeud
