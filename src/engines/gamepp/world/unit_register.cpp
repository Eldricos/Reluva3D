// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/world/unit_register.h"

#include "engines/gamepp/script/angles.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr float kSlack = 0.1f; // a search goes this much further than it's asked to
constexpr int kMoreRings = 3;  // of cells, than the range has

// Kinds of units, as far as going round them goes.
enum : int32_t { kWalks = 1, kWalkedOver = 2, kStays = 3 };

constexpr double kDegreesAnAngle = 360.0 / 65536;

/** Whether two ways are within 15 degrees of each other. */
bool isAlike(int32_t a, int32_t b) {
    constexpr double kNear = 15;
    const double degrees = std::fmod(std::fabs(double(b - a) * kDegreesAnAngle), 360.0);
    return degrees < kNear || degrees > 360 - kNear;
}

/** From one angle to another the short way. */
int32_t between(int32_t from, int32_t to) {
    return int16_t(uint16_t(to) - uint16_t(from));
}

int32_t cellAt(float from, float least, float size) {
    const float cells = (from - least) / size;
    return int32_t(cells);
}

} // namespace

void UnitRegister::start(std::array<float, 2> least, std::array<float, 2> most, int32_t columns, int32_t rows,
                         int32_t teams, int32_t player, const VisibleMap *map) {
    const bool hasArea = columns > 0 && rows > 0 && most[0] > least[0] && most[1] > least[1];
    constexpr int32_t kMostCells = 1024;
    // What's been seen stays, if the area is the same size (0x6ab650).
    const bool isSame = hasArea && columns == _columns && rows == _rows;
    _least = least;
    _most = most;
    _columns = hasArea ? std::min(columns, kMostCells) : 0;
    _rows = hasArea ? std::min(rows, kMostCells) : 0;
    _teams = std::clamp(teams, 0, kTeams);
    _player = player;
    _map = map;
    _frame = _watchFrame = _raiseFrame = kNever;
    _looked = false;
    _units.clear();
    _watchers.clear();
    _raised = {};
    const size_t cells = size_t(_columns) * size_t(_rows);
    _cells.assign(cells, {});
    for (Sight &s : _sight) {
        s.seen.assign(cells, 0);
        s.sensed.assign(cells, 0);
        if (!isSame)
            s.ever.assign(cells, 0);
    }
    _shared.fill(true);
    for (size_t i = 0; i < size_t(kTeams); ++i) {
        _allies[i].fill(false);
        _neutral[i].fill(false);
        _sees[i].fill(false);
        _allies[i][i] = _sees[i][i] = true;
    }
}

bool UnitRegister::isIn(const std::array<float, 3> &place) const {
    return started() && place[0] >= _least[0] && place[0] < _most[0] && place[2] >= _least[1] && place[2] < _most[1];
}

std::array<int32_t, 2> UnitRegister::cellOf(const std::array<float, 3> &place) const {
    // Far enough off to be off the area, and near enough to be a whole number.
    static constexpr float kFar = 1e6f;
    const auto of = [](float at, float least, float most, int32_t cells) {
        return cellAt(std::clamp(at, -kFar, kFar), least, (most - least) / float(cells));
    };
    return {of(place[0], _least[0], _most[0], _columns), of(place[2], _least[1], _most[1], _rows)};
}

// By 0x6a2530.
int32_t UnitRegister::add(uint64_t frame, Unit unit) {
    if (!started())
        return -1;
    if (_frame != frame) {
        _frame = frame;
        for (const Unit &u : _units)
            _cells[cell(u.column, u.row)].clear();
        _units.clear();
    }
    if (!isIn(unit.place))
        return -1;
    const auto [column, row] = cellOf(unit.place);
    unit.column = std::min(column, _columns - 1);
    unit.row = std::min(row, _rows - 1);
    const auto number = uint32_t(_units.size());
    std::vector<uint32_t> &there = _cells[cell(unit.column, unit.row)];
    there.insert(there.begin(), number);
    _units.push_back(unit);
    return int32_t(number);
}

UnitRegister::Unit *UnitRegister::unit(int32_t number) {
    return number >= 0 && size_t(number) < _units.size() ? &_units[size_t(number)] : nullptr;
}

