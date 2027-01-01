// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/strata/game/world.h"
#include "engines/strata/project.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva::strata {

class TextureSet;
class ThingCatalog;

/** The file name ending of a recording, a demo. */
constexpr const char *kRecordingExtension = ".sdem";
/** The folder of a project's demos, which its title plays (docs/engines/strata/formats/recordings.md). */
constexpr const char *kDemosFolder = "demos";

/** Cheats chosen before a tick, as bits of RecordedTick::cheats. */
namespace cheat {
constexpr uint8_t kGod = 1 << 0;    // turned on or off
constexpr uint8_t kNoclip = 1 << 1; // turned on or off
constexpr uint8_t kGiveAll = 1 << 2;
constexpr uint8_t kKillAll = 1 << 3;
constexpr uint8_t kReveal = 1 << 4;
constexpr uint8_t kAll = (1 << 5) - 1;
} // namespace cheat

/**
 * What a recording starts from: a map as the game started it, or, with
 * `start`, the world as it was when recording began.
 */
struct RecordingHeader {
    std::string project; // its title
    std::string map;
    uint32_t content = 0; // contentChecksum() of the map and things.ini as recorded
    int skill = kStandard;
    uint32_t seed = 1;   // the World's first; restarts take recordingSeed()'s
    Inventory inventory; // the first player's
    bool autoaim = true;
    GameRules rules;                // from version 4; one player's before
    std::vector<Inventory> others;  // players 2 on, one each
    std::vector<std::string> names; // a network game's players, none for others
    std::vector<uint8_t> start;     // worldBytes() as recording began, a network game's; none: the map's start
    uint32_t startVersion = 0;      // the save version `start` was made in
};

/** One tick of a recording. */
struct RecordedTick {
    TickInput input; // the first player's
    uint8_t cheats = 0;
    std::vector<TickInput> others; // players 2 on, one each

    /** Every player's input, the first's first. */
    std::vector<TickInput> inputs() const;
};

/** A map played, as World::tick was given it: a demo. */
struct Recording {
    RecordingHeader header;
    std::vector<RecordedTick> ticks;
};

/** Writes `recording` to `file`, replacing it. */
Error writeRecording(const std::filesystem::path &file, const Recording &recording);
/** Reads a recording, refusing one that's damaged or of a version this doesn't read. */
Error readRecording(const std::filesystem::path &file, Recording &out);

/**
 * A check of what a recording's play depends on but doesn't keep: the
 * bytes of the map's file and of the project's things.ini. Not a guard
 * against anyone, only against playing a demo of a map since changed.
 */
uint32_t contentChecksum(const Project &project, const std::string &map);

/** The seed of the World for a recording's `start`th start of its map: 0 the first, then each restart after death. */
uint32_t recordingSeed(uint32_t seed, int start);

/** Does what `cheats` says to `world`, as the Cheats menu does. */
void applyCheats(World &world, uint8_t cheats);

/**
 * Records a map's play, or plays a recording back, through World::tick:
 * making the map's Level and World in what it's given, and making them
 * again for each restart after death, as the game does.
 */
class RecordingRun {
public:
    RecordingRun(const Project &project, TextureSet &textures, const ThingCatalog &things,
                 std::unique_ptr<Level> &level, std::unique_ptr<World> &world);

    /** Starts the map as `header` says, recording from there. */
    Error record(const RecordingHeader &header);
    /**
     * Records from the world as it is, kept in the header, not starting
     * the map again: a network game's, which every machine would have to.
     */
    void recordFromHere(const RecordingHeader &header);
    /**
     * Starts playing `recording`.
     * @return Why it can't: another project's, its map gone or changed since.
     */
    Error play(Recording recording);

    /**
     * Recording: ticks the world with `inputs`, every player's, keeping
     * them and the cheats chosen since the last tick, which the caller
     * has already done.
     */
    void tick(const std::vector<TickInput> &inputs, uint8_t cheats);
    /** Recording one player's game: tick() with the first player's input. */
    void tick(const TickInput &in, uint8_t cheats) { tick(std::vector<TickInput>{in}, cheats); }
    /**
     * Playing: the next tick of the recording, its cheats done first.
     * @return false, playing nothing, once it's over: its ticks run out, or the map ended.
     */
    bool step();

    bool playing() const { return _playing; }
    const Recording &recording() const { return _recording; }
    /** The ticks played or recorded. */
    size_t at() const { return _at; }
    /** How many times the map has been started: 1, then one more each restart after death. */
    int starts() const { return _starts; }

private:
    Error startMap();
    void afterTick();

    const Project &_project;
    TextureSet &_textures;
    const ThingCatalog &_things;
    std::unique_ptr<Level> &_level;
    std::unique_ptr<World> &_world;
    Recording _recording;
    bool _playing = false;
    size_t _at = 0;
    int _starts = 0;
};

} // namespace reluva::strata
