// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/sparkal/formats/miff.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::sparkal {

/**
 * A tile of a scenario's city, by the city's grids: `row` is the file's
 * x, `column` its y (docs/engines/sparkal/games/streets/formats/miff.md).
 */
struct CityTile {
    int row = 0;
    int column = 0;
};

/** One of a scenario's events: what sets it off isn't all known, nor what it does. */
struct ScenarioEvent {
    /** Its number, which other records name it by; several share 999. */
    int32_t number = 0;
    /** Its kind, 0 to 4, which sets how many numbers it has. */
    int32_t kind = 0;
    /** The numbers between its kind and its texts. */
    std::vector<int32_t> fields;
    /** What it says on the screen (with the game's `\c` and `\n` in it), a short name for it, and its sound's file. */
    ///@{
    std::string message;
    std::string label;
    std::string sound;
    ///@}

    /** For kinds 1 and 2, the tiles it covers, from its first corner to its last; their corners ordered. */
    std::optional<std::pair<CityTile, CityTile>> area() const;
};

/**
 * One of the careers' missions, a `.scn` MIFF file of kind `STSC`: the
 * city it's in, where the player starts, its texts, its checkpoints and
 * events. What's given is what's read; the rest of its chunks are in
 * file().
 */
class Scenario {
public:
    /** Reads a scenario file. */
    Error open(const std::filesystem::path &path);
    /** Takes a MIFF file that's a scenario; every event must fit its chunk. */
    Error read(MiffFile file);

    /** Its title, as the careers list it ("01 Qualifier"). */
    std::string name() const { return _file.text("NAME"); }
    /** Its city's file name, in `cities\`. */
    std::string city() const { return _file.text("CITY"); }
    /** Where the player starts. */
    CityTile start() const { return _start; }
    /** What it says before it starts, when it's won, and when it's lost. */
    ///@{
    std::string intro() const { return _file.text("ITXT"); }
    std::string won() const { return _file.text("WTXT"); }
    std::string lost() const { return _file.text("LTXT"); }
    ///@}
    /** Its checkpoints, in order. */
    const std::vector<CityTile> &checkpoints() const { return _checkpoints; }
    const std::vector<ScenarioEvent> &events() const { return _events; }
    /** The file, for its other chunks. */
    const MiffFile &file() const { return _file; }

private:
    MiffFile _file;
    CityTile _start;
    std::vector<CityTile> _checkpoints;
    std::vector<ScenarioEvent> _events;
};

/**
 * A car, a `.car` MIFF file of kind `SCAR`: its plate, its worth and its
 * parts. The parts are named by 24-byte numbers, which nothing on the CD
 * lists; what each is, is still to find.
 */
class CarFile {
public:
    /** Reads a car file. */
    Error open(const std::filesystem::path &path);
    /** Takes a MIFF file that's a car. */
    Error read(MiffFile file);

    /** Its licence plate, which the game also shows as its name. */
    std::string plate() const { return _file.text("LCNP"); }
    /** Its name, where it's given one of its own; most aren't. */
    std::string name() const { return _file.text("NAME"); }
    /** What it's worth, in dollars; its mileage; how much fuel it holds, and has. */
    ///@{
    int32_t value() const { return _file.number("VALC").value_or(0); }
    int32_t mileage() const { return _file.number("MILE").value_or(0); }
    int32_t tank() const { return _file.number("MAXG").value_or(0); }
    int32_t fuel() const { return _file.number("GAS ").value_or(0); }
    ///@}
    /** How many weapons it has on its frame. */
    int weapons() const;
    /** The file, for its other chunks. */
    const MiffFile &file() const { return _file; }

private:
    MiffFile _file;
};

} // namespace reluva::sparkal