// By 0x6a2d40. Where a ring goes off the area, its rows above and below miss
// the cells along the edge.
std::vector<uint32_t> UnitRegister::around(const std::array<float, 3> &place, float range, bool firstOnly,
                                           int32_t but) const {
    std::vector<uint32_t> out;
    if (!started() || _units.empty())
        return out;
    const float size = std::max((_most[0] - _least[0]) / float(_columns), (_most[1] - _least[1]) / float(_rows));
    const auto [column, row] = cellOf(place);
    int32_t rings = std::min(int32_t((std::max(range, 0.0f) + size - 1) / size), _columns + _rows) + kMoreRings;
    const auto take = [&](int32_t c, int32_t r) {
        const std::vector<uint32_t> &there = _cells[cell(c, r)];
        out.insert(out.end(), there.begin(), there.end());
        return !there.empty() && int32_t(there.front()) != but;
    };
    const auto isColumn = [this](int32_t c) { return c >= 0 && c < _columns; };
    const auto isRow = [this](int32_t r) { return r >= 0 && r < _rows; };
    if (isColumn(column) && isRow(row) && take(column, row) && firstOnly)
        rings = 1;
    for (int32_t ring = 1; rings > 0; ++ring, --rings) {
        const auto also = [&](int32_t c, int32_t r) {
            if (!_cells[cell(c, r)].empty() && firstOnly)
                rings = std::min(rings, 2); // one more
            take(c, r);
        };
        const int32_t left = column - ring;
        const int32_t right = column + ring;
        const int32_t top = row - ring;
        const int32_t bottom = row + ring;
        for (int32_t r = std::max(top, 0); r <= std::min(bottom, _rows - 1); ++r) {
            if (isColumn(left))
                also(left, r);
            if (isColumn(right))
                also(right, r);
        }
        for (int32_t c = std::max(left, 0) + 1; c < std::min(right, _columns - 1); ++c) {
            if (isRow(top))
                also(c, top);
            if (isRow(bottom))
                also(c, bottom);
        }
    }
    return out;
}

// By 0x6a6ab0.
bool UnitRegister::isWanted(const Unit &unit, const Search &search) {
    if (unit.team == kNobody)
        return false;
    if (search.anyTeam)
        return true;
    const int32_t by = search.team;
    const bool ally = isAlly(unit.team, by);
    const bool neutral = isNeutral(unit.team, by);
    const auto seen = [&] { return isSeen(unit.place, unit.team, by); };
    const auto sensed = [&] { return isSensed(unit.place, unit.team, by); };
    switch (search.whose) {
    case Whose::kOwn:
        return unit.team == by;
    case Whose::kAllies:
        return ally;
    case Whose::kOtherAllies:
        return ally && unit.team != by;
    case Whose::kNeutral:
        return neutral;
    case Whose::kEnemies:
        return !ally && !neutral;
    case Whose::kNotAllies:
        return !ally;
    case Whose::kNeutralSeen:
        return neutral && seen();
    case Whose::kEnemiesSeen:
        return !ally && !neutral && seen();
    case Whose::kNotAlliesSeen:
        return !ally && seen();
    case Whose::kNeutralSensed:
        return neutral && sensed();
    case Whose::kEnemiesSensed:
        return !ally && !neutral && sensed();
    case Whose::kNotAlliesSensed:
        return !ally && sensed();
    }
    return false;
}

template<typename Does>
void UnitRegister::search(const Search &search, bool firstOnly, Does &&does) {
    for (const uint32_t number : around(search.place, search.range, firstOnly, -1)) {
        const Unit &u = _units[number];
        const float dx = search.place[0] - u.place[0];
        const float dz = search.place[2] - u.place[2];
        const float distance = std::max(std::sqrt(dx * dx + dz * dz) - u.radius, 0.0f);
        if (distance >= search.least && isWanted(u, search))
            does(u, distance);
    }
}

uint32_t UnitRegister::nearest(const Search &what) {
    float best = what.range + kSlack;
    uint32_t found = 0;
    const bool any = what.anyTeam && !what.matches;
    search(what, any, [&](const Unit &u, float distance) {
        if (distance < best && (!what.matches || what.matches(u.id))) {
            best = distance;
            found = u.id;
        }
    });
    return found;
}

std::vector<UnitRegister::Unit> UnitRegister::all(const Search &what) {
    std::vector<Unit> out;
    search(what, false, [&](const Unit &u, float distance) {
        if (distance < what.range + kSlack && (!what.matches || what.matches(u.id)))
            out.push_back(u);
    });
    return out;
}

bool UnitRegister::isOpen(const std::array<float, 3> &place, float radius) {
    for (const uint32_t number : around(place, radius, false, -1)) {
        const Unit &u = _units[number];
        const float dx = place[0] - u.place[0];
        const float dz = place[2] - u.place[2];
        const float apart = radius + u.radius;
        if (u.team != kNobody && apart * apart > dx * dx + dz * dz)
            return false;
    }
    return true;
}

