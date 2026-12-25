// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

// The game's pictures and font (docs/engines/cluemd/formats/pictures.md),
// read into 8-bit surfaces of colour numbers, for palette().

namespace reluva::cluemd {

/** The two sets the game has of each picture, each drawn for its own colours. */
enum class Display : uint8_t { kEga, kCga };

/** A picture's size, in pixels. */
///@{
constexpr int kScreenW = 320;
constexpr int kScreenH = 200;
constexpr int kCardW = 40;
constexpr int kCardH = 56;
constexpr int kFigureSize = 32;
constexpr int kLetterSize = 8;
///@}

/** CARDS: the back, then the rooms, the suspects and the weapons, each in its table's order (program_data.h). */
///@{
constexpr int kCards = 31;
constexpr int kFirstRoomCard = 1;
constexpr int kFirstSuspectCard = 13;
constexpr int kFirstWeaponCard = 23;
///@}

/** SPRITES: the same figures of each suspect in turn, then the victim's two. */
///@{
constexpr int kFigures = 182;
constexpr int kFiguresPerSuspect = 18;
constexpr int kVictimStanding = 180;
constexpr int kVictimLying = 181;
///@}

/** A suspect's figures, from the first of theirs. */
///@{
constexpr int kWalkingLeft = 0;  // 3
constexpr int kWalkingRight = 3; // 3
constexpr int kWalkingUp = 6;    // 2
constexpr int kWalkingDown = 8;  // 2
constexpr int kArmed = 10;       // one with each weapon
///@}

/** The display's colours, by number: EGA's 16, or the 4 the CGA program chooses. */
std::span<const Color> palette(Display display);

/** A picture held plane by plane, the lowest bit's first, each whole before the next; `w` is a multiple of 8. */
Surface planarPicture(const uint8_t *bytes, int planes, int w, int h);

/** A CGA picture: two bits a pixel, its lines in order; `w` is a multiple of 4. */
Surface cgaPicture(const uint8_t *bytes, int w, int h);

/** Reads TITLE, ALIVE, DEAD or BOARD. */
Error readScreen(const std::vector<uint8_t> &file, Display display, Surface &out);

/** Reads CARDS: kCards surfaces. */
Error readCards(const std::vector<uint8_t> &file, Display display, std::vector<Surface> &out);

/** The number of the pixels round a figure, which aren't drawn. */
constexpr uint8_t kSeeThrough = 0xff;

/** Reads SPRITES: kFigures surfaces, each figure in the colours of who it is. */
Error readFigures(const std::vector<uint8_t> &file, Display display, std::vector<Surface> &out);

/** Reads CHARSET: a surface of 0 and 1 for each character, by ASCII code from 0. */
Error readFont(const std::vector<uint8_t> &file, std::vector<Surface> &out);

} // namespace reluva::cluemd
