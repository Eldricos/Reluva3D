// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: a level's state as a saved game keeps it
// (World::saveState and loadState, docs/engines/platformer/formats/sav.md),
// on the sample game's levels, played a while and gone on with.

#include "engines/platformer/formats/save.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/sample/sample_game.h"

#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;

namespace {

// A player's presses, the same for the same tick: runs right with jumps and shots, now and then back left.
Controls pressesAt(int tick) {
    Controls in;
    const int phase = tick % 240;
    in.right = phase < 190;
    in.left = phase >= 200 && phase < 230;
    in.jump = tick % 37 < 12;
    in.shoot = tick % 53 == 0;
    in.pogo = tick % 400 > 380;
    in.up = tick % 97 < 4;
    return in;
}

// The world on from `from` to `to`, back at its checkpoint each time the player is lost, as the game would be.
void play(World &world, int from, int to) {
    for (int t = from; t < to; ++t) {
        world.tick(pressesAt(t));
        world.takeSounds();
        world.takeMessage();
        world.takeCheckpoint();
        if (world.outcome() == Outcome::kDied)
            world.respawn();
    }
}

struct Sample {
    Project project = sampleProject("");
    std::vector<std::pair<std::string, Level>> levels = sampleLevels();

    World fresh(size_t level, int skill = 1) const {
        return World(levels[level].second, levels[level].first, builtinTiles(), project, skill, Carried{});
    }
};

// Each of the sample's levels, played a while, saved and loaded on a world new from the level, plays on the same.
void testRoundTrip() {
    const Sample sample;
    int changes = 0;
    for (size_t i = 0; i < sample.levels.size(); ++i) {
        if (sample.levels[i].second.kind == LevelKind::kMap)
            continue;
        World played = sample.fresh(i);
        play(played, 0, 900);
        const std::vector<std::string> saved = played.saveState();
        for (const std::string &line : saved)
            changes += line.rfind("actor ", 0) == 0 || line.rfind("tile ", 0) == 0 ? 1 : 0;
        CHECK(saved == played.saveState());
        World loaded = sample.fresh(i);
        CHECK(loaded.loadState(saved));
        CHECK(loaded.saveState() == saved);
        CHECK(loaded.player().x == played.player().x && loaded.player().y == played.player().y);
        CHECK(loaded.ticks() == played.ticks() && loaded.carried() == played.carried());
        CHECK(loaded.level() == played.level());
        // The same presses from here on, the same world: its things, the random numbers, the clock.
        play(played, 900, 2100);
        play(loaded, 900, 2100);
        CHECK(loaded.saveState() == played.saveState());
        CHECK(loaded.tally().seconds == played.tally().seconds);
        // Gone on with from the start instead, it isn't.
        World restarted = sample.fresh(i);
        play(restarted, 900, 2100);
        CHECK(restarted.saveState() != played.saveState());
    }
    // Things moved and tiles changed: the test has something to keep.
    CHECK(changes > 10);
}

// The state names what changed: a level just begun has no tiles or things changed, and the level's own goal items
// are kept by their tiles, so another level's (or an older name's) aren't made this level's.
void testWhatIsSaved() {
    const Sample sample;
    const World world = sample.fresh(1);
    int tiles = 0;
    int actors = 0;
    for (const std::string &line : world.saveState()) {
        tiles += line.rfind("tile ", 0) == 0 ? 1 : 0;
        actors += line.rfind("actor ", 0) == 0 ? 1 : 0;
    }
    CHECK(tiles == 0 && actors == 0);

    World other(sample.levels[1].second, sample.levels[1].first, builtinTiles(), sample.project, 1, Carried{},
                {"caves.lvl#4,5"});
    std::vector<std::string> lines = other.saveState();
    for (std::string &line : lines)
        if (line.rfind("taken", 0) == 0)
            line = "taken 7,8";
    World loaded = sample.fresh(1);
    CHECK(loaded.loadState(lines));
    CHECK(loaded.taken().count(sample.levels[1].first + "#7,8") == 1 && loaded.taken().count("caves.lvl#4,5") == 0);
}

// A state for another level, another difficulty, or the level changed since, isn't taken, and nor is one damaged
// where it would do harm: the world is left as it was.
void testRefused() {
    const Sample sample;
    World played = sample.fresh(1);
    play(played, 0, 300);
    const std::vector<std::string> saved = played.saveState();
    const auto refused = [&](World world, const std::vector<std::string> &lines) {
        const std::vector<std::string> before = world.saveState();
        return !world.loadState(lines) && world.saveState() == before;
    };
    CHECK(refused(sample.fresh(2), saved));
    CHECK(refused(sample.fresh(1, 2), saved));
    Level changed = sample.levels[1].second;
    changed.setTile(kFrontPlane, 1, 1, uint16_t(changed.tile(kFrontPlane, 1, 1) + 1));
    CHECK(refused(World(changed, sample.levels[1].first, builtinTiles(), sample.project, 1, Carried{}), saved));
    CHECK(refused(sample.fresh(1), {}));

    // Each line put in turn into the saved lines, each one harmful if it were believed.
    const std::vector<std::string> damage = {
        "actor 0 type=5",                     // a level's thing made another
        "actor 0 area_w=100000",              // its area made huge
        "actor 0 object=-1",                  // no longer its object's
        "tile 1 0 0 9999",                    // a tile the tileset hasn't
        "tile 1 100000 0 1",                  // outside the level
        "player platform=100000",             // stood on a thing there isn't
        "player state=99",                    // no state
        "actors 3",                           // fewer things than the level has
        "actor 99999 x=1",                    // past those there are
        "keys 1 2 3",                         // three colours
        "random 1 2 3",                       // the random numbers' place cut short
        "carried lives=-5",                   // lives under none
        "player x=\"open",                    // a quote left open
        "world fingerprint=0000000000000000", // another level's
    };
    for (const std::string &bad : damage) {
        std::vector<std::string> lines = saved;
        lines.push_back(bad);
        CHECK(refused(sample.fresh(1), lines));
    }
    // One made in play has to be one of those, with no area or tiles of its own.
    const std::string added = std::to_string(played.actors().size());
    std::vector<std::string> lines = saved;
    for (std::string &line : lines)
        if (line.rfind("actors ", 0) == 0)
            line = "actors " + std::to_string(played.actors().size() + 1);
    std::vector<std::string> door = lines;
    door.push_back("actor " + added + " type=18");
    CHECK(refused(sample.fresh(1), door));
    std::vector<std::string> shot = lines;
    shot.push_back("actor " + added + " type=1 object=-1 x=4000 y=3000");
    World withShot = sample.fresh(1);
    CHECK(withShot.loadState(shot) && withShot.actors().back().type == ActorType::kShot);
    // Lines a later version adds are passed over.
    std::vector<std::string> later = saved;
    later.push_back("weather rain=1");
    World laterWorld = sample.fresh(1);
    CHECK(laterWorld.loadState(later) && laterWorld.saveState() == saved);
}

// A saved game keeps the level's state and its checkpoint's as sections of their own, read back the same; one
// saved on the map keeps none, and an older save, with neither, reads as before.
void testInSave() {
    const Sample sample;
    World played = sample.fresh(1);
    play(played, 0, 200);
    Progress p;
    p.level = sample.levels[1].first;
    p.map = "world.lvl";
    p.levelState = played.saveState();
    p.checkpointState = sample.fresh(1).saveState();
    Progress back;
    CHECK(!parseProgress(writeProgress(p), back) && back == p);
    CHECK(writeProgress(p).find("\n[level state]\nworld ") != std::string::npos);
    CHECK(writeProgress(p).find("\n[checkpoint state]\nworld ") != std::string::npos);
    Progress onMap = p;
    onMap.level.clear();
    CHECK(!parseProgress(writeProgress(onMap), back) && back.levelState.empty() && back.checkpointState.empty());
    CHECK(!parseProgress("[saved game]\nlevel=meadow.lvl\n", back) && back.levelState.empty());
}

} // namespace

static const reluva::test::Suite kSuite("platformer.unit.state",
                                        {
                                            {"round trip", [](const std::filesystem::path &) { testRoundTrip(); }},
                                            {"what is saved", [](const std::filesystem::path &) { testWhatIsSaved(); }},
                                            {"refused", [](const std::filesystem::path &) { testRefused(); }},
                                            {"in a saved game", [](const std::filesystem::path &) { testInSave(); }},
                                        });
