// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/carmen/formats/agents.h"
#include "engines/carmen/formats/animation.h"
#include "engines/carmen/formats/font.h"
#include "engines/carmen/formats/picture.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::carmen {

/** A text that's in the program; each is added with the part of the game that shows it. */
enum class Text {
    kAbout,        ///< The game's title and version, a line each, lines ended by '\r'.
    kCopyright,    ///< Along the title screen's foot, after a (c) that's drawn apart.
    kWhere,        ///< Over the building.
    kLeave,        ///< Asks whether to leave the building.
    kYes,          ///< A question's two buttons.
    kNo,           ///< @copydoc kYes
    kPressAnyKey,  ///< In a box of its own.
    kMouseMode,    ///< Says what the pointer is moved by now.
    kKeyboardMode, ///< @copydoc kMouseMode
    kSoundOn,      ///< Says whether there's sound from now on.
    kSoundOff,     ///< @copydoc kSoundOn

    // What Diane says in Personnel, in the order she can.
    kWelcome,
    kNoOpenings, ///< The roster is full.
    kAssignments,
    kEnterName,
    kCriminal, ///< The name typed is a suspect's.
    kRetired,  ///< It's in the Hall of Fame.
    kOnFile,   ///< It's on the roster: a rank, a name and who to go to are put in, then the next two say where.
    kDownTheHall,
    kOnFloor, ///< A floor's name is put in.
    kHired,
    kCheckIn, ///< The agent's name is put in, as in the other texts that are written out.

    // The form, and the names it doesn't take besides the suspects'.
    kFormHeading,
    kForm,
    kCrook,
    kOtherCrook,
    kShortcut, ///< What a developer's name begins with, before a figure (docs/engines/carmen/systems/building.md).

    // What each floor's agent says, of the texts that are the same for all.
    kNotOnRoster,
    kApplicants,
    kCheckInByKeys,
    kCheckInByMouse,
    kNewAgent,
    kDutyRoster, ///< Over the names; a floor's name is put in.

    kFameEmpty,

    // The roster's window.
    kRosterTitle,
    kRosterPage, ///< After the title, if there's more than one; its number is put in.
    kNameColumn,
    kRankColumn,
    kCasesColumn,
    kFloorColumn,
    kHasCase, ///< After the name of an agent who has saved a case.
    kNoAgents,

    kHome, ///< Where the Chronoskimmer is at first.

    // What the panel of the Chronoskimmer says. Most have names in them, which are filled in as they're shown.
    kSystemCheck, ///< The first three an agent sees, once a run.
    kDiagnostics,
    kNoAnomalies,
    kTheUSA, ///< The one country that needs an article.
    kCrimeAlert,
    kTheft, ///< A year is put in.
    kSomeoneSeen,
    kHoursGiven, ///< Their number is put in.
    kCountingOnYou,
    kPrepareToJump, ///< A year is put in.
    kActivatingWarp,
    kCoordinatesLocked,
    kWarpSequencing,
    kLaunch,
    kReturning,
    kNowhere,     ///< Where an agent goes who has given a case up.
    kWastingTime, ///< Said to them there.
    kContinue,    ///< The button to go on.
    kMore,        ///< The same, when there's more to read.
    kEndProgram,  ///< Asks whether to.
    kEndYes,      ///< Its buttons.
    kEndNo,       ///< @copydoc kEndYes
    kSaveCase,    ///< Shown while it's done.
    kCaseNotSaved,

    // Searching.
    kHenchman,
    kRightTrack,
    kObjectFound,
    kScanFurther,
    kBackground, ///< What the object says of its time is put in.

    // The evidence computer.
    kCompute,
    kInputRequired,
    kWarrantEntered,
    kWarrantIssued, ///< A name is put in.
    kWarrantCanceled,
    kRobotActivated,
    kInsufficientData,
    kPossibleSuspects,
    kNoSuspects,