// By 0x6a39d0 and 0x6a4010.
void UnitRegister::avoid(int32_t number, Avoiding &state) {
    constexpr float kRange = 10; // how far ahead it looks, by Move Frame (0x576331)
    constexpr size_t kMostAhead = 64;
    constexpr int32_t kMostTurn = 24;
    constexpr int32_t kMostTurnBack = 48;
    constexpr int32_t kFirstAside = 0x1000; // an angle: 22.5 degrees
    constexpr int32_t kNextAside = 0x800;
    constexpr int32_t kSteps = 4;
    constexpr int32_t kFarAside = 0x6800;
    state.slower = 1;
    state.turn = 0;
    state.inWay = false;
    const Unit *self = unit(number);
    if (!self || self->speed == 0)
        return;
    const auto isPast = [](const Unit &a, const Unit &b) {
        return (a.kind == kWalks && b.kind == kWalkedOver) ||
               (a.status == Avoiding::kSlidesRight) != (b.status == Avoiding::kSlidesRight);
    };
    const float reach = self->radius;
    std::vector<Ahead> ahead;
    float nearest = 1e6f;     // 0x497423f0
    bool wantedTaken = false; // the way it wants to go is
    for (const uint32_t n : around(self->place, kRange, true, number)) {
        const Unit &other = _units[n];
        if (&other == self || isPast(*self, other))
            continue;
        const float dx = other.place[0] - self->place[0];
        const float dz = other.place[2] - self->place[2];
        const auto along = [&](int32_t yaw) { return dz * cosineOf(yaw) + dx * sineOf(yaw); };
        const auto across = [&](int32_t yaw) { return dx * cosineOf(yaw) - dz * sineOf(yaw); };
        const float far = along(self->yaw);
        const float side = across(self->yaw);
        if (far >= 0 && reach + kRange > far - other.girth && side + other.girth >= -reach &&
            side - other.girth < reach && ahead.size() < kMostAhead) {
            // One on its way elsewhere will be gone by then.
            const bool leaves = other.kind != kStays && !isAlike(self->yaw, other.yaw) && reach * 4 <= far;
            if (!leaves) {
                const float distance = std::max(far - other.girth, 0.0f);
                ahead.push_back({&other, side});
                nearest = std::min(nearest, distance);
                state.inWay = true;
            }
        }
        const float then = along(self->wantedYaw);
        const float thenSide = across(self->wantedYaw);
        const float half = other.girth * 0.5f;
        if (then >= -reach && reach + kRange > then - other.girth && half + thenSide >= -reach &&
            thenSide - half < reach)
            wantedTaken = true;
    }
    const int32_t wanted = between(self->yaw, self->wantedYaw);
    if (!wantedTaken && !self->blocked) {
        if (isAlike(self->yaw, self->wantedYaw)) {
            state.status = Avoiding::kFree;
        } else if (state.inWay) {
            state.slower = 0.25f;
            state.turn = std::clamp(wanted, -kMostTurnBack, kMostTurnBack);
            state.wait = 0;
            state.aim = self->wantedYaw;
        }
        return;
    }
    const auto towardsAim = [&] { state.turn = std::clamp(between(self->yaw, state.aim), -kMostTurn, kMostTurn); };
    if (state.inWay) {
        const Ahead &a = ahead.front();
        // The other has to give way.
        const bool first = a.unit->speed != 0 && (a.unit->priority > self->priority ||
                                                  (a.unit->priority == self->priority && a.unit->id < self->id));
        const int32_t away = a.across < 0 ? 1 : -1;
        int32_t turn = 0;
        if (reach * 2 >= nearest) {
            state.slower = first ? 0.0f : 0.6f;
            turn = first ? 0 : 24 * away;
        } else if (reach * 6 >= nearest) {
            state.slower = first ? 0.2f : 0.8f;
            turn = (first ? 2 : 16) * away;
        } else {
            state.slower = first ? 0.6f : 1.0f;
            turn = (first ? 3 : 16) * away;
        }
        if (state.slower == 0) {
            state = {Avoiding::kFree, 0, self->wantedYaw, 0, true, 0, 0};
            towardsAim();
        } else {
            if (turn && state.status == Avoiding::kFree) {
                state.status = Avoiding::kTurns;
                state.side = turn > 0 ? 1 : -1;
                state.aim = int16_t(self->yaw + kFirstAside * state.side);
                state.wait = kSteps;
            } else if (turn && (state.status == Avoiding::kTurns || state.status == Avoiding::kTurnsBack)) {
                if (--state.wait <= 0) {
                    state.aim += state.side * kNextAside;
                    state.wait = kSteps;
                }
                if (state.status == Avoiding::kTurns && std::abs(between(self->wantedYaw, state.aim)) >= kFarAside) {
                    state.status = Avoiding::kTurnsBack;
                    state.side = -state.side;
                }
            }
            towardsAim();
        }
    } else if (state.status != Avoiding::kFree) {
        if (state.wait > 0) {
            --state.wait;
            state.inWay = true;
        } else {
            constexpr int32_t kBack = 0x400;
            constexpr int32_t kNearAim = 0x80;
            constexpr int32_t kNearWanted = 0x100;
            const int32_t step = std::clamp(between(state.aim, self->wantedYaw), -kBack, kBack);
            state.aim += step;
            if (std::abs(step) <= kNearAim && std::abs(wanted) <= kNearWanted && !self->blocked)
                state.status = Avoiding::kFree;
            else
                state.inWay = true;
        }
        if (state.inWay)
            towardsAim();
    }
    if (!state.turn && self->blocked) {
        state.turn = state.status == Avoiding::kSlidesLeft ? -16 : 16;
        state.inWay = true;
    }
}

