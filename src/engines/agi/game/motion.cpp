// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How figures move (docs/engines/agi/games/mumg/systems/figures.md): where
// each goes, and what stops it.

#include "engines/agi/game/stage.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::agi {

namespace {

constexpr uint16_t kMoving = kDrawn | kAnimated | kUpdated;
constexpr uint8_t kInFront = 15; // a priority that nothing on the ground stops

// What the ground's marks mean to a figure.
constexpr uint8_t kWall = 0;
constexpr uint8_t kFence = 1; // stops those that don't ignore blocks
constexpr uint8_t kSignal = 2;
constexpr uint8_t kWater = 3;

constexpr int kDirections = 9;
// How a step goes in each direction, 0 for none (0xa59 and 0xa6b in agidata.ovl).
constexpr std::array<int, kDirections> kAcross = {0, 0, 1, 1, 1, 0, -1, -1, -1};
constexpr std::array<int, kDirections> kDown = {0, -1, -1, 0, 1, 1, 1, 0, -1};

// The direction from one place to another, 0 when neither way is as far as
// `near` (0x16ed).
uint8_t directionTo(int fromX, int fromY, int toX, int toY, int near) {
    constexpr std::array<uint8_t, kDirections> kWays = {8, 1, 2, 7, 0, 3, 6, 5, 4};
    const auto side = [near](int far) { return far <= -near ? 0 : far >= near ? 2 : 1; };
    return kWays[size_t(side(toY - fromY) * 3 + side(toX - fromX))];
}

bool isInside(const Rect &block, int x, int y) {
    return x > block.left && x < block.right && y > block.top && y < block.bottom;
}

} // namespace

// 0x644
void Stage::steer() {
    for (Figure &figure : _figures) {
        if (!figure.has(kMoving) || figure.stepsLeft != 1)
            continue;
        switch (figure.motion) {
        case Motion::kNormal:
            break;
        case Motion::kWander:
            steerWanderer(figure);
            break;
        case Motion::kFollowPlayer:
            steerFollower(figure);
            break;
        case Motion::kMoveTo:
            steerToPlace(figure);
            break;
        }
        if (_block.isEmpty())
            figure.flags &= uint16_t(~kBlocked);
        else if (!figure.has(kIgnoresBlocks) && figure.direction != 0)
            stopAtBlock(figure);
    }
}

// 0x3f58
void Stage::steerWanderer(Figure &figure) {
    constexpr int kLongest = 51;
    constexpr uint8_t kShortest = 6;
    uint8_t &left = figure.told[0];
    if (left-- != 0 && !figure.has(kStuck))
        return;
    figure.direction = _dice.below(kDirections);
    if (isPlayer(figure))
        _state.variables[variable::kDirection] = figure.direction;
    while (left < kShortest)
        left = _dice.below(kLongest);
}

// 0xb36
void Stage::steerFollower(Figure &figure) {
    constexpr uint8_t kJustStarted = 0xff;
    const Figure &player = _figures[0];
    const int playerX = player.x + player.width / 2;
    const int x = figure.x + figure.width / 2;
    uint8_t &aside = figure.told[2];
    const uint8_t direction = directionTo(x, figure.y, playerX, player.y, figure.told[0]);
    if (direction == 0) {
        figure.direction = 0;
        figure.motion = Motion::kNormal;
        _state.flags[figure.told[1]] = true;
        return;
    }
    if (aside == kJustStarted) {
        aside = 0;
    } else if (figure.has(kStuck)) {
        // Something is in the way: it goes another for a while, the longer
        // the farther it still has to go.
        do
            figure.direction = _dice.below(kDirections);
        while (figure.direction == 0);
        const int far = (std::abs(figure.y - player.y) + std::abs(x - playerX)) / 2 + 1;
        aside = figure.stepSize;
        if (far > figure.stepSize)
            do
                aside = _dice.below(far);
            while (aside < figure.stepSize);
        return;
    }
    if (aside == 0) {
        figure.direction = direction;
        return;
    }
    // Compared as signed bytes, so that over 127 is the end at once.
    aside = int8_t(aside) < int8_t(figure.stepSize) ? uint8_t(0) : uint8_t(aside - figure.stepSize);
}

