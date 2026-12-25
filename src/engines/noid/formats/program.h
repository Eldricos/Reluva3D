// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the game keeps in `NOID.EXE` itself: what stands on each floor, the
// animations, and the speaker's tunes (docs/engines/noid/formats/program.md).

#pragma once

#include "audio/pc_speaker.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::noid {

/** The building: the street (0), ten screens of three storeys each (1 to 10), and the roof (11). */
///@{
constexpr int kFloors = 12;
constexpr int kStreet = 0;
constexpr int kRoof = 11;
constexpr int kStoreys = 3;
///@}
constexpr int kAnimations = 25;
constexpr int kSongs = 13;

/** Pictures by where they are in `BACKGR.XYZ`. */
enum BackgroundPicture {
    kDoorPictures = 0, ///< Four: open on the right and on the left, then shut.
    kKeyPicture = 4,
    kKeyMask = 5,
    kHolePicture = 6,     ///< An open trap door.
    kHoleEdgePicture = 7, ///< Its front edge, over whoever falls through it.
    kPhonePicture = 15,
    kPhoneRingingPicture = 16,
    kLockedDoorPicture = 23, ///< Two, in turn, until floor 29's computer has the access code.
};

/** What comes after the player, as the game numbers it (0069:10d2). */
enum class NoidKind {
    kWalking = 2,
    kLauncher, ///< Walks with a rocket launcher.
    kRocket,   ///< By itself, from off the screen.
    kPlane,    ///< Over the roof.
    kBalloon,  ///< Of water, dropped by the plane. To the game it's a rocket, but for a number of its own (09e6:0008).
};

/** What answering a phone does (086a:0483). */
enum class PhoneKind {
    kBomb = 1, ///< The Noid's; the next two kinds take two and three rounds of it.
    kBombTwice,
    kBombThrice,
    kKey,      ///< One in the coin return.
    kClue,     ///< A figure of the access code.
    kComputer, ///< Not a phone: asks for the access code.
    kBonus,    ///< Points, pizzas and Noid Avoiders.
    kLastDoor, ///< Not a phone: the door of floor 30, with three locks.
};

/** The computer and the last door never ring (086a:0423). */
constexpr bool rings(PhoneKind kind) {
    return kind != PhoneKind::kComputer && kind != PhoneKind::kLastDoor;
}

/** One of the 25 things the player or a Noid does: the sprites shown, a frame each. Empty if it never does. */
using Animation = std::vector<int>;

/** Where Noids come in from. Storeys are 1 to 3, from the bottom. */
struct Wave {
    int storey = 0;
    bool fromLeft = false;
    NoidKind kind = NoidKind::kWalking;
    int chance = 0; ///< One comes in one frame out of this many, if there's room for it.
    int speed = 0;  ///< In pixels a frame.
};

/** A thing drawn on a floor before play. */
struct Furniture {
    int x = 0;
    int y = 0;
    int picture = 0; ///< In BACKGR.XYZ. All but 13 and 14 are masks, for the picture before.
};

/** A key to pick up. */
struct Key {
    int x = 0;
    int y = 0;
};

/** A trap door, shut until it's stepped on. */
struct TrapDoor {
    int storey = 0;
    int x = 0;
};

/** A phone, or what is used as one is. */
struct Phone {
    int storey = 0;
    int x = 0;
    PhoneKind kind = PhoneKind::kBomb;
};

/** Which of a floor's doors are shut, by storey from the bottom. */
struct Doors {
    std::array<bool, kStoreys> shutLeft{};
    std::array<bool, kStoreys> shutRight{};
};

/** What stands on a floor, and who comes. */
struct Floor {
    Doors doors;
    int mostNoids = 0; ///< At once.
    std::vector<Wave> waves;
    std::vector<Furniture> furniture;
    std::vector<Key> keys;
    std::vector<TrapDoor> trapDoors;
    std::vector<Phone> phones;
};

/** All of it. */
struct ProgramTables {
    std::array<int, kStoreys> storeyY{}; ///< Where each storey's sprites are drawn, from the bottom.
    std::array<int, kStoreys> doorY{};
    std::array<Animation, kAnimations> player;
    std::array<Animation, kAnimations> noids;
    std::array<Floor, kFloors> floors;
    std::array<std::vector<audio::SpeakerNote>, kSongs> tunes; ///< Each to be played over and over.
};

/** Where doors are drawn, on each side (068b:0001). */
///@{
constexpr int kDoorLeftX = 4;
constexpr int kDoorRightX = 305;
///@}
/** How far below its storey's top an open trap door's hole is drawn, and the hole's front edge (04d2:000f, 04d2:02c5). */
///@{
constexpr int kHoleY = 28;
constexpr int kHoleEdgeY = 32;
///@}
/** The locked door's floor and storey; it's on the left (068b:01d8). */
///@{
constexpr int kLockedDoorFloor = 10;
constexpr int kLockedDoorStorey = 2;
///@}
/** The picture of a door in BACKGR.XYZ. */
constexpr int doorPicture(bool left, bool shut) {
    return kDoorPictures + (shut ? 2 : 0) + (left ? 1 : 0);
}

/** The file holding a floor's picture (0969:054b). */
std::string floorPictureFile(int floor);
/** The song and tune heard on a floor, 0 to 12 (095b:0031). The title has the street's, the last scene 12. */
constexpr int floorSong(int floor) {
    return floor % kSongs;
}

/** The CRC-32 of version 1.1's `NOID.EXE`, the one whose tables Reluva knows the places of. */
constexpr uint32_t kKnownProgramCrc = 0x25383b9b;
/** Reads the tables of that program; fails for any other. */
Error readProgram(std::span<const uint8_t> exe, ProgramTables &out);
/** The same from the program's data segment alone; fails if a table makes no sense. */
Error readTables(std::span<const uint8_t> data, ProgramTables &out);

} // namespace reluva::noid
