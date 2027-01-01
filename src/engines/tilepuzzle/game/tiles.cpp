// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/tiles.h"

namespace reluva::tilepuzzle {

namespace {

constexpr const char *kMakerHelp =
    "Puts a boulder in front: again once that's gone or, with a switch of its colour, each time it's worked.";
constexpr const char *kSpearHelp =
    "Thrusts out three cells, again and again, and kills. Boulders stop it, and so do switches of its colour.";

// In Ground's order.
constexpr TileInfo kGrounds[] = {
    {'.', nullptr, "Floor", "Plain floor."},
    {':', nullptr, "Flagstones", "Plain floor, with another look."},
    {'#', nullptr, "Stone Wall", "Nothing passes."},
    {'%', nullptr, "Brick Wall", "Nothing passes."},
    {'&', nullptr, "Idol", "Nothing passes."},
    {'!', nullptr, "Torch", "A wall with a flame on it."},
    {'+', nullptr, "Cracked Wall", "Nothing passes, until a powder keg blows it up."},
    {'D', nullptr, "Secret Door", "Looks like the wall around it. Opens for good once you push it."},
    {'i', nullptr, "Invisible Wall", "Looks like floor, until you walk into it."},
    {'W', nullptr, "Fake Wall", "Looks like the wall around it. Only you can walk through."},
    {'d', nullptr, "Dirt", "You dig it away as you go. Nothing else gets through."},
    {'~', nullptr, "Water", "Drowns you. A boulder pushed in makes a stepping stone."},
    {'f', nullptr, "Fire", "Burns you. Creatures won't go in. A boulder pushed in puts it out."},
    {'x', nullptr, "Mine", "Blows up whatever steps on it: you, a creature or a boulder."},
    {'o', nullptr, "Stepping Stone", "Plain floor, where a boulder filled the water."},
    {'z', nullptr, "Brazier", "Plain floor. In a dark level, stepping on it lights everything."},
    {'0', nullptr, "Goal Square", "The exit stays shut until each has a boulder on it."},
    {',', nullptr, "Sand", "You and boulders cross it. Creatures won't."},
    {'=', nullptr, "Ice", "You and boulders slide until something stops you."},
    {'7', nullptr, "Ice Corner", "Ice with a wall on two sides. What slides in slides out of the other side."},
    {'9', nullptr, "Ice Corner", "Ice with a wall on two sides. What slides in slides out of the other side."},
    {'3', nullptr, "Ice Corner", "Ice with a wall on two sides. What slides in slides out of the other side."},
    {'1', nullptr, "Ice Corner", "Ice with a wall on two sides. What slides in slides out of the other side."},
    {'-', nullptr, "Crumbling Floor", "Falls away behind you, and leaves a pit."},
    {'_', nullptr, "Pit", "You fall in. A boulder pushed in fills it."},
    {'^', nullptr, "Rollers Up", "Carry you and boulders along."},
    {'>', nullptr, "Rollers Right", "Carry you and boulders along."},
    {'v', nullptr, "Rollers Down", "Carry you and boulders along."},
    {'<', nullptr, "Rollers Left", "Carry you and boulders along."},
    {'n', nullptr, "One-Way Up", "Can only be entered going up."},
    {')', nullptr, "One-Way Right", "Can only be entered going right."},
    {'u', nullptr, "One-Way Down", "Can only be entered going down."},
    {'(', nullptr, "One-Way Left", "Can only be entered going left."},
    {'r', nullptr, "Red Door", "Opens with a red key, and uses it up."},
    {'b', nullptr, "Blue Door", "Opens with a blue key, and uses it up."},
    {'g', nullptr, "Green Door", "Opens with a green key, and uses it up."},
    {'y', nullptr, "Yellow Door", "Opens with a yellow key, and uses it up."},
    {'$', nullptr, "Gem Gate", "Opens for good once you have its gems. Click it to say how many."},
    {'|', nullptr, "Gate, Shut", "Opens and shuts with the switches and plates of its colour."},
    {'/', nullptr, "Gate, Open", "Starts open. The switches and plates of its colour shut it."},
    {'s', nullptr, "Switch", "Each step on it works its colour: gates, jets, burrows, traps and golems."},
    {'p', nullptr, "Pressure Plate", "While held down, works its colour: gates, jets, burrows, traps and golems."},
    {'t', nullptr, "Teleporter", "Takes you and boulders to the next one of its colour."},
    {'w', nullptr, "Burrow, Shut", "Opens and shuts as a gate does. Put a creature in it to be let out."},
    {'m', nullptr, "Burrow, Open", "Lets out the creature put in it, again and again. Those that go in are gone."},
    {'j', nullptr, "Fire Jets, Off", "Plain floor, until the switches and plates of its colour light it."},
    {'J', nullptr, "Fire Jets, Lit", "Burn you and creatures. The switches and plates of its colour turn it off."},
    {'T', nullptr, "Trap, Set", "Holds what steps in it, until the switches and plates of its colour open it."},
    {'l', nullptr, "Trap, Open", "Plain floor, until the switches and plates of its colour set it."},
    {'e', nullptr, "Lever", "Pull those of a colour in order to work it. Click it to say when its turn is."},
    {'c', nullptr, "Crystal", "While a beam of light is on it, works its colour, as a plate does."},
    {'A', nullptr, "Boulder Maker Up", kMakerHelp},
    {'}', nullptr, "Boulder Maker Right", kMakerHelp},
    {'V', nullptr, "Boulder Maker Down", kMakerHelp},
    {'{', nullptr, "Boulder Maker Left", kMakerHelp},
    {'a', nullptr, "Spear Up", kSpearHelp},
    {'k', nullptr, "Spear Right", kSpearHelp},
    {'h', nullptr, "Spear Down", kSpearHelp},
    {'"', nullptr, "Spear Left", kSpearHelp},
    {'8', nullptr, "Pipe Up", "Water runs from it as far as it can. Walk into the pipe to break it."},
    {'6', nullptr, "Pipe Right", "Water runs from it as far as it can. Walk into the pipe to break it."},
    {'2', nullptr, "Pipe Down", "Water runs from it as far as it can. Walk into the pipe to break it."},
    {'4', nullptr, "Pipe Left", "Water runs from it as far as it can. Walk into the pipe to break it."},
    {'5', nullptr, "Broken Pipe", "Nothing passes. What a pipe leaves once it's broken."},
    {'\'', nullptr, "Lamp Up", "Sends a beam of light up. Mirrors turn it, and crystals want it."},
    {']', nullptr, "Lamp Right", "Sends a beam of light right. Mirrors turn it, and crystals want it."},
    {';', nullptr, "Lamp Down", "Sends a beam of light down. Mirrors turn it, and crystals want it."},
    {'[', nullptr, "Lamp Left", "Sends a beam of light left. Mirrors turn it, and crystals want it."},
    {'?', nullptr, "Sign", "Shows its message while you stand on it: the level's hint, if it has none."},
    {'q', nullptr, "Thief", "Takes all you wear as you pass. Nothing else can pass."},
    {'X', nullptr, "Exit", "Opens once you have the gems. Reach it to win."},
    {'L', nullptr, "Level Door", "In the game's hub: leads to one of its levels. Click it to pick which."},
};
static_assert(std::size(kGrounds) == size_t(Ground::kCount));

// In ThingKind's order.
constexpr TileInfo kThings[] = {
    {'.', nullptr, "Nothing", "Clears what's in the cell."},
    {'@', nullptr, "Player", "Where you start. A level has one."},
    {'*', nullptr, "Gem", "Collect them to open the exit. Creatures can't pass."},
    {'$', nullptr, "Treasure", "Yours to find, or to leave: the exit doesn't ask for it."},
    {'r', nullptr, "Red Key", "Opens one red door. Creatures can't pass it."},
    {'b', nullptr, "Blue Key", "Opens one blue door. Creatures can't pass it."},
    {'g', nullptr, "Green Key", "Opens one green door. Creatures can't pass it."},
    {'y', nullptr, "Yellow Key", "Opens one yellow door. Creatures can't pass it."},
    {'i', nullptr, "Spiked Boots", "With them on, you walk on ice."},
    {'f', nullptr, "Flippers", "With them on, you swim."},
    {'h', nullptr, "Heavy Boots", "With them on, rollers don't carry you."},
    {'a', nullptr, "Fireproof Boots", "With them on, fire doesn't burn you."},
    {'l', nullptr, "Lantern", "With it, you see further in a dark level."},
    {'O', nullptr, "Boulder", "Push it, one at a time. It can't be pulled."},
    {'K', nullptr, "Powder Keg", "Push it as far as it goes, then once more to light it. Stand back!"},
    {'/', nullptr, "Mirror", "Turns a beam of light: one from the left goes up. You push it."},
    {'\\', nullptr, "Mirror", "Turns a beam of light: one from the left goes down. You push it."},
    {0, "spider", "Spider", "Keeps the wall on its left."},
    {0, "scorpion", "Scorpion", "Keeps the wall on its right."},
    {0, "beetle", "Beetle", "Walks straight, and turns back when stopped."},
    {0, "snake", "Snake", "Spits straight ahead when it sees you. Its venom is slow."},
    {0, "statue", "Statue", "Shoots a dart when you cross its sight. Only ice is faster."},
    {0, "mummy", "Mummy", "Comes after you, at half your speed."},
    {0, "golem", "Golem", "Marches while its colour is worked. Else it stands still."},
};
static_assert(std::size(kThings) == size_t(ThingKind::kCount));

} // namespace

const std::array<const char *, kLinkColors> kLinkWords = {"red", "blue", "green", "yellow", "purple", "cyan"};
const std::array<const char *, kLinkColors> kLinkNames = {"Red", "Blue", "Green", "Yellow", "Purple", "Cyan"};

const TileInfo &info(Ground ground) {
    return kGrounds[size_t(ground)];
}

const TileInfo &info(ThingKind kind) {
    return kThings[size_t(kind)];
}

const TileInfo &thinWallInfo() {
    static constexpr TileInfo kInfo = {
        0, nullptr, "Thin Wall",
        "Nothing passes from one cell to the other. Click near a side of a cell, or drag along it."};
    return kInfo;
}

bool groundFromCode(char code, Ground &out) {
    for (size_t i = 0; i < std::size(kGrounds); ++i)
        if (kGrounds[i].code == code) {
            out = Ground(i);
            return true;
        }
    return false;
}

bool thingFromCode(char code, ThingKind &out) {
    for (size_t i = 0; i < std::size(kThings); ++i)
        if (kThings[i].code != 0 && kThings[i].code == code) {
            out = ThingKind(i);
            return true;
        }
    return false;
}

bool creatureFromWord(std::string_view word, ThingKind &out) {
    for (size_t i = 0; i < std::size(kThings); ++i)
        if (kThings[i].word != nullptr && kThings[i].word == word) {
            out = ThingKind(i);
            return true;
        }
    return false;
}

Thing turnedThing(Thing thing) {
    if (isCreature(thing.kind))
        thing.facing = turned(thing.facing, 1);
    else if (isMirror(thing.kind))
        thing.kind = thing.kind == ThingKind::kMirrorRising ? ThingKind::kMirrorFalling : ThingKind::kMirrorRising;
    return thing;
}

Thing defaultThing(ThingKind kind) {
    return {kind, isCreature(kind) ? Direction::kRight : Direction::kNone};
}

} // namespace reluva::tilepuzzle
