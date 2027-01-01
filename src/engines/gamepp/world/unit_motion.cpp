// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/world/unit_motion.h"

#include "engines/gamepp/script/angles.h"
#include "engines/gamepp/script/easing.h"
#include "engines/gamepp/world/landscapes.h"
#include "engines/gamepp/world/unit_register.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace reluva::gamepp {

namespace {

using Vec3 = std::array<float, 3>;

constexpr float kClose = 0.1f; // of speeds and heights, what's near enough to none

float number(const uint32_t *word) {
    return std::bit_cast<float>(*word);
}
void put(uint32_t *word, float value) {
    *word = std::bit_cast<uint32_t>(value);
}
Vec3 vector(const uint32_t *words) {
    return {number(words), number(words + 1), number(words + 2)};
}
void put(uint32_t *words, const Vec3 &v) {
    for (size_t i = 0; i < v.size(); ++i)
        put(words + i, v[i]);
}

GroundWeights weightsOf(const uint32_t *move) {
    static_assert(sizeof(float) == sizeof(uint32_t));
    const size_t from = move[unit::kUsesGroup] ? unit::kGroupWeights : unit::kWeights;
    return GroundWeights(reinterpret_cast<const float *>(move + from), 10);
}

/** The region of a route a unit is to get through now, or `ahead` further on; its last, past its end. */
uint16_t regionIn(const std::vector<uint16_t> &way, uint32_t at, uint32_t ahead) {
    return way[std::min<size_t>(size_t(at) + ahead, way.size() - 1)];
}

} // namespace

const Routes &UnitMotion::routesOf(const PassabilityMap &map) {
    std::unique_ptr<Routes> &r = _routes[&map];
    if (!r)
        r = std::make_unique<Routes>(map);
    return *r;
}

// By 0x592cb0 and, from the cells on, 0x593480.
void UnitMotion::find(const Vec3 &here, uint32_t *move, uint32_t id, const PassabilityMap &map) {
    constexpr float kNear = 400; // distances, squared
    constexpr float kThere = 16;
    const Routes &routes = routesOf(map);
    put(move + unit::kPlace, here);
    Vec3 goal = vector(move + unit::kGoal);
    const auto cell = [&map](const Vec3 &v) { return cellOf(map, v[0], v[2]); };
    const auto arrive = [&] {
        put(move + unit::kTarget, goal);
        put(move + unit::kBeyond, goal);
    };
    std::vector<uint16_t> &way = _ways[id];
    uint32_t &at = move[unit::kRouteAt];
    const uint16_t from = routes.regionOf(cell(here));
    bool changed = way.empty();
    if (changed || goal != vector(move + unit::kAsked)) {
        changed = true;
        put(move + unit::kAsked, goal);
        if (routes.weightOf(cell(here), weightsOf(move)) == 0)
            move[unit::kHasGroup] = move[unit::kUsesGroup] = 0;
        const GroundWeights weights = weightsOf(move);
        if (routes.regionOf(cell(goal)) != from && routes.weightOf(cell(goal), weights) == 0)
            if (const auto open = routes.nearestOpen(cell(here), cell(goal), weights)) {
                goal = middleOf(map, *open);
                put(move + unit::kGoal, goal);
                put(move + unit::kAsked, goal);
            }
        const bool canBe = routes.weightOf(cell(goal), weights) > 0;
        way = canBe ? routes.between(from, routes.regionOf(cell(goal)), weights) : std::vector<uint16_t>{from};
        at = 0;
    }
    const GroundWeights weights = weightsOf(move);
    const Vec3 target = vector(move + unit::kTarget);
    const float dx = here[0] - target[0];
    const float dz = here[2] - target[2];
    const float far = dx * dx + dz * dz;
    const bool stopped = std::exchange(move[unit::kStopped], 0u) != 0;
    if (far >= kNear && !changed && !stopped)
        return;
    const bool isLast = regionIn(way, at, 0) == routes.regionOf(cell(goal));
    if (isLast && !stopped && (goal == target || far < kThere)) {
        arrive();
        return;
    }

    arrive();
    const PassabilityMap::Region &next = map.regions[regionIn(way, at, 2)];
    const Cell to = isLast ? cell(goal) : Cell{next.x, next.z};
    if (!stopped && routes.isStraight(cell(here), cell(goal), weights))
        return;
    const Routes::Path path = routes.path(cell(here), to, weights);
    const size_t steps = path.cells.size();
    if (!steps)
        return;
    // Three cells on, but no further than the next turn when it's just begun to go aslant.
    constexpr size_t kOn = 3;
    constexpr size_t kShort = 16;
    size_t on = std::min(kOn, steps - 1);
    if (steps > kOn) {
        const Cell &second = path.cells[2];
        const bool isAslant =
            std::abs(second[0] - path.cells[0][0]) == 1 && std::abs(second[1] - path.cells[0][1]) == 1;
        if (stopped || isAslant)
            on = 1;
    }
    if (steps <= kShort && size_t(at) + 1 < way.size())
        ++at;
    const Cell onto = path.cells[on];
    put(move + unit::kTarget, isLast && onto == to ? goal : middleOf(map, onto));
    Cell beyond = path.side;
    for (size_t i = 0; i < beyond.size(); ++i)
        if (beyond[i] != path.cells[0][i])
            beyond[i] += beyond[i] > path.cells[0][i] ? 2 : -2;
    put(move + unit::kBeyond, middleOf(map, beyond));
}

