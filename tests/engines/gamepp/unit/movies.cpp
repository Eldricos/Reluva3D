// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The cut scenes: when one is over, what it shows and how loud it is.
//
//   reluva-tests gamepp.unit.movies

#include "engines/gamepp/commands/movies.h"

#include "audio/mixer.h"
#include "engines/gamepp/commands/settings.h"
#include "engines/gamepp/game_files.h"

#include "tests/engines/gamepp/scripts.h"
#include "tests/support/lucasarts_writer.h"
#include "tests/support/test.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

constexpr int kSize = 16;
constexpr int kRate = 22050;       // what the made-up movies have
constexpr int kFrame = kRate / 15; // of sound
constexpr int kStep = kRate / 32;  // likewise
constexpr int16_t kLevel = 10000;
constexpr int kStepsOfThreeFrames = 7; // 3 / 15 of a second in 32nds

/** Three pictures, each all white, with sound at one level or none. */
Bytes makeMovie(bool sound) {
    MadeUpPicture white;
    white.data.assign(size_t(kSize) * kSize * 2, 0xff);
    std::vector<Bytes> frames;
    for (int i = 0; i < 3; ++i) {
        BigEndianWriter frame;
        if (sound) {
            BigEndianWriter wave;
            wave.u32(kFrame).add(makeVima(std::vector<int16_t>(size_t(kFrame), kLevel), 1));
            frame.add(chunk("Wave", wave.data));
        }
        white.sequence = i;
        frame.add(chunk("Bl16", white.bytes()));
        frames.push_back(frame.data);
    }
    return makeSanm(kSize, kSize, frames, sound ? 1 : 0);
}

/** An object with a message for each command, and the movies "loud" and "silent". */
struct Cinema {
    static constexpr uint32_t kSmush = 0x335;

    explicit Cinema(const std::filesystem::path &dir)
        : world(dir, {{"One", property("id", "0 0 1"), script()}}), settings(*world.machine, files, dir / "save"),
          movies(
              *world.machine,
              [this](const std::string &name, std::vector<uint8_t> &data) {
                  read = name;
                  if (name != "loud.znm" && name != "silent.znm")
                      return Error::fail("It isn't there");
                  data = makeMovie(name == "loud.znm");
                  return Error::success();
              },
              settings),
          object(world.machine->boot(*world.templates.find("One"))) {
        movies.setShown(true);
    }

    static MadeUpScript script() {
        MadeUpScript s;
        s.names = {{"Name", kStructure, kString}, {"Is", kVariable, kBool}};
        s.structures = {{"Name", kString}};
        s.variables = {{"Is", kBool, 1}};
        s.messages = {{{}, {"Play", {{kSmush, join({{0xa}, structure(0)})}}}},
                      {{}, {"Stop", {{kSmush, {0x14}}}}},
                      {{}, {"Ask", {{kSmush, join({{0x1e}, variable(1)})}}}},
                      {{}, {"Guard", {{kSmush, join({{0x28}, number(50.0f)})}}}}};
        return s;
    }

    void play(const char *name) {
        world.machine->setString(&object.data[object.is->slot(kStructure, kString, "Name")->offset], name);
        world.machine->call(object, "Play");
    }
    bool isPlaying() {
        world.machine->call(object, "Ask");
        return world.value(object, "Is", kBool) != 0;
    }
    /** How bright the picture is at some row. */
    int at(int row) const { return movies.view().batches[0].picture->rgba[size_t(row) * kSize * 4]; }

    std::string read;
    GameFiles files;
    ScriptWorld world;
    SettingsCommands settings;
    MovieCommands movies;
    ScriptObject &object;
};

void testPlaying(const std::filesystem::path &dir) {
    Cinema c(dir);
    CHECK(!c.isPlaying());
    c.play("silent");
    CHECK(c.read == "silent.znm" && c.isPlaying());
    CHECK(c.at(0) > 200 && c.at(kSize - 1) > 200);
    const SceneView view = c.movies.view();
    CHECK(view.flat && view.batches.size() == 1 && view.batches[0].vertices.size() == 6);
    for (int i = 1; i < kStepsOfThreeFrames; ++i)
        c.movies.step();
    CHECK(c.isPlaying());
    c.movies.step();
    CHECK(!c.isPlaying());
    c.play("silent");
    c.world.machine->call(c.object, "Stop");
    CHECK(!c.isPlaying());
    // One that isn't there is over at once, and so is any while they aren't shown.
    c.play("none");
    CHECK(c.read == "none.znm" && !c.isPlaying());
    c.movies.setShown(false);
    c.play("silent");
    CHECK(!c.isPlaying() && c.world.machine->unsupported().empty());
}

// Half of the height is black: a quarter above, and a quarter below.
void testGuard(const std::filesystem::path &dir) {
    Cinema c(dir);
    c.world.machine->call(c.object, "Guard");
    c.play("silent");
    CHECK(c.at(3) == 0 && c.at(4) > 200 && c.at(11) > 200 && c.at(12) == 0);
}

// The picture waits for the sound, not for the steps.
void testSound(const std::filesystem::path &dir) {
    Cinema c(dir);
    audio::Mixer mixer(kRate);
    c.movies.setMixer(&mixer);
    c.play("loud");
    for (int i = 0; i < 4 * kStepsOfThreeFrames; ++i)
        c.movies.step();
    CHECK(c.isPlaying());
    std::vector<int16_t> out(size_t(2) * kStep);
    int steps = 0;
    for (; c.isPlaying() && steps < 4 * kStepsOfThreeFrames; ++steps) {
        mixer.mix(out.data(), kStep);
        if (steps == 1)
            CHECK(out[0] > kLevel * 9 / 10 && out[0] <= kLevel);
        c.movies.step();
    }
    CHECK(steps >= kStepsOfThreeFrames - 1 && steps <= kStepsOfThreeFrames + 2);
    c.play("loud");
    c.world.machine->call(c.object, "Stop");
    CHECK(!mixer.isTypePlaying(audio::SoundType::kMusic));
    c.movies.setMixer(nullptr);
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.movies",
                                        {{"playing", testPlaying}, {"guard", testGuard}, {"sound", testSound}});
