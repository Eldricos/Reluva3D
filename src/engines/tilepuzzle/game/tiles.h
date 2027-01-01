// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reluva::tilepuzzle {

/** A way to move or face; kNone is standing still. */
enum class Direction : uint8_t { kUp, kRight, kDown, kLeft, kNone };

/** The four ways to move, clockwise from up. */
constexpr std::array<Direction, 4> kDirections = {Direction::kUp, Direction::kRight, Direction::kDown,
                                                  Direction::kLeft};

/** How far a step that way goes across and down. */
///@{
constexpr int stepX(Direction d) {
    return d == Direction::kRight ? 1 : d == Direction::kLeft ? -1 : 0;
}
constexpr int stepY(Direction d) {
    return d == Direction::kDown ? 1 : d == Direction::kUp ? -1 : 0;
}
///@}

/** `d` turned clockwise by that many quarters; kNone stays kNone. */
constexpr Direction turned(Direction d, int quarters) {
    return d == Direction::kNone ? d : Direction((int(d) + quarters) & 3);
}

/** What a cell is made of. */
enum class Ground : uint8_t {
    kFloor,
    kFlagstones,
    kWall,
    kBrick,
    kIdol,
    kTorch,
    kCrackedWall,
    kSecretDoor,
    kInvisibleWall,
    kFakeWall,
    kDirt,
    kWater,
    kFire,
    kMine,
    kSteppingStone,
    kBrazier,
    kGoal,
    kSand,
    kIce,
    kIceCornerUpLeft, // named for where its walls are, clockwise
    kIceCornerUpRight,
    kIceCornerDownRight,
    kIceCornerDownLeft,
    kCrumbling,
    kPit,
    kRollerUp,
    kRollerRight,
    kRollerDown,
    kRollerLeft,
    kOneWayUp,
    kOneWayRight,
    kOneWayDown,
    kOneWayLeft,
    kDoorRed,
    kDoorBlue,
    kDoorGreen,
    kDoorYellow,
    kGemGate,
    kGateShut,
    kGateOpen,
    kSwitch,
    kPlate,
    kTeleporter,
    kBurrowShut,
    kBurrowOpen,
    kJetsOff,
    kJetsOn,
    kTrapSet,
    kTrapOpen,
    kLever,
    kCrystal,
    kMakerUp, // named for where its boulders go
    kMakerRight,
    kMakerDown,
    kMakerLeft,
    kSpearUp, // the hole, named for where its spear goes
    kSpearRight,
    kSpearDown,
    kSpearLeft,
    kPipeUp, // named for where its water goes
    kPipeRight,
    kPipeDown,
    kPipeLeft,
    kPipeBroken,
    kLampUp,
    kLampRight,
    kLampDown,
    kLampLeft,
    kSign,
    kThief,
    kExit,
    kLevelDoor,
    kCount
};

/** What stands in a cell when the level starts. */
enum class ThingKind : uint8_t {
    kNone,
    kPlayer,
    kGem,
    kTreasure,
    kKeyRed,
    kKeyBlue,
    kKeyGreen,
    kKeyYellow,
    kSpikedBoots,
    kFlippers,
    kHeavyBoots,
    kFireproofBoots,
    kLantern,
    kBoulder,
    kKeg,
    kMirrorRising,  // like /
    kMirrorFalling, // like \ .
    kSpider,
    kScorpion,
    kBeetle,
    kSnake,
    kStatue,
    kMummy,
    kGolem,
    kCount
};

/** How many colours of key and door there are. */
constexpr int kKeyColors = 4;

/** How many colours link switches and plates to what they work, and teleporters: the keys' four, purple and cyan. */
constexpr int kLinkColors = 6;
/** A link colour as level files (its first letter in their grid) and the editor name it. */
///@{
extern const std::array<const char *, kLinkColors> kLinkWords;
extern const std::array<const char *, kLinkColors> kLinkNames;
///@}

/** A thing in its cell; only creatures use the facing. A creature in a burrow is what comes out of it. */
struct Thing {
    ThingKind kind = ThingKind::kNone;
    Direction facing = Direction::kNone;
    uint8_t linkColor = 0; // of a linked one
    /** Equal when both are. */
    bool operator==(const Thing &) const = default;
};

/** A ground or a thing as level files and the editor know it. */
struct TileInfo {
    char code;        // in a level's grids; 0 for creatures, which are listed by name
    const char *word; // a creature's name in level files; null for the rest
    const char *name; // in the editor
    const char *help; // its rule, in one line
};

