// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What can be heard: which sounds are chosen, how loud and from where,
// and the lines of speech one after another.
//
//   reluva-tests gamepp.unit.sounds

#include "engines/gamepp/game_files.h"
#include "engines/gamepp/world/sound_environment.h"

#include "tests/support/test.h"

#include <cmath>
#include <filesystem>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

using Kind = SoundEnvironment::Kind;

constexpr int kShot = 1;
constexpr int kStep = 2;
constexpr int kWalker = 7;
constexpr int32_t kQuarterTurn = 0x4000;

bool near(float a, float b) {
    return std::fabs(a - b) < 0.01f;
}

std::vector<std::string> filesOf(const std::vector<SoundEnvironment::Playing> &playing) {
    std::vector<std::string> out;
    for (const auto &p : playing)
        out.push_back(p.file);
    return out;
}

void testPlaces(const std::filesystem::path &) {
    SoundEnvironment e;
    std::mt19937 random(1);
    e.add(Kind::kEffects, {kShot, kWalker, "far.wav", 1, 1, 100, 200});
    e.add(Kind::kEffects, {kShot, kWalker, "near.wav", 1, 0.5f, 0, 100});
    e.setCamera({1000, 0, 1000});
    const auto heard = [&](const Model::Vec3 &place) {
        e.play(Kind::kEffects, kShot, kWalker, place, 0, random);
        return e.effects();
    };
    auto playing = heard({1050, 0, 1000});
    CHECK(filesOf(playing) == std::vector<std::string>{"near.wav"});
    CHECK(near(playing[0].volume, 0.25f) && near(playing[0].pan, 1));
    playing = heard({850, 0, 1000});
    CHECK(filesOf(playing) == std::vector<std::string>{"far.wav"});
    CHECK(near(playing[0].volume, 0.5f) && near(playing[0].pan, -1));
    CHECK(heard({1000, 0, 1201}).empty());
    // At the camera itself it's on neither side.
    playing = heard({1000, 0, 1000});
    CHECK(playing.size() == 1 && playing[0].pan == 0);
    // Turned, what was to the side is ahead or behind.
    e.setCameraYaw(kQuarterTurn);
    playing = heard({1050, 0, 1000});
    CHECK(playing.size() == 1 && near(playing[0].pan, 0));
    e.play(Kind::kEffects, kStep, kWalker, {1000, 0, 1000}, 0, random);
    CHECK(e.effects().empty());
    e.clear(Kind::kEffects);
    CHECK(heard({1050, 0, 1000}).empty());
}

void testEffects(const std::filesystem::path &) {
    SoundEnvironment e;
    std::mt19937 random(1);
    for (int i = 0; i < 12; ++i)
        e.add(Kind::kEffects, {i, kWalker, std::to_string(i), i < 2 ? 0 : i, 1, 0, 0});
    for (int i = 11; i >= 0; --i)
        e.play(Kind::kEffects, i, kWalker, {}, 0, random);
    // Those of the first priority wait for a later frame, one in each; the others don't.
    CHECK(filesOf(e.effects()) == (std::vector<std::string>{"1", "2", "3", "4", "5", "6", "7", "8"}));
    CHECK(filesOf(e.effects()) == std::vector<std::string>{"0"});
    CHECK(e.effects().empty());
    // No more than eight are chosen from.
    for (int i = 0; i < 9; ++i)
        e.add(Kind::kEffects, {kShot, 0, std::string(1, char('a' + i)), 1, 1, 0, 0});
    std::map<std::string, int> chosen;
    for (int i = 0; i < 400; ++i) {
        e.play(Kind::kEffects, kShot, 0, {}, 0, random);
        for (const std::string &f : filesOf(e.effects()))
            ++chosen[f];
    }
    CHECK(chosen.size() == 8 && !chosen.contains("i"));
}

void testAtAPlace(const std::filesystem::path &) {
    CHECK(near(SoundEnvironment::loudnessAt({3, 0, -4}, 10), 0.5f) && SoundEnvironment::loudnessAt({}, 10) == 1);
    CHECK(SoundEnvironment::loudnessAt({0, 10, 0}, 10) == 0 && SoundEnvironment::loudnessAt({0, 99, 0}, 10) == 0);
}

void testSpeech(const std::filesystem::path &) {
    SoundEnvironment e;
    std::mt19937 random(1);
    constexpr int kTold = 1;
    constexpr int kAnswer = 2;
    constexpr int kMissing = 3;
    constexpr uint32_t kLasts = 10;
    e.add(Kind::kSpeech, {kTold, kWalker, "told.wav", 0, 1, 0, 0});
    e.add(Kind::kSpeech, {kAnswer, kWalker, "answer.wav", 1, 1, 0, 0});
    e.add(Kind::kSpeech, {kMissing, kWalker, "missing.wav", 1, 1, 0, 0});
    std::vector<std::string> said;
    const auto speak = [&](uint64_t frame) {
        e.speak(frame, [&](const SoundEnvironment::Playing &p) {
            if (p.file == "missing.wav")
                return 0u;
            said.push_back(p.file);
            return kLasts;
        });
    };
    const auto ask = [&](int what, uint32_t delay) { e.play(Kind::kSpeech, what, kWalker, {}, delay, random); };
    ask(kTold, 3);
    ask(kTold, 0);
    speak(100);
    CHECK(e.speaking() && e.speaking()->situation == kTold && e.speaking()->whose == kWalker);
    // While one is spoken an answer is lost, and what's told waits its turn.
    ask(kAnswer, 0);
    speak(112);
    CHECK(said.size() == 1);
    speak(113);
    CHECK(said == (std::vector<std::string>{"told.wav", "told.wav"}));
    speak(123);
    CHECK(!e.speaking() && said.size() == 2);
    ask(kAnswer, 0);
    ask(kMissing, 0);
    ask(kTold, 0);
    speak(124);
    CHECK(said.size() == 3 && said.back() == "told.wav");
    ask(kTold, 0);
    e.stopSpeech(false);
    speak(125);
    CHECK(said.size() == 4);
    ask(kTold, 0);
    e.stopSpeech(true);
    speak(126);
    CHECK(!e.speaking() && said.size() == 4);
    // One that isn't there makes way for the next.
    ask(kAnswer, 0);
    ask(kMissing, 0);
    speak(127);
    CHECK(said.back() == "answer.wav");
}

void testSubtitleNames(const std::filesystem::path &) {
    CHECK(subtitleName("vdewbsel.wav") == "VDEWBSEL" && subtitleName("A1") == "A1");
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.sounds", {{"places", testPlaces},
                                                               {"at a place", testAtAPlace},
                                                               {"effects", testEffects},
                                                               {"speech", testSpeech},
                                                               {"subtitle_names", testSubtitleNames}});