// 0x1672
void Stage::steerToPlace(Figure &figure) {
    figure.direction = directionTo(figure.x, figure.y, figure.told[0], figure.told[1], figure.stepSize);
    if (isPlayer(figure))
        _state.variables[variable::kDirection] = figure.direction;
    if (figure.direction == 0)
        arrive(figure);
}

// 0x16b9
void Stage::arrive(Figure &figure) {
    figure.stepSize = figure.told[2];
    _state.flags[figure.told[3]] = true;
    figure.motion = Motion::kNormal;
    if (isPlayer(figure)) {
        _state.playerControl = true;
        _state.variables[variable::kDirection] = 0;
    }
}

// 0x6d9
void Stage::stopAtBlock(Figure &figure) {
    const int x = figure.x + kAcross[figure.direction] * figure.stepSize;
    const int y = figure.y + kDown[figure.direction] * figure.stepSize;
    if (isInside(_block, figure.x, figure.y) == isInside(_block, x, y)) {
        figure.flags &= uint16_t(~kBlocked);
        return;
    }
    figure.flags |= kBlocked;
    figure.direction = 0;
    if (isPlayer(figure))
        _state.variables[variable::kDirection] = 0;
}

void Stage::moveTo(Figure &figure, uint8_t x, uint8_t y, uint8_t step, uint8_t doneFlag) {
    figure.motion = Motion::kMoveTo;
    figure.told = {x, y, figure.stepSize, doneFlag};
    if (step != 0)
        figure.stepSize = step;
    _state.flags[doneFlag] = false;
    figure.flags |= kUpdated;
    if (isPlayer(figure))
        _state.playerControl = false;
    steerToPlace(figure);
}

void Stage::follow(Figure &figure, uint8_t near, uint8_t doneFlag) {
    figure.motion = Motion::kFollowPlayer;
    figure.told[0] = std::max(near, figure.stepSize);
    figure.told[1] = doneFlag;
    figure.told[2] = 0xff;
    _state.flags[doneFlag] = false;
    figure.flags |= kUpdated;
}

void Stage::wander(Figure &figure) {
    if (isPlayer(figure))
        _state.playerControl = false;
    figure.motion = Motion::kWander;
    figure.flags |= kUpdated;
}

void Stage::stopMoving(Figure &figure) {
    figure.direction = 0;
    figure.motion = Motion::kNormal;
    if (isPlayer(figure)) {
        _state.variables[variable::kDirection] = 0;
        _state.playerControl = false;
    }
}

void Stage::startMoving(Figure &figure) {
    figure.motion = Motion::kNormal;
    if (isPlayer(figure)) {
        _state.variables[variable::kDirection] = 0;
        _state.playerControl = true;
    }
}

// 0x150a
void Stage::move(Figure &figure) {
    if (figure.stepsLeft != 0 && --figure.stepsLeft != 0)
        return;
    figure.stepsLeft = figure.stepTime;
    const int oldX = figure.x;
    const int oldY = figure.y;
    int x = oldX;
    int y = oldY;
    if (!figure.has(kPlaced)) {
        x += kAcross[figure.direction] * figure.stepSize;
        y += kDown[figure.direction] * figure.stepSize;
    }
    uint8_t reached = edge::kNone;
    if (x < 0) {
        x = 0;
        reached = edge::kLeft;
    } else if (x + figure.width > kPictureWidth) {
        x = kPictureWidth - figure.width;
        reached = edge::kRight;
    }
    if (y - figure.height < -1) {
        y = figure.height - 1;
        reached = edge::kTop;
    } else if (y > kPictureHeight - 1) {
        y = kPictureHeight - 1;
        reached = edge::kBottom;
    } else if (!figure.has(kIgnoresHorizon) && y <= _horizon) {
        y = _horizon + 1;
        reached = edge::kTop;
    }
    figure.x = x;
    figure.y = y;
    if (bumps(figure) || !canStand(figure)) {
        figure.x = oldX;
        figure.y = oldY;
        reached = edge::kNone;
        findPlace(figure);
    }
    if (reached != edge::kNone) {
        if (isPlayer(figure)) {
            _state.variables[variable::kPlayerEdge] = reached;
        } else {
            _state.variables[variable::kEdgeFigure] = figure.number;
            _state.variables[variable::kFigureEdge] = reached;
        }
        if (figure.motion == Motion::kMoveTo)
            arrive(figure);
    }
    figure.flags &= uint16_t(~kPlaced);
}