void UnitRegister::setAlly(int32_t of, int32_t team, bool is) {
    if (of >= 0 && of < kTeams && team >= 0 && team < kTeams)
        _allies[size_t(of)][size_t(team)] = is;
}
void UnitRegister::setNeutral(int32_t of, int32_t team, bool is) {
    if (of >= 0 && of < kTeams && team >= 0 && team < kTeams)
        _neutral[size_t(of)][size_t(team)] = is;
}
void UnitRegister::setShared(int32_t team, bool is) {
    if (team >= 0 && team < kTeams)
        _shared[size_t(team)] = is;
}
bool UnitRegister::isAlly(int32_t of, int32_t team) const {
    return of >= 0 && of < kTeams && team >= 0 && team < kTeams && _allies[size_t(of)][size_t(team)];
}
bool UnitRegister::isNeutral(int32_t of, int32_t team) const {
    return of >= 0 && of < kTeams && team >= 0 && team < kTeams && _neutral[size_t(of)][size_t(team)];
}

// By 0x6ab8d0.
void UnitRegister::add(uint64_t frame, Watcher watcher) {
    if (!started() || watcher.team < 0 || watcher.team >= _teams)
        return;
    if (_watchFrame != frame) {
        look();
        _looked = true;
        _watchers.clear();
        _watchFrame = frame;
    }
    if (isIn(watcher.place))
        _watchers.push_back(watcher);
}

void UnitRegister::sense(Sight &sight, const Watcher &watcher, int32_t cells, uint8_t as) const {
    constexpr int32_t kMost = 32;
    if (cells < 0 || cells >= kMost)
        return;
    const auto [column, row] = cellOf(watcher.place);
    for (int32_t down = -cells; down <= cells; ++down) {
        if (row + down < 0 || row + down >= _rows)
            continue;
        int32_t half = cells;
        while (half > 0 && half * half + down * down > cells * cells)
            --half;
        for (int32_t c = std::max(column - half, 0); c <= std::min(column + half, _columns - 1); ++c)
            sight.sensed[cell(c, row + down)] = as;
    }
}

// By 0x6abdc0.
void UnitRegister::look() {
    constexpr float kLess = 0.01f;
    constexpr float kMore = 0.99f;
    const auto teams = size_t(_teams);
    for (size_t i = 0; i < size_t(kTeams); ++i)
        for (size_t k = 0; k < size_t(kTeams); ++k)
            _sees[i][k] = i == k || (_shared[i] && _allies[i][k] && _allies[k][i]);
    for (size_t t = 0; t < teams; ++t) {
        std::ranges::fill(_sight[t].seen, uint8_t(0));
        std::ranges::fill(_sight[t].sensed, uint8_t(0));
    }
    const auto senseAll = [&](bool last) {
        for (const Watcher &w : _watchers)
            for (size_t t = 0; t < teams; ++t)
                if (w.scan > 0 && w.last == last && _sees[size_t(w.team)][t])
                    sense(_sight[t], w, int32_t(w.scan - kLess), 1);
    };
    senseAll(false);
    for (const Watcher &w : _watchers)
        for (size_t t = 0; t < teams; ++t)
            if (w.jams && !_sees[size_t(w.team)][t])
                sense(_sight[t], w, int32_t(w.scan + kMore), 0);
    senseAll(true);
    for (const Watcher &w : _watchers) {
        if (!w.looks || !_map)
            continue;
        const auto [column, row] = cellOf(w.place);
        if (column < 0 || row < 0 || column >= int32_t(_map->width) || row >= int32_t(_map->depth))
            continue;
        const auto half = int32_t(_map->size / 2);
        for (const VisibleMap::Run &run : _map->view(uint32_t(row) * _map->width + uint32_t(column))) {
            const int32_t r = row - half + run.row;
            const int32_t first = column - half + run.first;
            if (r < 0 || r >= _rows)
                continue;
            for (int32_t c = std::max(first, 0); c < std::min(first + run.count, _columns); ++c)
                for (size_t t = 0; t < teams; ++t)
                    if (_sees[size_t(w.team)][t])
                        _sight[t].seen[cell(c, r)] = 1;
        }
    }
    for (size_t t = 0; t < teams; ++t)
        for (size_t i = 0; i < _sight[t].ever.size(); ++i)
            _sight[t].ever[i] |= _sight[t].seen[i] | _sight[t].sensed[i];
}

