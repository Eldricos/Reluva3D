// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/game/medals.h"
#include "engines/tilepuzzle/game/tiles.h"

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

/** The game's clock: World::tick() is called this often each second. */
constexpr int kTicksPerSecond = 60;

/** How many ticks each takes to cross a cell. */
///@{
constexpr int kWalkTicks = 10;
constexpr int kSlideTicks = 5;
constexpr int kSpiderTicks = 14;
constexpr int kBeetleTicks = 10;
constexpr int kMummyTicks = 20;
constexpr int kGolemTicks = 20;
constexpr int kVenomTicks = 4;
constexpr int kDartTicks = 1;
///@}
/** The ticks from one of a snake's spits, or a statue's darts, to its next. */
///@{
constexpr int kSnakeRestTicks = 90;
constexpr int kStatueRestTicks = 30;
///@}
/** The ticks from one creature out of a burrow to the next. */
constexpr int kBurrowTicks = 180;
/** The ticks from lighting a keg to its blast; for one caught in another's; and that a blast is seen. */
///@{
constexpr int kFuseTicks = 90;
constexpr int kChainTicks = 6;
constexpr int kBlastTicks = 24;
///@}

/**
 * A spear comes out of the wall so many cells, taking so many ticks for each, for so many of every cycle's ticks
 * in all; each link colour's so many after the one before.
 */
///@{
constexpr int kSpearReach = 3;
constexpr int kSpearTicks = 6;
constexpr int kSpearOutTicks = 50;
constexpr int kSpearCycleTicks = 120;
constexpr int kSpearApartTicks = kSpearCycleTicks / kLinkColors;
///@}

/** How far the player sees in the dark, in half cells, without a lantern and with one. */
///@{
constexpr int kSight = 5;
constexpr int kLanternSight = 9;
///@}

/** How a game stands. */
enum class Status { kPlaying, kWon, kDied };
/** What the player died of. */
enum class Death { kNone, kDrowned, kBurned, kFell, kCaught, kVenom, kDart, kBlast, kMine, kSpear, kTime };

/** Bits of World::happened(): what the last tick did, for its sounds. */
namespace happening {
constexpr uint32_t kGem = 1 << 0;
constexpr uint32_t kKey = 1 << 1;
constexpr uint32_t kDoor = 1 << 2;
constexpr uint32_t kPush = 1 << 3;
constexpr uint32_t kSplash = 1 << 4;
constexpr uint32_t kGates = 1 << 5;
constexpr uint32_t kExitOpened = 1 << 6;
constexpr uint32_t kSpit = 1 << 7;
constexpr uint32_t kWon = 1 << 8;
constexpr uint32_t kDied = 1 << 9;
constexpr uint32_t kTeleport = 1 << 10;
constexpr uint32_t kCrumble = 1 << 11; // floor falling away, or something falling into a pit
constexpr uint32_t kFuse = 1 << 12;
constexpr uint32_t kBlast = 1 << 13;
constexpr uint32_t kBurn = 1 << 14; // a fire put out by a boulder, or a creature burned
constexpr uint32_t kSnap = 1 << 15; // a trap or a spear that has got something
constexpr uint32_t kDig = 1 << 16;
constexpr uint32_t kTreasure = 1 << 17;
constexpr uint32_t kLight = 1 << 18; // a dark level lit by a brazier
constexpr uint32_t kDart = 1 << 19;
constexpr uint32_t kPlaced = 1 << 20; // a boulder on a goal square
constexpr uint32_t kRobbed = 1 << 21;
constexpr uint32_t kLever = 1 << 22;      // pulled, in its turn
constexpr uint32_t kSprungBack = 1 << 23; // levers, for one out of turn
constexpr uint32_t kPipe = 1 << 24;       // broken
} // namespace happening

/** A blast: a keg's takes in the cells around it, too, a mine's only its own. */
struct Blast {
    int x = 0;
    int y = 0;
    int reach = 1; // how many cells on each side of it
    int left = 0;  // ticks it's still seen
};

/** A spear in its hole in the wall, at (x, y), or out of it: `out` of kSpearTicks for each cell it's in. */
struct Spear {
    int x = 0;
    int y = 0;
    Direction way = Direction::kNone;
    int out = 0;
};

/** What a level door in the game's hub leads to, as far as its player has come: for the eye alone. */
struct LevelDoor {
    bool open = true;
    bool beaten = false;
    Medal medal = Medal::kNone; // the best won there
};