// By 0x5929a0. Three abreast and three deep, then two more at each row's ends.
Vec3 UnitMotion::inFormation(const uint32_t *move, const Vec3 &here, const Vec3 &to, uint32_t number, float scale,
                             const PassabilityMap &map) {
    constexpr float kApart = 2; // times the scale
    constexpr uint32_t kInside = 9;
    constexpr uint32_t kOutside = 15;
    const Routes &routes = routesOf(map);
    const auto open = [&](const Vec3 &at) {
        const Cell from = cellOf(map, here[0], here[2]);
        const Cell cell = cellOf(map, at[0], at[2]);
        if (routes.weightOf(cell, weightsOf(move)) > 0)
            return at;
        const auto nearest = routes.nearestOpen(from, cell, weightsOf(move));
        return nearest ? middleOf(map, *nearest) : at;
    };
    float across = 0;
    float behind = 3;
    if (number < kInside) {
        across = std::array{0.0f, -1.0f, 1.0f}[number % 3];
        behind = float(number / 3);
    } else if (number < kOutside) {
        across = (number - kInside) % 2 ? 2 : -2;
        behind = float((number - kInside) / 2);
    }
    Vec3 out = open(to);
    const std::array<float, 9> axes = turned(0, 0, angleOf(out[0] - here[0], out[2] - here[2]));
    across *= kApart * scale;
    behind *= -kApart * scale;
    for (size_t i = 0; i < out.size(); ++i)
        out[i] += axes[6 + i] * behind + axes[i] * across;
    return open(out);
}

// Its pitch by the ground ahead and behind, its roll by that to its sides.
void UnitMotion::lean(uint32_t *place, uint32_t *move, const HeightMap &heights) {
    const auto yaw = int32_t(place[position::kYaw]);
    const float radius = number(move + unit::kRadius);
    if (radius > 0) {
        const auto slope = [&](float x, float z, float from) {
            const auto height = [&](float by) {
                return groundHeight(heights, number(place) + x * by, number(place + 2) + z * by);
            };
            return angleOf((height(from) - height(-from)) / (2 * from), 1);
        };
        move[unit::kWantedPitch] = uint32_t(slope(sineOf(yaw), cosineOf(yaw), radius));
        move[unit::kWantedRoll] = uint32_t(slope(-cosineOf(yaw), sineOf(yaw), radius * 0.5f));
    }
    const auto turn = [&](size_t angle, size_t wanted, size_t step) {
        place[angle] = uint32_t(turnSmoothly(int32_t(place[angle]), int32_t(move[wanted]), int32_t(move[step])));
    };
    turn(position::kPitch, unit::kWantedPitch, unit::kPitchStep);
    turn(position::kRoll, unit::kWantedRoll, unit::kRollStep);
}

