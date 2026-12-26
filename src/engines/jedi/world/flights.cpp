// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/flights.h"

#include "engines/jedi/world/collision.h"

namespace reluva::jedi {

namespace {

constexpr int kYaw = kFullTurn / 2 - 1; // of all that flies, whatever its turn (0x3098c)

} // namespace

Flights::Flights(Stage &stage) : _stage(stage) {
    for (const ScenePath &path : stage.scene.paths) {
        Flight &flight = _flights.emplace_back(stage, path);
        flight.turns.start(fly(flight));
    }
}

void Flights::run() {
    for (Flight &flight : _flights)
        flight.turns.run();
}

// 0x5aebb
void Flights::wake(int sector) {
    for (Flight &flight : _flights)
        if (_stage.object(flight.path.object).sector == sector)
            flight.turns.tell(int(MachineMessage::kWakeUp));
}

// 0x301c1
Task Flights::fly(Flight &flight) {
    const ScenePath &path = flight.path;
    const bool &isHeld = _stage.state.cheats.isStill;
    const auto isStop = [&path](size_t step) { return path.waits && path.steps[step].isStart; };
    for (;;) {
        uint32_t since = _stage.clock;
        uint32_t steps = 0;
        bool isPlaced = false;
        for (size_t i = 0; i < path.steps.size();) {
            const ScenePath::Step &step = path.steps[i];
            if (step.isStart) {
                if (path.waits) {
                    const uint32_t stopped = _stage.clock;
                    // In the original one that has come to wait while held goes on when that's over.
                    if (isHeld)
                        co_await flight.turns.pause(0, isHeld);
                    else
                        co_await flight.turns.listen();
                    since += _stage.clock - stopped;
                    co_await flight.turns.wait(0);
                    if (isHeld)
                        co_await flight.turns.pause(0, isHeld);
                }
                ++i;
                continue;
            }
            place(path.object, step, isPlaced);
            isPlaced = true;
            co_await flight.turns.pause(0, isHeld);
            const uint32_t due = (_stage.clock - since) / uint32_t(path.period);
            for (; steps != due && i < path.steps.size(); ++steps)
                if (++i < path.steps.size() && isStop(i))
                    break;
        }
    }
}

// 0x302ef
void Flights::place(int object, const ScenePath::Step &step, bool isKnown) {
    SceneObject &moved = _stage.object(object);
    int sector = moved.sector;
    if (sector >= 0 && isKnown) {
        LinePath way(_stage.scene, {moved.place.x, moved.place.z}, {step.place.x, step.place.z});
        for (int wall = way.next(sector); wall >= 0 && sector >= 0; wall = sector < 0 ? -1 : way.next(sector))
            sector = _stage.scene.sectors[size_t(sector)].walls[size_t(wall)].next;
    } else {
        sector = _stage.scene.sectorAt(step.place);
    }
    _stage.scene.moveObject(object, sector);
    moved.turn = step.turn;
    moved.place = step.place;
    moved.yaw = kYaw;
}

} // namespace reluva::jedi