    // The end of a case: the Capture Robot, then the Chief.
    kSuspectLocated,
    kBayDoorsOpen,
    kRobotLaunched,
    kRobotLocked,
    kSuspectTracked,
    kRobotDisengaged,
    kNoArrest,
    kFalseArrest,
    kStandBy,
    kFromTheChief, ///< Begins the next one's text.
    kOutOfTime,
    kUnsolved,
    kCaseSolved,
    kReturned, ///< A year is put in.
    kPrison,
    kCaptured,
    kNoWarrant,
    kTrailed,
    kWrongWarrant, ///< A name is put in.
    kOnYourRecord,
    kCommendation,
    kNextCase, ///< Asks for it.
    kNextYes,  ///< Its buttons.
    kNextNo,   ///< @copydoc kNextYes
    kGoodWork,
    kRest,
    kStudy,
    kGoodbye,

    // Saving a case, and going on with it.
    kCaseSaved,
    kCaseKept,   ///< Asks whether to go on with it.
    kNewCase,    ///< Its buttons.
    kResumeCase, ///< @copydoc kNewCase
    kRetrieving,
    kCaseLost,
    kWelcomeBack,
    kTheftBefore, ///< A year is put in.
    kHasWarrant,  ///< A name is put in.
    kNeedsWarrant,
    kGoodWishes, ///< One of the texts 9010, an article and a country are put in.

    // A new rank.
    kOneMoreTest,
    kEncyclopedia, ///< Asks for the word on a page, whose number is put in.
    kFirstPromotion,
    kPromotion,
    kThirdFloor, ///< Where the agent's next desk is, then who's there.
    kAtThirdFloor,
    kFourthFloor, ///< @copydoc kThirdFloor
    kAtFourthFloor,
    kFifthFloor, ///< @copydoc kThirdFloor
    kAtFifthFloor,
    kLeaderCaught,
    kTopRank,
    kIntoFame,
    kWatchOut,
    kRetiring,
    kFarewell,
};

/** Texts that go together, one for each of what they're about. */
enum class TextGroup {
    kFloors,        ///< What the floors are called, from the second up, as each of the next four goes.
    kNobodyHere,    ///< Said to someone whose floor it isn't, when nobody's it is.
    kGreetings,     ///< Said by the floor's agent.
    kChronoskimmer, ///< Said as an agent is given one; their rank and name are put in.
    kFloorAgents,   ///< Who's on each floor.
    kRosterButtons, ///< The roster's four, from the left.
    kSuspects,      ///< The names of all.
};

/** Animations that belong together. */
enum class Scene {
    kTitle,       ///< The title's letters growing.
    kLab,         ///< The one there is.
    kLounge,      ///< Any of these may play.
    kHenchmen,    ///< One of each.
    kAccomplices, ///< One of each.
    kScan,        ///< The scanner's ray over the view.
    kWarrant,     ///< The Capture Robot being got ready.
    kArrest,      ///< Those of the thief's arrest, by Arrest.
};

/** The animations of an arrest, by their place among Scene::kArrest's: what the thief does, and the Capture Robot. */
enum class Arrest {
    kTurns,
    kLooksAbout,
    kRunsLeft,
    kRobotFliesIn,
    kRunsRight,
    kRobotFollows,
    kStops,
    kLooksAgain,
    kRobotLowers,
    kRobotRises,
};

/** What the buttons beside the Chronoskimmer's panel are for at a time: the one at the bottom, then from the top. */
enum class Menu { kSearch, kData, kAbort, kDossiers };

constexpr int kSuspects = 16;
constexpr int kMostHours = 99; // that a case can have, as the clock has two figures
constexpr int kQuestions = 24; // of the encyclopedia that there's a question about
constexpr int kTraits = 5;     // what's known of a suspect: sex, hair, eyes, favourite artist and author

/** A suspect, whose name is in TextGroup::kSuspects. */
struct Suspect {
    std::array<uint8_t, kTraits> traits{}; // each by its place among what it can be, from 1
};

/** How many hours a case can be given, at a rank. */
struct Hours {
    int middle = 0;
    int spread = 0; // so many more or fewer
};

