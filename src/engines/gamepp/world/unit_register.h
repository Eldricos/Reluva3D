// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/maps.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** What a unit is told on finding others in its way, and what it remembers of getting round them. */
struct Avoiding {
    /** What a unit is at, as the scripts have it. */
    enum : int32_t { kFree, kTurns, kTurnsBack, kHeld, kSlidesLeft, kSlidesRight };
    int32_t status = kFree;
    int32_t wait = 0; ///< Steps until it turns further.
    int32_t aim = 0;  ///< The way it's trying, as an angle.
    int32_t side = 0; ///< 1 or -1.
    bool inWay = false;
    int32_t turn = 0; ///< How far to turn at once, in fifties of an angle; -48 to 48.
    float slower = 1; ///< Its speed is to be this many times what it wants.
};

/**
 * Where a mission's units are, whose side they're on and what each side
 * sees: docs/engines/gamepp/systems/units.md. Units put themselves in it
 * every frame; a frame's first clears the last one's.
 */
class UnitRegister {
public:
    static constexpr int32_t kTeams = 16;
    static constexpr int32_t kNobody = -1; ///< The team of what isn't to be found.

    struct Unit {
        std::array<float, 3> place{};
        uint32_t id = 0; ///< A script object's.
        int32_t team = kNobody;
        float girth = 0;  ///< How near others come before they go round.
        float radius = 0; ///< What distances to it are measured to.
        float speed = 0;
        int32_t yaw = 0;
        int32_t wantedYaw = 0;
        int32_t kind = 0; ///< 1 walks on others' way *(inferred)*, 2 is walked over, 3 stays where it is.
        int32_t priority = 0;
        bool blocked = false; ///< By the ground, so it has to turn.
        int32_t status = Avoiding::kFree;
        int32_t column = 0;
        int32_t row = 0;
        void keep(Snapshot &s) {
            s(place, id, team, girth, radius, speed, yaw, wantedYaw, kind, priority, blocked, status, column, row);
        }
    };
    struct Watcher {
        std::array<float, 3> place{};
        int32_t team = 0;
        float scan = 0;     ///< Cells all round that it senses.
        bool looks = false; ///< It sees what the land's own map says can be seen from there.
        bool jams = false;  ///< Others don't sense what's round it.
        bool last = false;  ///< Its sensing is worked out after what's jammed.
        void keep(Snapshot &s) { s(place, team, scan, looks, jams, last); }
    };
    /** Whose units a search is for, seen from the team that asks. */
    enum class Whose : uint32_t {
        kOwn,
        kAllies,
        kOtherAllies, ///< Allies but its own.
        kNeutral,
        kEnemies,
        kNotAllies,
        kNeutralSeen, ///< These three and the next are only those it sees, or senses.
        kEnemiesSeen,
        kNotAlliesSeen,
        kNeutralSensed,
        kEnemiesSensed,
        kNotAlliesSensed,
    };
    struct Search {
        std::array<float, 3> place{};
        float least = 0;
        float range = 0;
        bool anyTeam = true;
        Whose whose = Whose::kOwn;
        int32_t team = 0;
        std::function<bool(uint32_t id)> matches; ///< Null for any.
    };

    UnitRegister();

    /** Starts afresh, over an area: x and z of its corners. The teams' sides stay as they are. */
    void start(std::array<float, 2> least, std::array<float, 2> most, int32_t columns, int32_t rows, int32_t teams,
               int32_t player, const VisibleMap *map);
    bool started() const { return _columns > 0; }
    /** All but the map, which a load then gives it. */
    void keep(Snapshot &s);
    void setMap(const VisibleMap *map) { _map = map; }
    int32_t player() const { return _player; }
    const std::vector<Unit> &units() const { return _units; }

    /** Puts a unit in for a frame. @return Its number, -1 for one off the area. */
    int32_t add(uint64_t frame, Unit unit);
    Unit *unit(int32_t number);
    /** Puts in for a frame one that sees; what a frame's do is known from the next one on. */
    void add(uint64_t frame, Watcher watcher);