bool UnitRegister::isMarked(const std::array<float, 3> &place, int32_t by, bool orSensed) {
    if (!started() || by < 0 || by >= _teams)
        return false;
    if (!_looked) {
        look();
        _looked = true;
    }
    if (!isIn(place))
        return false;
    const auto [column, row] = cellOf(place);
    const size_t at = cell(std::min(column, _columns - 1), std::min(row, _rows - 1));
    const Sight &s = _sight[size_t(by)];
    return s.seen[at] || (orSensed && s.sensed[at]);
}

bool UnitRegister::isSeen(const std::array<float, 3> &place, int32_t of, int32_t by) {
    if (of >= 0 && of < kTeams && by >= 0 && by < kTeams && _sees[size_t(of)][size_t(by)])
        return true;
    return isMarked(place, by, false);
}
bool UnitRegister::isSensed(const std::array<float, 3> &place, int32_t of, int32_t by) {
    if (of >= 0 && of < kTeams && by >= 0 && by < kTeams && _sees[size_t(of)][size_t(by)])
        return true;
    return isMarked(place, by, true);
}
bool UnitRegister::isSensed(const std::array<float, 3> &place, int32_t by) {
    return isMarked(place, by, true);
}

uint32_t UnitRegister::known(int32_t column, int32_t row) {
    if (column < 0 || row < 0 || column >= _columns || row >= _rows || _player < 0 || _player >= kTeams)
        return 0;
    const Sight &s = _sight[size_t(_player)];
    const size_t at = cell(column, row);
    return s.seen[at] || s.sensed[at] ? 2 : s.ever[at] ? 1 : 0;
}

uint32_t UnitRegister::known(const std::array<float, 3> &place) {
    if (!isIn(place))
        return 0;
    const auto [column, row] = cellOf(place);
    return known(column, row);
}

// By 0x6abb90: the cells round it get three quarters, and the highest counts.
void UnitRegister::raise(uint64_t frame, const std::array<float, 3> &place, int32_t by) {
    if (_raiseFrame != frame) {
        _raised = {};
        _raiseFrame = frame;
    }
    if (!isIn(place))
        return;
    const float across = (_most[0] - _least[0]) / kRaised;
    const float along = (_most[1] - _least[1]) / kRaised;
    const int32_t column = cellAt(place[0], _least[0], across);
    const int32_t row = cellAt(place[2], _least[1], along);
    for (int32_t r = std::max(row - 1, 0); r <= std::min(row + 1, kRaised - 1); ++r)
        for (int32_t c = std::max(column - 1, 0); c <= std::min(column + 1, kRaised - 1); ++c) {
            const int32_t high = r == row && c == column ? by : by - by / 4;
            int16_t &have = _raised[size_t(r) * kRaised + size_t(c)];
            have = int16_t(std::clamp(high, int32_t(have), int32_t(INT16_MAX)));
        }
}

int32_t UnitRegister::raised(const std::array<float, 3> &place) const {
    if (!isIn(place))
        return 0;
    const int32_t column = cellAt(place[0], _least[0], (_most[0] - _least[0]) / kRaised);
    const int32_t row = cellAt(place[2], _least[1], (_most[1] - _least[1]) / kRaised);
    return _raised[size_t(std::min(row, kRaised - 1)) * kRaised + size_t(std::min(column, kRaised - 1))];
}

void UnitRegister::keep(Snapshot &s) {
    s(_least, _most, _columns, _rows, _teams, _player, _frame, _units, _cells, _watchFrame, _looked, _watchers, _sight,
      _allies, _neutral, _sees, _shared, _raiseFrame, _raised);
}

} // namespace reluva::gamepp