/** What's known of a ground or a thing. */
///@{
const TileInfo &info(Ground ground);
const TileInfo &info(ThingKind kind);
///@}
/** What's known of a thin wall, which is between two cells, and so neither. */
const TileInfo &thinWallInfo();
/** The ground with that code in a level file; false if there's none. */
bool groundFromCode(char code, Ground &out);
/** The thing with that code in a level file, creatures not among them; false if there's none. */
bool thingFromCode(char code, ThingKind &out);
/** The creature of that name in a level file; false if there's none. */
bool creatureFromWord(std::string_view word, ThingKind &out);

/** Whether it moves or acts by itself. */
constexpr bool isCreature(ThingKind kind) {
    return kind >= ThingKind::kSpider && kind < ThingKind::kCount;
}
/** Whether it stays where it is, and shoots along the way it looks. */
constexpr bool isShooter(ThingKind kind) {
    return kind == ThingKind::kSnake || kind == ThingKind::kStatue;
}
/** Whether it's a creature of stone, which water doesn't move. */
constexpr bool isStone(ThingKind kind) {
    return kind == ThingKind::kStatue || kind == ThingKind::kGolem;
}
/** Whether it's picked up by walking over it. */
constexpr bool isItem(ThingKind kind) {
    return kind >= ThingKind::kGem && kind <= ThingKind::kLantern;
}
/** Whether it's worn, once it's picked up. */
constexpr bool isWorn(ThingKind kind) {
    return kind >= ThingKind::kSpikedBoots && kind <= ThingKind::kLantern;
}
/** Whether it turns a beam of light. */
constexpr bool isMirror(ThingKind kind) {
    return kind == ThingKind::kMirrorRising || kind == ThingKind::kMirrorFalling;
}
/** The way a beam going `d` leaves a mirror. */
constexpr Direction reflected(ThingKind mirror, Direction d) {
    const bool isAcross = stepX(d) != 0;
    return turned(d, isAcross == (mirror == ThingKind::kMirrorFalling) ? 1 : 3);
}
/** Whether the player pushes it: boulders, and kegs and mirrors, which go where a boulder can. */
constexpr bool isPushed(ThingKind kind) {
    return kind >= ThingKind::kBoulder && kind <= ThingKind::kMirrorFalling;
}
/**
 * The walls, whatever they look like, and what's built into them: levers, crystals, boulder makers, spears,
 * pipes and lamps. A secret door is one until it's opened, a fake wall isn't.
 */
