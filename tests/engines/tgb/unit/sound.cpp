// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Torque Game Builder's sounds: what their functions answer, how loud
// they're heard and for how long.

#include "engines/tgb/sound.h"

#include "tests/engines/tgb/played.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <thread>

using namespace reluva;
using namespace reluva::tgb;
using namespace reluva::tgb::test;

namespace stdfs = std::filesystem;

namespace {

constexpr int kRate = 11025;

void addSounds(Played &played) {
    constexpr uint32_t kMinute = 600;
    played.add("ghost_hunter/data/audio/short.wav", writeSound());
    played.add("ghost_hunter/data/audio/long.wav", writeSound(kMinute));
}

void testAsProgram(const stdfs::path &tmp) {
    Played played(tmp);
    addSounds(played);
    playAsProgram(played, "sounds");
}

// The table's own values, as the original gave them to OpenAL.
void testLoudness() {
    CHECK(loudness(0) == 0 && loudness(-1) == 0 && loudness(1) == 1 && loudness(3) == 1);
    const std::pair<float, float> measured[] = {{0.05F, 0.01F}, {0.15F, 0.03F}, {0.25F, 0.053F}, {0.4F, 0.093F},
                                                {0.6F, 0.16F},  {0.7F, 0.21F},  {0.8F, 0.29F},   {0.95F, 0.75F}};
    for (const auto &[volume, gain] : measured)
        CHECK(std::abs(loudness(volume) / gain - 1) < 0.13F);
    float last = 0;
    for (int n = 1; n <= 1000; n++) {
        CHECK(loudness(float(n) / 1000) > last);
        last = loudness(float(n) / 1000);
    }
}

// The first page of a file, with its rate, and the last, with where it ends.
void testLength() {
    const auto page = [](uint32_t samples, const std::string &packet) {
        MemoryWriteStream out;
        out.writeString("OggS");
        out.writeUint16LE(0);
        out.writeUint32LE(samples);
        for (int n = 0; n < 4; n++)
            out.writeUint32LE(0);
        out.writeByte(1);
        out.writeByte(uint8_t(packet.size()));
        out.writeString(packet);
        return out.data();
    };
    using namespace std::string_literals;
    Bytes file = page(0, "\x01vorbis\0\0\0\0\x01\x44\xac\0\0"s); // 44100
    CHECK(vorbisLength(file) == 0);
    const Bytes last = page(88200, "...");
    file.insert(file.end(), last.begin(), last.end());
    CHECK(vorbisLength(file) == 2000);
    file.resize(file.size() - 20);
    CHECK(vorbisLength(file) == 0);
    CHECK(vorbisLength(writeSound()) == 0 && vorbisLength({}) == 0);
    CHECK(vorbisLength(Bytes{1, 'v', 'o', 'r', 'b', 'i', 's'}) == 0);
}

// The loudest that's heard in a tenth of a second.
int loudest(audio::Mixer &mixer) {
    std::vector<int16_t> heard(size_t(kRate / 10) * 2);
    mixer.mix(heard.data(), int(heard.size() / 2));
    int most = 0;
    for (const int16_t sample : heard)
        most = std::max(most, std::abs(int(sample)));
    return most;
}

// Waits for a sound to be decoded, which is on another thread.
int firstHeard(Played &played, audio::Mixer &mixer) {
    constexpr int kTries = 500;
    for (int n = 0; n < kTries; n++) {
        played.program->advance(0);
        if (const int heard = loudest(mixer))
            return heard;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return 0;
}

void testHeard(const stdfs::path &tmp) {
    audio::Mixer mixer(kRate);
    {
        Played played(tmp, &mixer);
        addSounds(played);
        played.run("OpenALInitDriver(); new AudioDescription(Kind) { isLooping = 1; type = 5; };"
                   "new AudioProfile(Song) { filename = \"ghost_hunter/data/audio/long.wav\"; description = Kind; };"
                   "$song = alxPlay(Song);");
        const int whole = firstHeard(played, mixer);
        CHECK(whole > 0);
        const auto isAbout = [&](float part) {
            return std::abs(float(loudest(mixer)) - float(whole) * part) < float(whole) * 0.02F;
        };
        played.run("alxSetChannelVolume(5, 0.5);");
        CHECK(isAbout(loudness(0.5F)));
        played.run("alxListenerf(AL_GAIN_LINEAR, 0.5);");
        CHECK(isAbout(loudness(0.5F) * loudness(0.5F)));
        played.run("alxSetChannelVolume(5, 0);");
        CHECK(loudest(mixer) == 0 && played.run("return alxIsPlaying($song);") == "1");
        played.run("alxSetChannelVolume(5, 1); alxListenerf(AL_GAIN_LINEAR, 1);");
        CHECK(isAbout(1));
        played.run("alxStop($song);");
        CHECK(loudest(mixer) == 0);

        // One that isn't a sound is as if it weren't there; nor is a channel.
        played.add("ghost_hunter/data/audio/bad.wav", Bytes(100, 1));
        CHECK(
            played.run("new AudioProfile(Bad) { filename = \"ghost_hunter/data/audio/bad.wav\"; description = Kind; };"
                       "return alxPlay(Bad);") == "0");
        CHECK(played.run("Kind.type = 99; $song = alxPlay(Song); return alxIsPlaying($song);") == "1");
        CHECK(firstHeard(played, mixer) == whole);

        // A stereo sound is louder than the same in mono, by the square root of 2.
        played.add("ghost_hunter/data/audio/both.wav", writeSound(600, 2));
        played.run("alxStopAll(); new AudioProfile(Both) { filename = \"ghost_hunter/data/audio/both.wav\";"
                   "description = Kind; }; alxPlay(Both);");
        const int both = firstHeard(played, mixer);
        CHECK(std::abs(float(whole) / float(both) - 0.7071F) < 0.01F);
    }
    // The program ends with a song playing.
    CHECK(loudest(mixer) == 0);
}

} // namespace

static const reluva::test::Suite kSuite("tgb.unit.sound", {
                                                              {"as the program", testAsProgram},
                                                              {"loudness", [](const stdfs::path &) { testLoudness(); }},
                                                              {"length", [](const stdfs::path &) { testLength(); }},
                                                              {"heard", testHeard},
                                                          });