/**
 * The player, a boulder or a keg, a creature or a shot. It's in the cell
 * it's going to from the moment it sets off: `left` of `total` ticks to go
 * says where to draw it on the way from (fromX, fromY).
 */
struct Mover {
    ThingKind kind = ThingKind::kNone; // of a shot, what shot it
    bool isShot = false;               // venom or a dart
    Direction facing = Direction::kNone;
    bool gone = false;
    uint8_t left = 0;
    uint8_t total = 1;
    uint8_t rest = 0; // ticks until a snake or a statue can shoot again, or a lit keg blows up
    int16_t x = 0;
    int16_t y = 0;
    int16_t fromX = 0;
    int16_t fromY = 0;
    uint8_t linkColor = 0; // a golem's
};

/**
 * A level being played. It has no clock, no random numbers and no other
 * input than tick()'s: the same moves always end the same way, which is
 * what lets a level keep its solution as proof that it can be beaten. The
 * rules are in docs/engines/tilepuzzle/systems/rules.md.
 *
 * A copy goes on from where the original was.
 */
class World {
public:
    /** The level at its start; without a player in it, one is put at the top left. */
    explicit World(const Level &level);

    /** Goes on by one tick, the player holding `held`. Does nothing once the game is over. */
    void tick(Direction held);
    /** Whether the next tick takes notice of what's held: the player is standing, and nothing carries them. */
    bool ready() const;

    /** How the game stands, and what ended it. */
    ///@{
    Status status() const { return _status; }
    Death death() const { return _death; }
    ///@}
    /**
     * Works link colours from outside, a bit for each, as switches of theirs
     * would: a hub's chapters open its gates so. The last ones given count.
     */
    void setOpened(uint8_t linkColors);
    /** What's known of a level door; one that nothing was said of is open. */
    ///@{
    void setLevelDoor(int x, int y, const LevelDoor &door);
    LevelDoor levelDoor(int x, int y) const;
    ///@}

    /** The last tick's `happening` bits. */
    uint32_t happened() const { return _happened; }
    /** Ticks played, and those left (-1: no limit). */
    ///@{
    int ticks() const { return _ticks; }
    int ticksLeft() const { return _limit == 0 ? -1 : _limit - _ticks; }
    ///@}

    /** How many cells the player has set off for: what carries them on ice and rollers doesn't count. */
    int moves() const { return _moves; }

