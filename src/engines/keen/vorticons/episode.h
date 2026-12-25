// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What sets each of episodes 1 to 3 apart from the others.

#include "common/types.h"
#include "engines/keen/vorticons/words.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

namespace reluva::keen::vorticons {

class Overworld;
class Title;
class World;
struct Data;
struct Game;
struct Progress;

/** The pictures that an episode doesn't have where the others do. */
struct Pictures {
    int gameOver;
    int an;
    int presentation;
    int publisher;
    int ofA;
    int product;
    int makers;
    int last; ///< How many it has to have, less one.
};

/** A piece of the status window's words: at a column, or, below 0, that many after the piece before it. */
struct StatusPart {
    uint16_t at;
    int column;
};

/** The status window. */
struct Status {
    int height;
    int mostKeens; ///< That it draws, however many there are.
    std::span<const StatusPart> parts;
};

/** One of the episodes: its own parts, and what the shared ones ask of it. */
class Episode {
public:
    virtual ~Episode() = default;

    /** Where its words are. */
    virtual const Words &words() const = 0;
    /** Where the pictures are that the others have elsewhere. */
    virtual const Pictures &pictures() const = 0;
    /** The last of the sprites, and of the tiles, that it uses: episode 3's table has more tiles than are drawn. */
    ///@{
    virtual size_t lastSprite() const = 0;
    virtual size_t lastTile() const = 0;
    ///@}

    /** Gives a new player what the episode starts with, besides lives. */
    virtual void equip(Progress &progress) const = 0;

    /** One of its levels, to be played. */
    virtual std::unique_ptr<World> level(Game &game, int number) const = 0;
    /** Its map, which plays the levels. */
    virtual std::unique_ptr<Overworld> map(Game &game) const = 0;
    /** Its title and menu. */
    virtual std::unique_ptr<Title> title(Game &game) const = 0;

    /** The status window, and what's drawn in it from its first letter's place besides scores and Keens. */
    ///@{
    virtual const Status &status() const = 0;
    virtual void drawStatus(Game &game, int left, int top) const = 0;
    ///@}
    /** What the window for a new high score shows besides that, from its first letter's place. */
    virtual void drawFeats(Game &game, int left, int top) const = 0;
};

/** One by its number, 1 to 3. */
const Episode &episodeOf(int number);

/** Whether an episode's data has all that it draws and plays: it finds things by their numbers. */
Error check(const Data &data);

/** Runs a game's episode until the player leaves, which throws GameLeft; from saved game `slot`, if there's one. */
[[noreturn]] void play(Game &game, std::optional<char> slot);

} // namespace reluva::keen::vorticons
