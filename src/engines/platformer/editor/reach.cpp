// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/editor/reach.h"

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"

namespace reluva::platformer {

namespace {

// The longest the player is let fall to a floor before the moves start: a fall through a tall level.
constexpr int kMostFall = 1200;

} // namespace

std::vector<ReachPath> reachPaths(const Level &level, const std::string &file, const TileSet &tiles,
                                  const Project &project, int tx, int ty, int ticks) {
    if (level.kind == LevelKind::kMap || !level.inside(tx, ty))
        return {};
    World start(level, file, tiles, project, kNormal, Carried{});
    start.startAt(tx * kTileUnits + kTileUnits / 2, (ty + 1) * kTileUnits);
    // Placed standing, the player falls on the first tick if there's no floor; the moves start once on one.
    for (int i = 0; i == 0 || start.player().state != PlayerState::kGround; ++i) {
        if (i >= kMostFall || trialEnded(start))
            return {};
        start.tick({});
    }
    std::vector<ReachPath> paths;
    for (const TrialMove move : {TrialMove::kJumpHeld, TrialMove::kJumpTapped, TrialMove::kPogoHigh})
        for (const int dir : {1, -1}) {
            World world = start;
            ReachPath path;
            path.move = move;
            path.dir = dir;
            path.feet.push_back({world.player().x, world.player().y});
            for (int i = 0; i < ticks; ++i) {
                const Controls in = trialControls(move, dir, i);
                world.tick(in);
                path.feet.push_back({world.player().x, world.player().y});
                if (trialEnded(world)) {
                    path.died = true;
                    break;
                }
            }
            paths.push_back(std::move(path));
        }
    return paths;
}

} // namespace reluva::platformer