constexpr bool isWall(Ground ground) {
    return (ground >= Ground::kWall && ground <= Ground::kInvisibleWall) ||
           (ground >= Ground::kLever && ground <= Ground::kLampLeft);
}
/** Whether it's drawn as something else in the game: only the editor shows it for what it is. */
constexpr bool isHidden(Ground ground) {
    return ground >= Ground::kSecretDoor && ground <= Ground::kFakeWall;
}
/** Whether the player goes through it, but nothing else does. */
constexpr bool isPlayersOnly(Ground ground) {
    return ground == Ground::kFakeWall || ground == Ground::kDirt || ground == Ground::kThief;
}
/** Whether what's on it slides. */
constexpr bool isIce(Ground ground) {
    return ground >= Ground::kIce && ground <= Ground::kIceCornerDownLeft;
}
/** Which ice corner it is, 0 to 3 clockwise from the one with its walls up and left; -1 for other ground. */
constexpr int iceCorner(Ground ground) {
    return ground >= Ground::kIceCornerUpLeft && ground <= Ground::kIceCornerDownLeft
               ? int(ground) - int(Ground::kIceCornerUpLeft)
               : -1;
}
/** Whether it can be gone into and out of on that side: ice corners have a wall on two of theirs. */
constexpr bool isOpenTo(Ground ground, Direction side) {
    const int corner = iceCorner(ground);
    return corner < 0 || side == turned(Direction(corner), 1) || side == turned(Direction(corner), 2);
}
/** The way what came in going `d` slides on: an ice corner turns it to its other open side. */
constexpr Direction slideDirection(Ground ground, Direction d) {
    const int corner = iceCorner(ground);
    if (corner < 0 || d == Direction::kNone)
        return d;
    const Direction side = turned(Direction(corner), 1);
    return turned(d, 2) == side ? turned(side, 1) : side;
}
/** The way a roller carries what's on it; kNone for other ground. */
constexpr Direction rollerDirection(Ground ground) {
    return ground >= Ground::kRollerUp && ground <= Ground::kRollerLeft
               ? Direction(int(ground) - int(Ground::kRollerUp))
               : Direction::kNone;
}
/** The only way into a one-way door; kNone for other ground. */
constexpr Direction oneWayDirection(Ground ground) {
    return ground >= Ground::kOneWayUp && ground <= Ground::kOneWayLeft
               ? Direction(int(ground) - int(Ground::kOneWayUp))
               : Direction::kNone;
}
/** The way a pipe's water goes, if it isn't broken; kNone for other ground. */
constexpr Direction pipeDirection(Ground ground) {
    return ground >= Ground::kPipeUp && ground <= Ground::kPipeLeft ? Direction(int(ground) - int(Ground::kPipeUp))
                                                                    : Direction::kNone;
}
/** The way a lamp's beam goes; kNone for other ground. */
constexpr Direction lampDirection(Ground ground) {
    return ground >= Ground::kLampUp && ground <= Ground::kLampLeft ? Direction(int(ground) - int(Ground::kLampUp))
                                                                    : Direction::kNone;
}
/** The way a boulder maker's boulders go; kNone for other ground. */
constexpr Direction makerDirection(Ground ground) {
    return ground >= Ground::kMakerUp && ground <= Ground::kMakerLeft ? Direction(int(ground) - int(Ground::kMakerUp))
                                                                      : Direction::kNone;
}
/** The way a spear comes out of its hole in the wall; kNone for other ground. */
constexpr Direction spearDirection(Ground ground) {
    return ground >= Ground::kSpearUp && ground <= Ground::kSpearLeft ? Direction(int(ground) - int(Ground::kSpearUp))
                                                                      : Direction::kNone;
}
/** Whether it's a hole in the wall for creatures. */
constexpr bool isBurrow(Ground ground) {
    return ground == Ground::kBurrowShut || ground == Ground::kBurrowOpen;
}
/** Whether it's a floor with nozzles in it that fire comes out of, whether or not it does. */
constexpr bool isJets(Ground ground) {
    return ground == Ground::kJetsOff || ground == Ground::kJetsOn;
}
/** Whether it's a floor that holds what steps on it, whether or not it does now. */
constexpr bool isTrap(Ground ground) {
    return ground == Ground::kTrapSet || ground == Ground::kTrapOpen;
}
/** Whether it lets everything through while it's open, and nothing else. */
constexpr bool isGate(Ground ground) {
    return ground >= Ground::kGemGate && ground <= Ground::kGateOpen;
}
/**
 * Whether each cell of it can have a text of its own: what a sign says, the file of the level behind a door, how
 * many gems a gem gate takes, or when a lever's turn is.
 */
constexpr bool hasText(Ground ground) {
    return ground == Ground::kSign || ground == Ground::kLevelDoor || ground == Ground::kGemGate ||
           ground == Ground::kLever;
}
/** Whether it works with what has the same link colour. */
///@{
constexpr bool isLinked(Ground ground) {
    return ground >= Ground::kGateShut && ground <= Ground::kSpearLeft;
}
constexpr bool isLinked(ThingKind kind) {
    return kind == ThingKind::kGolem;
}
///@}
/** Whether it works its link colour: a switch, a plate, a lever or a crystal. */
constexpr bool isControl(Ground ground) {
    return ground == Ground::kSwitch || ground == Ground::kPlate || ground == Ground::kLever ||
           ground == Ground::kCrystal;
}
/** The colour (0 to kKeyColors - 1) of a door or a key; -1 for anything else. */
///@{
constexpr int doorColor(Ground ground) {
    return ground >= Ground::kDoorRed && ground <= Ground::kDoorYellow ? int(ground) - int(Ground::kDoorRed) : -1;
}
constexpr int keyColor(ThingKind kind) {
    return kind >= ThingKind::kKeyRed && kind <= ThingKind::kKeyYellow ? int(kind) - int(ThingKind::kKeyRed) : -1;
}
///@}
/** The thing facing the next way clockwise, if it faces one; a mirror, across the other way. */
Thing turnedThing(Thing thing);
/** The thing as it's first placed: creatures facing right. */
Thing defaultThing(ThingKind kind);

} // namespace reluva::tilepuzzle