    /** The nearest unit; 0 for none. */
    uint32_t nearest(const Search &search);
    /** All of them, those in the nearest cells first. */
    std::vector<Unit> all(const Search &search);
    bool isOpen(const std::array<float, 3> &place, float radius);
    /** What's in a unit's way, and how to get round it. */
    void avoid(int32_t number, Avoiding &state);

    void setAlly(int32_t of, int32_t team, bool is);
    void setNeutral(int32_t of, int32_t team, bool is);
    /** Whether a team's allies see what it sees. */
    void setShared(int32_t team, bool is);
    bool isAlly(int32_t of, int32_t team) const;
    bool isNeutral(int32_t of, int32_t team) const;

    /** Whether a team sees a place, or something of another team there: its allies' always. */
    ///@{
    bool isSeen(const std::array<float, 3> &place, int32_t of, int32_t by);
    bool isSensed(const std::array<float, 3> &place, int32_t of, int32_t by);
    bool isSensed(const std::array<float, 3> &place, int32_t by);
    ///@}
    /** What the player's team knows of a cell: 0 never seen, 1 seen before, 2 seen now. */
    uint32_t known(int32_t column, int32_t row);
    uint32_t known(const std::array<float, 3> &place);
    int32_t columns() const { return _columns; }
    int32_t rows() const { return _rows; }
    std::array<float, 2> least() const { return _least; }
    std::array<float, 2> most() const { return _most; }

    /** Has what flies near a place in a frame go higher by at least so much. */
    void raise(uint64_t frame, const std::array<float, 3> &place, int32_t by);
    int32_t raised(const std::array<float, 3> &place) const;

private:
    static constexpr uint64_t kNever = std::numeric_limits<uint64_t>::max();
    /** What a team sees, by cell. */
    struct Sight {
        std::vector<uint8_t> seen;
        std::vector<uint8_t> sensed;
        std::vector<uint8_t> ever;
        void keep(Snapshot &s) { s(seen, sensed, ever); }
    };
    struct Ahead {
        const Unit *unit = nullptr;
        float across = 0; ///< To its right, below 0 to its left.
    };

    bool isIn(const std::array<float, 3> &place) const;
    std::array<int32_t, 2> cellOf(const std::array<float, 3> &place) const;
    /** The numbers of the units near a place, by rings of cells from its own out. */
    std::vector<uint32_t> around(const std::array<float, 3> &place, float range, bool firstOnly, int32_t but) const;
    bool isWanted(const Unit &unit, const Search &search);
    /** Runs `does` with each one that fits, and how far off it is. */
    template<typename Does>
    void search(const Search &search, bool firstOnly, Does &&does);
    void look();
    void sense(Sight &sight, const Watcher &watcher, int32_t cells, uint8_t as) const;
    bool isMarked(const std::array<float, 3> &place, int32_t by, bool orSensed);
    size_t cell(int32_t column, int32_t row) const { return size_t(row) * size_t(_columns) + size_t(column); }

    std::array<float, 2> _least{};
    std::array<float, 2> _most{};
    int32_t _columns = 0;
    int32_t _rows = 0;
    int32_t _teams = 0;
    int32_t _player = 0;
    const VisibleMap *_map = nullptr;
    uint64_t _frame = kNever;
    std::vector<Unit> _units;
    std::vector<std::vector<uint32_t>> _cells; ///< The units in each, the last first.
    uint64_t _watchFrame = kNever;
    bool _looked = false;
    std::vector<Watcher> _watchers;
    std::array<Sight, kTeams> _sight;
    std::array<std::array<bool, kTeams>, kTeams> _allies{};
    std::array<std::array<bool, kTeams>, kTeams> _neutral{};
    std::array<std::array<bool, kTeams>, kTeams> _sees{}; ///< Whether the second sees what the first does.
    std::array<bool, kTeams> _shared{};

    static constexpr int32_t kRaised = 48;
    uint64_t _raiseFrame = kNever;
    std::array<int16_t, size_t(kRaised) * kRaised> _raised{};
};

} // namespace reluva::gamepp