void UnitMotion::see(const uint32_t *place, uint32_t *move) {
    constexpr float kFadeStep = 0.1f;
    const auto team = int32_t(move[unit::kTeam]);
    const float radius = number(move + unit::kRadius);
    bool sensed = false;
    for (const auto &[x, z] : {std::array{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {-1.0f, 0.0f}, {0.0f, -1.0f}}) {
        const Vec3 v{number(place) + x * radius, number(place + 1), number(place + 2) + z * radius};
        sensed = _units.isSensed(v, team, _units.player()) || sensed;
    }
    const bool before = move[unit::kIsSeen] != 0;
    const bool seen = sensed || move[unit::kAlwaysSeen];
    move[unit::kIsSensed] = sensed;
    move[unit::kIsSeen] = seen;
    if (!move[unit::kKeepsLook] && (before != 0) != seen)
        move[unit::kChanged] = move[unit::kSeenChanged] = move[unit::kModelChanged] = move[unit::kFades] =
            move[unit::kModelShown] = 1;
    if (!move[unit::kFades])
        return;
    move[unit::kChanged] = move[unit::kModelChanged] = move[unit::kModelShown] = 1;
    const float fade = std::clamp(number(move + unit::kFade) + (seen ? kFadeStep : -kFadeStep), 0.0f, 1.0f);
    put(move + unit::kFade, fade);
    if (seen && fade >= 1)
        move[unit::kFades] = 0;
    if (!seen && fade <= 0)
        move[unit::kFades] = move[unit::kModelShown] = 0;
}

// By 0x576a80.
bool UnitMotion::frame(uint32_t *place, uint32_t *move, uint32_t id, const Ground &ground) {
    std::fill_n(move + unit::kChanged, unit::kModelShown - unit::kChanged + 1, 0u);
    see(place, move);
    const auto finds = !move[unit::kFlies] && move[unit::kStatus] != Avoiding::kHeld && !move[unit::kStays];
    if (finds && ground.ways)
        find(vector(place), move, id, *ground.ways);
    else
        std::copy_n(move + unit::kGoal, 3, move + unit::kTarget);
    if (move[unit::kPitches] && ground.heights)
        lean(place, move, *ground.heights);

    constexpr float kLiftStep = 4;
    const float lift = number(move + unit::kLift);
    const float wantedLift = number(move + unit::kWantedLift);
    if (lift != wantedLift) {
        move[unit::kMoved] = 1;
        put(move + unit::kLift,
            std::fabs(lift - wantedLift) > kClose ? moveSmoothly(lift, wantedLift, kLiftStep) : wantedLift);
    }

    // Others' generators give a unit a shield, or twice its own.
    const bool has = move[unit::kHasShield] != 0;
    auto &lent = reinterpret_cast<int32_t &>(move[unit::kShieldLent]);
    float most = number(move + unit::kMoreStrength) + number(move + unit::kStrength);
    bool keeps = has;
    if (lent > 0) {
        if (--lent > 0) {
            most = has ? most * 2 : number(move + unit::kLentShield);
            keeps = true;
        } else if (!has) {
            put(move + unit::kShield, 0.0f);
            move[unit::kChanged] = move[unit::kShieldChanged] = 1;
        }
    }
    if (const float shield = number(move + unit::kShield); keeps && shield != most) {
        put(move + unit::kShield, std::min(shield + number(move + unit::kShieldStep), most));
        move[unit::kChanged] = move[unit::kShieldChanged] = 1;
    }

    auto &hidden = reinterpret_cast<int32_t &>(move[unit::kHidden]);
    hidden = std::max(hidden - 2, 0);
    const bool isOurs = _units.isAlly(int32_t(move[unit::kTeam]), _units.player());
    move[unit::kIsHidden] = hidden > 0 && !isOurs;
    return move[unit::kWaits] && !move[unit::kChanged];
}

// By 0x5761e0.
void UnitMotion::step(uint32_t *place, uint32_t *move, const Ground &ground) {
    std::fill_n(move + unit::kFrameChanged, unit::kSoundsNow - unit::kFrameChanged + 1, 0u);
    if (move[unit::kHalted])
        return;
    float wantedSpeed = number(move + unit::kWantedSpeed);
    uint32_t &yaw = place[position::kYaw];
    if (number(move + unit::kSpeed) != wantedSpeed || move[unit::kWantedYaw] != yaw ||
        number(move + unit::kSpeed) != 0) {
        uint32_t &status = move[unit::kStatus];
        move[unit::kInWay] = 0;
        Avoiding avoiding;
        if (!move[unit::kFlies] && !move[unit::kNoCollision]) {
            avoiding.status = int32_t(status);
            avoiding.wait = int32_t(move[unit::kAvoidWait]);
            avoiding.aim = int32_t(move[unit::kAvoidAim]);
            avoiding.side = int32_t(move[unit::kAvoidSide]);
            _units.avoid(int32_t(move[unit::kEntry]), avoiding);
            status = uint32_t(avoiding.status);
            move[unit::kAvoidWait] = uint32_t(avoiding.wait);
            move[unit::kAvoidAim] = uint32_t(avoiding.aim);
            move[unit::kAvoidSide] = uint32_t(avoiding.side);
            move[unit::kInWay] = avoiding.inWay;
        }
        if (avoiding.inWay) {
            constexpr int32_t kTurnOf = 50;
            yaw += uint32_t(avoiding.turn * kTurnOf);
            wantedSpeed *= avoiding.slower;
        } else {
            yaw = uint32_t(turnSmoothly(int32_t(yaw), int32_t(move[unit::kWantedYaw]), int32_t(move[unit::kYawStep])));
        }
        const float speed = moveSmoothly(number(move + unit::kSpeed), wantedSpeed, number(move + unit::kSpeedStep));
        put(move + unit::kSpeed, speed);
        const std::array<float, 9> axes =
            turned(int32_t(place[position::kRoll]), int32_t(place[position::kPitch]), int32_t(yaw));
        const float ahead = std::fabs(speed);
        const Vec3 velocity{axes[6] * ahead + 0.0f, axes[7] * ahead + 0.0f, axes[8] * ahead + 0.0f}; // never -0
        put(move + unit::kVelocity, velocity);
        const Vec3 here = vector(place);
        move[unit::kBlocked] = 1;
        if (const PassabilityMap *ways = ground.ways) {
            const auto isOpen = [&](float x, float z) {
                const auto [column, row] = cellOf(*ways, x, z);
                constexpr auto kSize = int32_t(PassabilityMap::kSize);
                return column >= 0 && row >= 0 && column < kSize && row < kSize &&
                       number(move + unit::kWeights + groundKind(*ways, column, row)) > 0;
            };
            if (isOpen(here[0] + velocity[0], here[2] + velocity[2])) {
                move[unit::kBlocked] = 0;
                put(place, {here[0] + velocity[0], here[1] + velocity[1], here[2] + velocity[2]});
                if (status == Avoiding::kSlidesLeft || status == Avoiding::kSlidesRight)
                    status = Avoiding::kFree;
            } else {
                const Vec3 beyond = vector(move + unit::kBeyond);
                const int32_t wanted = angleOf(beyond[0] - here[0], beyond[2] - here[2]);
                status = int16_t(uint16_t(wanted) - uint16_t(yaw)) < 0 ? Avoiding::kSlidesLeft : Avoiding::kSlidesRight;
                if (isOpen(here[0] + velocity[0], here[2]))
                    put(place, here[0] + velocity[0]);
                else if (isOpen(here[0], here[2] + velocity[2]))
                    put(place + 2, here[2] + velocity[2]);
                move[unit::kStopped] = 1;
            }
        }
        if (speed != 0 && speed < kClose && number(move + unit::kWantedSpeed) < kClose) {
            put(move + unit::kSpeed, 0.0f);
            put(move + unit::kVelocity, Vec3{});
            move[unit::kSoundAt] = 0;
            move[unit::kFrameChanged] = move[unit::kStops] = 1;
        }
        move[unit::kMoved] = 1;
    }
    if (move[unit::kOnGround] && ground.heights)
        put(place + 1, number(move + unit::kAbove) + number(move + unit::kLift) +
                           groundHeight(*ground.heights, number(place), number(place + 2)));
    if (move[unit::kSounds] && number(move + unit::kSpeed) > 0) {
        if (!move[unit::kSoundAt])
            move[unit::kFrameChanged] = move[unit::kSoundsNow] = 1;
        if (int32_t(++move[unit::kSoundAt]) >= int32_t(move[unit::kSoundEvery]))
            move[unit::kSoundAt] = 0;
    }
}

} // namespace reluva::gamepp