// 0x4717
bool Stage::bumps(const Figure &figure) const {
    if (figure.has(kIgnoresObjects))
        return false;
    for (const Figure &other : _figures) {
        if (!other.has(kDrawn | kAnimated) || other.has(kIgnoresObjects) || other.number == figure.number)
            continue;
        if (figure.x + figure.width < other.x || figure.x > other.x + other.width)
            continue;
        // On the same row, or gone past each other since the last step.
        if (figure.y == other.y || (figure.y > other.y && figure.lastY < other.lastY) ||
            (figure.y < other.y && figure.lastY > other.lastY))
            return true;
    }
    return false;
}

// Whether the ground lets a figure be where it is; sets its priority, and
// the player's flags, from it (0x55dc).
bool Stage::canStand(Figure &figure) {
    if (!figure.has(kFixedPriority))
        figure.priority = Canvas::depthOfRow(figure.y);
    bool can = true;
    bool onWater = false;
    bool onSignal = false;
    if (figure.priority != kInFront) {
        onWater = true;
        for (int x = figure.x; x < figure.x + figure.width; ++x) {
            const uint8_t mark = _canvas.priority(x, figure.y);
            if (mark == kWall) {
                can = false;
                break;
            }
            if (mark == kWater)
                continue;
            onWater = false;
            if (mark == kFence && !figure.has(kIgnoresBlocks)) {
                can = false;
                break;
            }
            if (mark == kSignal)
                onSignal = true;
        }
    }
    if (isPlayer(figure)) {
        _state.flags[flag::kOnSignal] = onSignal;
        _state.flags[flag::kOnWater] = onWater;
    }
    return can;
}

// 0x5938
bool Stage::isOnPicture(const Figure &figure) const {
    return figure.x >= 0 && figure.x + figure.width <= kPictureWidth && figure.y - figure.height >= -1 &&
           figure.y < kPictureHeight && (figure.has(kIgnoresHorizon) || figure.y > _horizon);
}

// Moves a figure to the nearest place it can be, going round where it is in
// a widening spiral: left, down, right and up (0x585e).
void Stage::findPlace(Figure &figure) {
    if (figure.y <= _horizon && !figure.has(kIgnoresHorizon))
        figure.y = _horizon + 1;
    const auto fits = [&] { return isOnPicture(figure) && !bumps(figure) && canStand(figure); };
    if (fits())
        return;
    constexpr std::array<int, 4> kSpiralAcross = {-1, 0, 1, 0};
    constexpr std::array<int, 4> kSpiralDown = {0, 1, 0, -1};
    // The original looks for ever where there's no place; a spiral this
    // long has been over the whole picture from anywhere on it.
    constexpr int kLongestSide = kPictureHeight * 2;
    for (int turn = 0; turn < kLongestSide * 2; ++turn) {
        for (int i = 0; i < turn / 2 + 1; ++i) {
            if (fits())
                return;
            figure.x += kSpiralAcross[size_t(turn % 4)];
            figure.y += kSpiralDown[size_t(turn % 4)];
        }
    }
    _state.fail("There's no place on the picture for figure " + std::to_string(figure.number) + ".");
}

} // namespace reluva::agi
