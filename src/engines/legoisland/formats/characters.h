// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::legoisland {

/**
 * The pieces a character is made of, in the order the game's tables give
 * them (docs/engines/legoisland/formats/characters.md): the shared part's
 * ROIs of these names, but for the body and the hat, which a character
 * picks.
 */
inline constexpr std::array<const char *, 10> kCharacterPieces = {
    "body", "infohat", "infogron", "head", "arm-lft", "arm-rt", "claw-lft", "claw-rt", "leg-lft", "leg-rt"};

/** How one piece of a character looks. */
struct CharacterPieceLook {
    std::string part;    // the shared part's ROI drawn for it ("bodyred", "phat"), or empty for the piece's own
    std::string color;   // a Lego colour's name ("lego red"), or empty
    std::string texture; // a picture ("peprface.gif") on its picture meshes, or empty
};

/** A character as the game first dresses it. */
struct CharacterLook {
    std::string name; // in lower case, as an animation's actor names it: "pepper", "brickstr"
    std::array<CharacterPieceLook, kCharacterPieces.size()> pieces;
};

/** One of the game's colours by name. */
struct LegoColor {
    std::string name; // "lego red", "lego red flat"...
    std::array<uint8_t, 3> rgb{};
};

/**
 * Where a piece starts in its character, before an animation moves it:
 * where its middle is, the way it faces (its z) and its up (its y), in
 * the character's own space.
 */
struct CharacterPieceStart {
    std::array<float, 3> position{};
    std::array<float, 3> direction{0, 0, 1};
    std::array<float, 3> up{0, 1, 0};
};

/** The game's characters' looks and its colours, from its program. */
struct CharacterLooks {
    std::vector<CharacterLook> characters;
    std::vector<LegoColor> colors;
    /** Each piece's start, in kCharacterPieces' order; false if the table wasn't found. */
    std::array<CharacterPieceStart, kCharacterPieces.size()> starts;
    bool hasStarts = false;
    /** The paint variables' defaults: "c_rcwhl2y0" to "lego black", in lower case. */
    std::map<std::string, std::string> paints;

    /** A character by name, in any case; null if there's none. */
    const CharacterLook *find(const std::string &name) const;
    /** A colour by name, in any case; null if there's none. */
    const LegoColor *color(const std::string &name) const;
    /**
     * The colour a mesh coloured by name takes from its material's name,
     * as the game finds it: "indir-f-<x>" or "indir-g-<x>" the colour the
     * variable "c_<x>" starts with, else the colour of that name; null if
     * it's none.
     */
    const LegoColor *colorByName(const std::string &material) const;
};

/**
 * Reads the characters' looks, the colours and the pieces' starts from
 * LEGO1.DLL's own tables: found by what they point to (the first
 * character's name, "pepper"; the first colour's, "lego black"; the first
 * piece's, "body", twice; the paints', pairs of a "c_" name and a colour's),
 * as in the English 1.0 release. A missing pieces' or paints' table isn't an
 * error: hasStarts says, and paints is empty.
 */
Error readCharacterLooks(const std::vector<uint8_t> &dll, CharacterLooks &out);

} // namespace reluva::legoisland
