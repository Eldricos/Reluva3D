// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the sounds played by their files' names on the
// game's 127 channels, stopped by name, played a count of times, and the one
// music.

#include "engines/phoenixvr/game/sounds.h"

#include "audio/wav.h"
#include "tests/support/test.h"

#include <fstream>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

void writeWav(const std::filesystem::path &file) {
    audio::Sound s;
    s.rate = 11025;
    s.channels = 1;
    s.samples.assign(11025, 100);
    const std::vector<uint8_t> wav = audio::encodePcmWav(s);
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(wav.data()), std::streamsize(wav.size()));
}

void testChannels(const std::filesystem::path &tmp) {
    writeWav(tmp / "Door.WAV");
    writeWav(tmp / "data" / "EN" / "voice" / "0003.wav");
    audio::Mixer mixer(22050);
    Sounds s(&mixer);
    s.setFolder(tmp);
    CHECK(!s.play("door.wav", 1));
    CHECK(!s.play("DOOR.wav", 0));
    CHECK(!s.play("data\\EN\\voice\\0003.wav", 1, audio::SoundType::kSpeech));
    CHECK(s.playing("door.wav") == 2 && s.playing("data/en/voice/0003.wav") == 1);
    CHECK(mixer.isTypePlaying(audio::SoundType::kSpeech));
    s.stop("door.wav");
    CHECK(s.playing("door.wav") == 1);
    s.stopAll();
    CHECK(s.playing("door.wav") == 0 && !mixer.isTypePlaying(audio::SoundType::kEffects));
    CHECK(s.play("missing.wav", 1));
    // All 127 taken, the one playing longest gives way.
    for (int i = 0; i < Sounds::kChannels; i++)
        CHECK(!s.play("door.wav", 0));
    CHECK(!s.play("data/en/voice/0003.wav", 0));
    CHECK(s.playing("door.wav") == Sounds::kChannels - 1 && s.playing("data/en/voice/0003.wav") == 1);
}

void testMusic(const std::filesystem::path &tmp) {
    writeWav(tmp / "level1.wav");
    writeWav(tmp / "level2.wav");
    audio::Mixer mixer(22050);
    Sounds s(&mixer);
    s.setFolder(tmp);
    CHECK(!s.playMusic("Level1.wav", 0) && s.musicPlaying() && s.music() == "level1.wav");
    CHECK(!s.playMusic("level2.wav", 0) && s.music() == "level2.wav");
    CHECK(mixer.isTypePlaying(audio::SoundType::kMusic));
    s.stopAll();
    CHECK(s.musicPlaying());
    s.stopMusic();
    CHECK(!s.musicPlaying() && !mixer.isTypePlaying(audio::SoundType::kMusic));
    // Without a mixer, a sound counts as playing until it's stopped.
    Sounds silent;
    silent.setFolder(tmp);
    CHECK(!silent.play("level1.wav", 1) && silent.playing("level1.wav") == 1);
    // What started, for the tools, once each; a file not there isn't listed.
    CHECK(silent.playMusic("missing.wav", 0));
    CHECK(!silent.playMusic("LEVEL2.wav", 0));
    const std::vector<std::string> started = silent.takeStarted();
    CHECK(started.size() == 2 && started[0] == "sound level1.wav" && started[1] == "music level2.wav");
    CHECK(silent.takeStarted().empty());
}

void testCount(const std::filesystem::path &tmp) {
    writeWav(tmp / "knock.wav");
    audio::Mixer mixer(22050);
    Sounds s(&mixer);
    s.setFolder(tmp);
    // A count of 3 plays three times on its channel, each after the one before ends (0x43cb60).
    CHECK(!s.play("knock.wav", 3));
    std::vector<int16_t> out(2 * 22050);
    int plays = 1;
    for (int second = 0; second < 6; second++) {
        mixer.mix(out.data(), 22050);
        const bool wasPlaying = s.playing("knock.wav") == 1;
        s.step();
        if (!wasPlaying && s.playing("knock.wav") == 1)
            plays++;
    }
    CHECK(plays == 3 && s.playing("knock.wav") == 0);
    // A count of 1 plays once; 0 over and over.
    CHECK(!s.play("knock.wav", 1));
    mixer.mix(out.data(), 22050);
    mixer.mix(out.data(), 22050);
    s.step();
    CHECK(s.playing("knock.wav") == 0);
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.sounds",
                                        {
                                            {"channels", [](const std::filesystem::path &tmp) { testChannels(tmp); }},
                                            {"music", [](const std::filesystem::path &tmp) { testMusic(tmp); }},
                                            {"count", [](const std::filesystem::path &tmp) { testCount(tmp); }},
                                        });
