// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The music: which piece is played for what's happening, and how one
// makes way for the next.
//
//   reluva-tests gamepp.unit.music

#include "engines/gamepp/commands/music.h"
#include "engines/gamepp/commands/settings.h"

#include "tests/engines/gamepp/install.h"
#include "tests/engines/gamepp/scripts.h"
#include "tests/support/lucasarts_writer.h"
#include "tests/support/test.h"

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

using Change = MusicCommands::Change;

constexpr int kRate = 22050; // the made-up pieces'
constexpr int kLoud = 10000;
constexpr int kSoft = 2000;

void testStates(const std::filesystem::path &) {
    CHECK(MusicCommands::stateOf(1000).change == Change::kSilence);
    CHECK(MusicCommands::stateOf(0).change == Change::kSilence);
    CHECK(MusicCommands::stateOf(1215).change == Change::kSilence);
    CHECK(MusicCommands::stateOf(11).change == Change::kNothing);
    CHECK(MusicCommands::stateOf(1001).piece == MusicCommands::stateOf(1002).piece);
    CHECK(MusicCommands::stateOf(23).piece == MusicCommands::stateOf(8).piece);
    CHECK(MusicCommands::stateOf(1214).piece == "1201 - OpeningScreen");
}

void testFade(const std::filesystem::path &) {
    constexpr int kSecond = 1000;
    std::vector<uint8_t> bytes;
    for (int i = 0; i < 8 * kSecond; ++i)
        bytes.insert(bytes.end(), {0xe8, 0x03}); // 1000
    FadingStream s(std::make_shared<audio::RawStream>(bytes, audio::RawStream::Format::kS16LE, kSecond, true));
    std::vector<int16_t> out(size_t(2) * kSecond);
    const auto read = [&](int milliseconds) { CHECK(s.read(out.data(), 2 * milliseconds) == 2 * milliseconds); };
    CHECK(!s.ended());
    s.fadeTo(1, kSecond);
    read(kSecond / 2);
    CHECK(out[0] == 0 && out[1] == 0 && out[200] == 100 && out[201] == 100);
    // Turned round halfway, it goes on from where it was.
    s.fadeTo(0, kSecond);
    read(kSecond / 2);
    CHECK(out[0] == 500 && out[500] == 375 && !s.ended());
    read(kSecond / 2);
    CHECK(out[2 * (kSecond / 2 - 1)] <= 1 && s.ended());
    s.fadeTo(1, 0);
    read(1);
    CHECK(out[0] == 1000 && !s.ended());
}

std::string piece(int16_t level) {
    const std::vector<uint8_t> data = makeImuse(std::vector<int16_t>(size_t(kRate) * 8, level), 1, {}, 4096);
    return {data.begin(), data.end()};
}

void testCommands(const std::filesystem::path &dir) {
    makeForceCommander(dir);
    writeMadeUp(dir, {{"Resource/Music/1201 - OpeningScreen.imu", piece(kLoud)},
                      {"Resource/Music/1202 - MasterScreen.imu", piece(kSoft)}});
    GameFiles files;
    CHECK(!files.open(dir));
    const auto line = [](uint32_t command, const Words &words) { return MadeUpLine{0x390, join({{command}, words})}; };
    const auto state = [&](const char *name, uint32_t number) {
        return MadeUpScript::Message{{}, {name, {line(0x14, {number})}}};
    };
    MadeUpScript s;
    s.messages = {state("Opening", 1201),
                  state("Joining", 1204), // the same piece
                  state("Master", 1202),
                  state("Missing", 3),
                  state("Same", 11),
                  state("None", 1000),
                  {{}, {"Pause", {line(5, {})}}},
                  {{}, {"Resume", {line(0xa, {})}}},
                  {{}, {"Frame", {line(0xf, {}), line(0x19, {2190})}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    const SettingsCommands settings(*w.machine, files, dir / "save");
    MusicCommands music(*w.machine, files, settings);
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    audio::Mixer mixer(kRate);
    // How loud it is at the end of some time.
    const auto after = [&](int milliseconds) {
        const int frames = kRate * milliseconds / 1000;
        std::vector<int16_t> out(size_t(2) * size_t(frames));
        mixer.mix(out.data(), frames);
        return std::abs(int(out.back()));
    };
    const auto call = [&](const char *message) { CHECK(w.machine->call(o, message)); };
    const auto near = [](int value, int wanted) { return std::abs(value - wanted) <= wanted / 50 + 1; };
    // A state chosen before there's anything to play on is heard once there is, at once.
    call("Opening");
    music.setMixer(&mixer);
    CHECK(near(after(10), kLoud));
    call("Joining");
    call("Frame");
    CHECK(near(after(10), kLoud));
    call("Pause");
    CHECK(after(10) == 0);
    call("Resume");
    // One goes as the other comes.
    call("Master");
    CHECK(near(after(400), (kLoud + kSoft) / 2));
    CHECK(near(after(410), kSoft));
    call("Same");
    CHECK(near(after(100), kSoft));
    call("None");
    CHECK(near(after(1000), kSoft / 2));
    CHECK(after(1010) == 0 && !mixer.isTypePlaying(audio::SoundType::kMusic));
    call("Opening");
    CHECK(near(after(10), kLoud));
    // What plays makes way for a piece there isn't, too.
    call("Missing");
    CHECK(near(after(500), kLoud / 2));
    CHECK(after(510) == 0);
    music.setMixer(nullptr);
    call("Master");
    CHECK(after(10) == 0 && w.machine->unsupported().empty());
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.music",
                                        {{"states", testStates}, {"fade", testFade}, {"commands", testCommands}});
