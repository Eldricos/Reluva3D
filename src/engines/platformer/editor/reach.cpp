// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/editor/reach.h"

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"

namespace reluva::platformer {

namespace {

// The longest the player is let fall to a floor before the moves start: a fall through a tall level.
constexpr int kMostFall = 1200;

bool ended(const World &world) {
    return world.outcome() != Outcome::kPlaying || world.player().state == PlayerState::kDead;
}

} // namespace

std::vector<ReachPath> reachPaths(const Level &level, const TileSet &tiles, const Project &project, int tx, int ty,
                                  int ticks) {
    if (level.kind == LevelKind::kMap || !level.inside(tx, ty))
        return {};
    Level bare = level;
    bare.objects.clear();
    World start(bare, "", tiles, project, kNormal, Carried{});
    start.startAt(tx * kTileUnits + kTileUnits / 2, (ty + 1) * kTileUnits);
    // Placed standing, the player falls on the first tick if there's no floor; the moves start once on one.
    for (int i = 0; i == 0 || start.player().state != PlayerState::kGround; ++i) {
        if (i >= kMostFall || ended(start))
            return {};
        start.tick({});
    }
    std::vector<ReachPath> paths;
    for (const ReachMove move : {ReachMove::kJumpHeld, ReachMove::kJumpTapped, ReachMove::kPogoHigh})
        for (const int dir : {1, -1}) {
            World world = start;
            ReachPath path;
            path.move = move;
            path.dir = dir;
            path.feet.push_back({world.player().x, world.player().y});
            for (int i = 0; i < ticks; ++i) {
                Controls in;
                in.right = dir > 0;
                in.left = dir < 0;
                switch (move) {
                case ReachMove::kJumpHeld:
                    in.jump = true;
                    break;
                case ReachMove::kJumpTapped:
                    in.jump = i == 0;
                    break;
                case ReachMove::kPogoHigh:
                    // Jump pressed with it would be a jump: the stick first, then jump held for the high bounces.
                    in.pogo = true;
                    in.jump = i > 0;
                    break;
                }
                world.tick(in);
                path.feet.push_back({world.player().x, world.player().y});
                if (ended(world)) {
                    path.died = true;
                    break;
                }
            }
            paths.push_back(std::move(path));
        }
    return paths;
}

} // namespace reluva::platformer
