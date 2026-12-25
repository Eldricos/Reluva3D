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
    uint16_t titleAnimation = 0;
    uint16_t labAnimation = 0;
    std::array<uint16_t, 3> loungeAnimations{};
    uint16_t promotions = 0;
    std::map<Text, uint16_t> texts;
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
    /** The title's letters growing. */
    const Animation &titleAnimation() const { return _titleAnimation; }
    /** What plays in the lab, and what may in the lounge. */
    ///@{
    const Animation &labAnimation() const { return _labAnimation; }
    const std::array<Animation, 3> &loungeAnimations() const { return _loungeAnimations; }
    ///@}
    /** The PC speaker's sound for what the player can't do, as a file of sounds would hold it. */
    const std::vector<uint8_t> &beep() const { return _beep; }
    /** How many cases an agent has solved when each rank ends, from the first. */
    const std::array<uint8_t, kRanks> &promotions() const { return _promotions; }
    /** The text's bytes, or none if the release's layout doesn't have it. */
    const std::string &text(Text id) const;
    /** The same for one of a group. */
    const std::string &text(TextGroup group, int i) const;
    /** All of a group's. */
    const std::vector<std::string> &texts(TextGroup group) const;

private:
    Font _font;
    Colors _colors{};
    Pointer _pointer;
    Glow _titleGlow{};
    Animation _titleAnimation;
    Animation _labAnimation;
    std::array<Animation, 3> _loungeAnimations;
    std::vector<uint8_t> _beep;
    std::array<uint8_t, kRanks> _promotions{};
    std::map<Text, std::string> _texts;
    std::map<TextGroup, std::vector<std::string>> _textGroups;
};

} // namespace reluva::carmen
