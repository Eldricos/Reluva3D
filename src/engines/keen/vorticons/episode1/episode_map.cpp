// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 1's map: Keen's ship, and the teleporters. See
// docs/engines/keen/systems/vorticons-map.md.

#include "engines/keen/vorticons/episode1/episode_map.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/episode1/art.h"
#include "engines/keen/vorticons/episode1/ending.h"
#include "engines/keen/vorticons/episode1/words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/world.h"

#include <algorithm>
#include <array>

namespace reluva::keen::vorticons::episode1 {

namespace {

// What the map's objects are, besides levels.
constexpr int kShipNumber = 0x14;
constexpr int kTeleporter = 0x20; // plus where it goes, and where it is times 4, each from 1

struct Teleporter {
    int32_t x;
    int32_t y;
    bool light; // on light ground
};
constexpr std::array<Teleporter, 3> kTeleporters = {
    {{28 * kTile, 6 * kTile, true}, {36 * kTile, 5 * kTile, true}, {62 * kTile, 37 * kTile, false}}};
// Where the teleporter in a level leads.
constexpr size_t kFromLevel = 2;

} // namespace

EpisodeMap::EpisodeMap(Game &game) : Overworld(game, {tile::kDone, tile::kBigDone, sprite::kMapRight}) {
}

// (0xae1c)
bool EpisodeMap::useEntrance(const Entrance &entrance) {
    if (entrance.number == kShipNumber) {
        showMissingParts();
        return true;
    }
    if (!(entrance.number & kTeleporter))
        return false;
    const int to = (entrance.number & 3) - 1;
    const int from = (entrance.number >> 2 & 3) - 1;
    if (to < 0 || from < 0)
        return false;
    _console.play(sound::kTeleport);
    flicker(entrance.x, entrance.y, kTeleporters[size_t(from)].light);
    const Teleporter &there = kTeleporters[size_t(to)];
    moveKeen(there.x, there.y);
    flicker(tileOf(there.x), tileOf(there.y), there.light);
    waitForButtons();
    return true;
}

bool EpisodeMap::finish(LevelEnd end) {
    if (end == LevelEnd::kTeleported)
        teleportFromLevel();
    if (!std::ranges::all_of(_game.progress.parts, [](bool part) { return part; }))
        return false;
    showEnding(_game, _level);
    return true;
}

void EpisodeMap::loseGame() {
    _console.fadeIn();
}

// The way from the last level's teleporter to the far side of the map (0x8919).
void EpisodeMap::teleportFromLevel() {
    _level = _game.level(kMapLevel);
    _game.scene.setLevel(_level);
    _console.play(sound::kTeleport);
    _keen.picture = sprite::kMapDown;
    const Teleporter &there = kTeleporters[kFromLevel];
    moveKeen(there.x, there.y);
    _console.step();
    draw();
    _console.fadeIn();
    flicker(tileOf(there.x), tileOf(there.y), there.light);
    waitForButtons();
}

void EpisodeMap::flicker(int x, int y, bool light) {
    constexpr int kSteps = 16;
    constexpr uint16_t kWorking = 0x152; // the first of four
    constexpr uint16_t kWorkingLight = 0x156;
    constexpr uint16_t kStill = 0x145;
    constexpr uint16_t kStillLight = 0x63;
    for (int i = 0; i < kSteps; ++i) {
        _console.step();
        // The original never says where it starts: it was the first each time it was seen (0xaf8a).
        tileAt(x, y) = uint16_t((light ? kWorkingLight : kWorking) + i / 2 % 4);
        draw();
    }
    tileAt(x, y) = light ? kStillLight : kStill;
}

void EpisodeMap::showMissingParts() {
    constexpr int kFrames = 15;
    const Program &program = _game.data.program;
    Windows &windows = _game.windows;
    windows.open(20, 8);
    const int left = windows.column();
    windows.print(program.string(words::kMissingParts));
    windows.print(program.strings(words::kGetThem, 2));
    windows.print(program.string(words::kKey));
    for (int i = 0; i < int(_game.progress.parts.size()); ++i)
        if (!_game.progress.parts[size_t(i)])
            _game.page.drawAt(_game.data.graphics.tiles[size_t(tile::kMissingPart + i)], left + 3 + i * 4,
                              (windows.row() - 4) * 8);
    windows.show();
    _console.frames(kFrames);
    windows.waitForAnything();
}

} // namespace reluva::keen::vorticons::episode1