    /** The size in cells. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    /** Whether there's a cell there. */
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < _width && y < _height; }
    /** What's in a cell now, which has to be inside; gates, burrows, jets and traps stay as the level has them (gateOpen, burning, holds). */
    ///@{
    Ground ground(int x, int y) const { return _ground[index(x, y)]; }
    ThingKind item(int x, int y) const { return _items[index(x, y)]; }
    ///@}
    /**
     * What a cell's ground is seen as: a secret door or a fake wall as the stone or brick nearest to it, and an
     * invisible wall as the plain floor that is.
     */
    Ground looksLike(int x, int y) const;
    /** How many more gems the gem gate in that cell takes (0 or less: it's open). */
    int gateGemsLeft(int x, int y) const;
    /** Whether the gate or burrow in that cell is open now. */
    bool gateOpen(int x, int y) const {
        const Ground g = ground(x, y);
        if (g == Ground::kGemGate)
            return gateGemsLeft(x, y) <= 0;
        return (g == Ground::kGateOpen || g == Ground::kBurrowOpen) != worked(linkColor(x, y));
    }
    /** Whether there's fire in that cell now, from jets or without. */
    bool burning(int x, int y) const {
        const Ground g = ground(x, y);
        return g == Ground::kFire ||
               (isJets(g) && (g == Ground::kJetsOn) != worked(linkColor(x, y)) && flow(x, y) == Direction::kNone);
    }
    /** The way a pipe's water runs over that cell; kNone for a dry one, and for water that stands. */
    Direction flow(int x, int y) const { return _flow.empty() ? Direction::kNone : _flow[index(x, y)]; }
    /** The sides of a cell, a bit for each Direction, that have a thin wall (Level::thinWalls). */
    uint8_t thinWalls(int x, int y) const { return _thinWalls.empty() ? uint8_t(0) : _thinWalls[index(x, y)]; }
    /** Whether a wall on the edge of a cell, a thin one or an ice corner's, is in the way into (x, y), going `d`. */
    bool walledOff(int x, int y, Direction d) const;
    /** The sides of a cell, a bit for each Direction, that light goes through from its middle: one or more beams. */
    uint8_t beams(int x, int y) const { return _beams.empty() ? uint8_t(0) : _beams[index(x, y)]; }
    /** Whether the crystal in that cell has a beam on it. */
    bool lit(int x, int y) const { return ground(x, y) == Ground::kCrystal && beams(x, y) != 0; }
    /** Whether the lever in that cell is pulled. */
    bool pulled(int x, int y) const;
    /** Whether there's a trap in that cell that lets nothing out now. */
    bool holds(int x, int y) const {
        const Ground g = ground(x, y);
        return isTrap(g) && (g == Ground::kTrapSet) != worked(linkColor(x, y));
    }
    /** Whether switches and plates have a link colour worked now: its gates, jets and traps swapped, its golems awake. */
    bool worked(int linkColor) const { return (_swapped >> linkColor & 1) != 0; }
    /** The link colour of a cell's ground (Level::linkColor). */
    int linkColor(int x, int y) const { return _colors[index(x, y)]; }
    /** Where a teleporter leads (Level::leadsTo). */
    bool leadsTo(int x, int y, int &toX, int &toY) const;
    /** Whether something rests on that cell, holding a plate down. */
    bool pressed(int x, int y) const;
    /** Whether the player has the gems the exit asks for, and every goal square its boulder. */
    bool exitOpen() const { return _gemsLeft <= 0 && _goalsLeft == 0; }
    /** How many more gems the exit asks for (0 or less: enough), and the keys held by colour. */
    ///@{
    int gemsLeft() const { return _gemsLeft; }
    int keys(int color) const { return _keys[size_t(color)]; }
    ///@}
    /** How many goal squares there are, and how many of them have no boulder resting on them. */
    ///@{
    int goals() const { return int(_goals.size()); }
    int goalsLeft() const { return _goalsLeft; }
    ///@}
    /** Whether the player has that on (isWorn). */
    bool wears(ThingKind kind) const { return (_worn >> (int(kind) - int(ThingKind::kSpikedBoots)) & 1) != 0; }

    /** How many treasures the player has found. */
    int treasures() const { return _treasures; }

    /** Whether it's a dark level that hasn't been lit. It's for the eye alone: nothing else in the game goes by it. */
    bool dark() const { return _dark; }
    /** How far the player sees in the dark, in half cells. */
    int sight() const { return wears(ThingKind::kLantern) ? kLanternSight : kSight; }
    /** Whether the player sees a cell now, by their own light; and whether they've ever seen it. */
    ///@{
    bool sees(int x, int y) const;
    bool hasSeen(int x, int y) const { return !_dark || _seen[index(x, y)]; }
    ///@}

    /** Everything that moves; those `gone` aren't there any more. */
    ///@{
    const Mover &player() const { return _player; }
    const std::vector<Mover> &movers() const { return _movers; }
    /** Venom and darts, by the kind of what shot them. */
    const std::vector<Mover> &shots() const { return _shots; }
    ///@}
    /** The spears, in or out. */
    const std::vector<Spear> &spears() const { return _spears; }
    /** Whether a spear is in that cell, out of its hole: it lets nothing in, but for the player, whom it kills. */
    bool speared(int x, int y) const;
    /** The blasts still to be seen; they've done their harm. */
    const std::vector<Blast> &blasts() const { return _blasts; }

    /** How many bytes it takes, or a copy of it. */
    size_t size() const;
    /** A hash of all that decides what can happen next, but for the time limit: for a search (solver.h). */
    uint64_t hash() const;