/** The mouse pointer: 16 rows of 16 pixels, a bit each, the leftmost the highest. */
struct Pointer {
    static constexpr int kSize = 16;
    int hotX = 0; // the point in it that points
    int hotY = 0;
    std::array<uint16_t, kSize> around{}; // 0 where it's drawn, in black
    std::array<uint16_t, kSize> inside{}; // 1 where it's drawn in colour, over that
};

/** Colours that go round and round. */
using Glow = std::array<Color, 26>;

/** Where a group of texts is: offsets of texts, one every `step` bytes from `at`. */
struct TextGroupLayout {
    uint16_t at = 0;
    int count = 0;
    int step = 2;
};

/** Where a release's program holds what the game needs of it: offsets in its data segment, but for the segments. */
struct ProgramLayout {
    uint16_t dataSegment = 0;
    uint16_t pointerSegment = 0; // which starts with the mouse pointer
    uint16_t beepSegment = 0;
    uint16_t beep = 0; // in that one
    uint16_t font = 0;
    uint16_t palette = 0;
    uint16_t titleGlow = 0;
    std::map<Scene, std::vector<uint16_t>> scenes;
    uint16_t promotions = 0;
    uint16_t pages = 0; // of the encyclopedia
    uint16_t suspects = 0;
    uint16_t hours = 0;       // the middle of each rank's
    uint16_t hoursSpread = 0; // and how far from it they go
    std::map<Text, uint16_t> texts;
    std::map<Menu, std::vector<uint16_t>> menus; // one that has pages has more than one
    std::map<TextGroup, TextGroupLayout> textGroups;
};

/**
 * The parts of the game's data that are in its program, CARMEN.EXE, read
 * from the player's own copy (docs/engines/carmen/formats/program.md).
 */
class Program {
public:
    /** Reads them from the program's file, packed as it comes. */
    Error open(const std::filesystem::path &file, const ProgramLayout &layout);

    const Font &font() const { return _font; }
    /** The program's own colours, for the pictures that come with none. */
    const Colors &colors() const { return _colors; }
    const Pointer &pointer() const { return _pointer; }
    /** The colours that run through the title's letters. */
    const Glow &titleGlow() const { return _titleGlow; }
    /** A scene's animations; none if the release's layout doesn't have them. */
    const std::vector<Animation> &scene(Scene id) const;
    /** The PC speaker's sound for what the player can't do, as a file of sounds would hold it. */
    const std::vector<uint8_t> &beep() const { return _beep; }
    /** How many cases an agent has solved when each rank ends, from the first. */
    const std::array<uint8_t, kRanks> &promotions() const { return _promotions; }
    /** The pages of the encyclopedia that the game asks about. */
    const std::array<uint16_t, kQuestions> &pages() const { return _pages; }
    /** All suspects, in the order of their names. */
    const std::vector<Suspect> &suspects() const { return _suspects; }
    /** How many hours an agent of that rank can be given. */
    const Hours &hours(int rank) const { return _hours.at(size_t(rank)); }
    /** The text's bytes, or none if the release's layout doesn't have it. */
    const std::string &text(Text id) const;
    /** The same for one of a group. */
    const std::string &text(TextGroup group, int i) const;
    /** All of a group's. */
    const std::vector<std::string> &texts(TextGroup group) const;
    /** A country's name, with an article if it needs one. */
    const std::string &withArticle(const std::string &country) const;
    /** What a menu's buttons say, on one of its pages. */
    const std::vector<std::string> &menu(Menu id, int page = 0) const;

private:
    Font _font;
    Colors _colors{};
    Pointer _pointer;
    Glow _titleGlow{};
    std::map<Scene, std::vector<Animation>> _scenes;
    std::vector<uint8_t> _beep;
    std::array<uint8_t, kRanks> _promotions{};
    std::array<uint16_t, kQuestions> _pages{};
    std::vector<Suspect> _suspects;
    std::array<Hours, kRanks> _hours{};
    std::map<Text, std::string> _texts;
    std::map<TextGroup, std::vector<std::string>> _textGroups;
    std::map<Menu, std::vector<std::vector<std::string>>> _menus;
};

} // namespace reluva::carmen
