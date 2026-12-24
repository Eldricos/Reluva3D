// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/game/tiles.h"

#include <array>
#include <cstdint>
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
constexpr int kVenomTicks = 4;
///@}
/** The ticks from one of a snake's spits to its next. */
constexpr int kSnakeRestTicks = 90;

/** How a game stands. */
enum class Status { kPlaying, kWon, kDied };
/** What the player died of. */
enum class Death { kNone, kDrowned, kCaught, kVenom, kTime };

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
} // namespace happening

/**
 * The player, a boulder, a creature or a drop of venom. It's in the cell
 * it's going to from the moment it sets off: `left` of `total` ticks to go
 * says where to draw it on the way from (fromX, fromY).
 */
struct Mover {
    ThingKind kind = ThingKind::kNone; // kNone for venom
    Direction facing = Direction::kNone;
    bool gone = false;
    uint8_t left = 0;
    uint8_t total = 1;
    uint8_t rest = 0; // a snake's ticks until it can spit again
    int16_t x = 0;
    int16_t y = 0;
    int16_t fromX = 0;
    int16_t fromY = 0;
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
    /** The last tick's `happening` bits. */
    uint32_t happened() const { return _happened; }
    /** Ticks played, and those left (-1: no limit). */
    ///@{
    int ticks() const { return _ticks; }
    int ticksLeft() const { return _limit == 0 ? -1 : _limit - _ticks; }
    ///@}

    /** The size in cells. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    /** Whether there's a cell there. */
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < _width && y < _height; }
    /** What's in a cell now, which has to be inside; a gate stays as the level has it (gateOpen). */
    ///@{
    Ground ground(int x, int y) const { return _ground[index(x, y)]; }
    ThingKind item(int x, int y) const { return _items[index(x, y)]; }
    ///@}
    /** Whether the gate in that cell is open now. */
    bool gateOpen(int x, int y) const {
        return (ground(x, y) == Ground::kGateOpen) != ((_swapped >> linkColor(x, y) & 1) != 0);
    }
    /** The link colour of a cell's ground (Level::linkColor). */
    int linkColor(int x, int y) const { return _colors[index(x, y)]; }
    /** Whether something rests on that cell, holding a plate down. */
    bool pressed(int x, int y) const;
    /** Whether the player has the gems the exit asks for. */
    bool exitOpen() const { return _gemsLeft <= 0; }
    /** How many more gems the exit asks for (0 or less: open), and the keys held by colour. */
    ///@{
    int gemsLeft() const { return _gemsLeft; }
    int keys(int color) const { return _keys[size_t(color)]; }
    ///@}

    /** Everything that moves; those `gone` aren't there any more. */
    ///@{
    const Mover &player() const { return _player; }
    const std::vector<Mover> &movers() const { return _movers; }
    const std::vector<Mover> &venom() const { return _venom; }
    ///@}

    /** A hash of all that decides what can happen next, but for the time limit: for a search (solver.h). */
    uint64_t hash() const;

private:
    size_t index(int x, int y) const { return size_t(y) * size_t(_width) + size_t(x); }
    // The boulder or creature in a cell, or null.
    Mover *occupant(int x, int y);
    const Mover *occupant(int x, int y) const;
    bool playerAt(int x, int y) const { return _player.x == x && _player.y == y; }

    Direction carried(const Mover &mover) const;
    bool playerCanGo(Direction d) const;
    bool boulderCanGo(const Mover &boulder, Direction d) const;
    bool creatureCanGo(const Mover &creature, Direction d) const;
    bool venomPasses(int x, int y) const;

    void setOff(Mover &mover, Direction d, int ticks);
    void movePlayer(Direction held);
    void playerGoes(Direction d, int ticks);
    void playerArrives();
    void moveBoulder(Mover &boulder);
    void moveCreature(Mover &creature);
    void watch(Mover &snake);
    void moveVenom();
    // Something has stepped on a switch.
    void toggle(size_t cell) { _toggled ^= uint8_t(1 << _colors[cell]); }
    void updateGates();
    void die(Death death);

    int _width;
    int _height;
    std::vector<Ground> _ground;
    std::vector<uint8_t> _colors;
    std::vector<ThingKind> _items;
    std::vector<uint16_t> _occupants; // a mover's index + 1; 0 for none
    std::vector<size_t> _plates;
    std::vector<Mover> _movers;
    std::vector<Mover> _venom;
    Mover _player;
    std::array<int, kKeyColors> _keys{};
    int _gemsLeft = 0;
    int _limit = 0;
    int _ticks = 0;
    uint8_t _toggled = 0; // by the switches, a bit for each link colour
    uint8_t _swapped = 0; // by the switches and the plates together
    Status _status = Status::kPlaying;
    Death _death = Death::kNone;
    uint32_t _happened = 0;
};

} // namespace reluva::tilepuzzle