private:
    size_t index(int x, int y) const { return size_t(y) * size_t(_width) + size_t(x); }
    struct Lever {
        size_t cell = 0;
        int turn = 1;
        bool isPulled = false;
    };

    // A burrow with a creature to let out.
    struct Burrow {
        size_t cell = 0;
        Thing creature;
        uint8_t wait = 0; // ticks until the next one
    };

    // Puts what comes out of the wall in a cell into the game, going the way it faces.
    Mover &letOut(const Mover &made, int ticks);

    // A statue, or a golem at rest: it harms nobody who walks into it, and stops them.
    bool isAtRest(const Mover &m) const {
        return m.kind == ThingKind::kStatue || (m.kind == ThingKind::kGolem && m.left == 0 && !worked(m.linkColor));
    }
    static Death deathBy(const Mover &shot) { return shot.kind == ThingKind::kStatue ? Death::kDart : Death::kVenom; }
    // The boulder or creature in a cell, or null.
    Mover *occupant(int x, int y);
    const Mover *occupant(int x, int y) const;
    bool playerAt(int x, int y) const { return _player.x == x && _player.y == y; }

    Direction carried(const Mover &mover) const;
    bool playerCanGo(Direction d) const;
    bool boulderCanGo(const Mover &boulder, Direction d) const;
    bool creatureCanGo(const Mover &creature, Direction d) const;
    bool shotPasses(int x, int y, Direction d) const;
    // Whether the ground lets a shot on into (x, y), whoever is there.
    bool isClear(int x, int y, Direction d) const;

    void setOff(Mover &mover, Direction d, int ticks);
    void movePlayer(Direction held);
    void playerGoes(Direction d, int ticks);
    void playerArrives();
    void pickUp();
    // Remembers what the player sees in the dark from where they are.
    void look();
    // The player has walked into what's there.
    void touch(int x, int y);
    // The nearest of the two up, right, down or left of a cell; `first` if there's neither.
    Ground nearest(int x, int y, Ground first, Ground second) const;
    void teleportPlayer();
    // Kegs and mirrors, too.
    void moveBoulder(Mover &boulder);
    void boulderArrives(Mover &boulder);
    void light(Mover &keg);
    void blowUp(Mover &keg);
    void setOffMine(int x, int y);
    void remove(Mover &mover);
    void moveCreature(Mover &creature);
    void watch(Mover &shooter);
    void moveShots();
    // Something has stepped on a switch.
    void toggle(size_t cell) {
        _toggled ^= uint8_t(1 << _colors[cell]);
        _prompted |= uint8_t(1 << _colors[cell]);
    }
    void pull(size_t cell);
    void breakPipe(size_t cell);
    void updateBeams();
    void updateGates();
    void updateGoals();
    void updateFlow();
    // What running water does to whatever rests in it.
    void washAway();
    void updateBurrows();
    void updateMakers();
    void updateSpears();
    // Whether the spear gets into (x, y), the next cell on its way.
    bool spearPasses(const Spear &spear, int x, int y) const;
    // What fire does to whatever rests in it.
    void burn();
    void die(Death death);

    int _width;
    int _height;
    std::vector<Ground> _ground;
    std::vector<uint8_t> _colors;
    std::vector<ThingKind> _items;
    std::vector<uint8_t> _thinWalls;  // of each cell, if there are any
    std::vector<uint16_t> _occupants; // a mover's index + 1; 0 for none
    std::vector<size_t> _plates;
    std::vector<size_t> _goals;
    std::vector<size_t> _lamps;
    std::vector<size_t> _crystals;
    std::vector<size_t> _pipes; // not the broken
    std::vector<Lever> _levers;
    std::vector<uint8_t> _beams;                           // of each cell, if there are lamps
    std::vector<Direction> _flow;                          // of each cell, if there are pipes
    std::vector<std::pair<size_t, size_t>> _teleports;     // each teleporter's cell, and that it leads to
    std::vector<std::pair<size_t, int>> _gemGates;         // by cell, the _gemsLeft each opens at
    std::vector<std::pair<size_t, LevelDoor>> _levelDoors; // by cell
    std::vector<std::pair<size_t, Ground>> _disguises;     // of each hidden ground, by cell
    std::vector<bool> _seen;                               // of each cell, in a dark level
    std::vector<Burrow> _burrows;
    std::vector<size_t> _makers;
    std::vector<Spear> _spears;
    std::vector<Mover> _movers;
    std::vector<Mover> _shots;
    std::vector<Blast> _blasts;
    Mover _player;
    std::array<int, kKeyColors> _keys{};
    bool _isPulling = false; // was held against a lever in the last tick, which pulls it only once
    uint8_t _worn = 0;       // a bit for each, from kSpikedBoots
    int _gemsLeft = 0;
    int _goalsLeft = 0;
    int _treasures = 0;
    bool _dark = false;
    int _limit = 0;
    int _ticks = 0;
    int _moves = 0;
    uint8_t _toggled = 0;  // by the switches, a bit for each link colour
    uint8_t _levered = 0;  // whose levers are all pulled
    uint8_t _opened = 0;   // from outside
    uint8_t _swapped = 0;  // by all of them together
    uint8_t _held = 0;     // by plates and crystals
    uint8_t _prompted = 0; // whose makers are to give a boulder, in this tick
    uint8_t _prompts = 0;  // whose makers wait for it: those with something that works them
    Status _status = Status::kPlaying;
    Death _death = Death::kNone;
    uint32_t _happened = 0;
};

} // namespace reluva::tilepuzzle
