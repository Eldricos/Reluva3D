// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// One start for every game's sound (audio::GameAudio), as an engine meets
// it: the player's volumes and surround from the game's settings, the
// output started and stopped, and none without an audio device.
//
//   reluva-tests common.unit.game_audio

#include "audio/game_audio.h"
#include "common/headless_system.h"
#include "common/settings.h"
#include "tests/support/test.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;

namespace {

// An audio device of `channels`, whose output is pulled by hand.
class Device : public HeadlessSystem {
public:
    explicit Device(int channels = 2) : _channels(channels) {}
    Error startAudio(AudioCallback callback) override { return startAudioChannels(2, std::move(callback)); }
    Error startAudioChannels(int channels, AudioCallback callback) override {
        opened = channels;
        _callback = std::move(callback);
        return Error::success();
    }
    void stopAudio() override {
        ++stops;
        _callback = nullptr;
    }
    int audioRate() const override { return 22050; }
    int audioDeviceChannels() const override { return _channels; }
    /** `frames` of what's heard, `opened` samples a frame. */
    std::vector<int16_t> pull(int frames) {
        std::vector<int16_t> out(size_t(frames) * size_t(opened));
        if (_callback)
            _callback(out.data(), frames);
        return out;
    }

    int opened = 0;
    int stops = 0;

private:
    const int _channels;
    AudioCallback _callback;
};

std::shared_ptr<const audio::Sound> steady(int16_t value) {
    auto sound = std::make_shared<audio::Sound>();
    sound->rate = 22050;
    sound->channels = 1;
    sound->samples.assign(64, value);
    return sound;
}

// The left channel of one sound of `type`, played alone.
int heardOf(Device &device, audio::GameAudio &sound, audio::SoundType type) {
    sound.mixer().stopAll();
    sound.mixer().play(steady(1000), type);
    return device.pull(1)[0];
}

// Each type at the player's volume for it, times the master volume and
// the game's own for the type.
void testVolumes() {
    Device device;
    audio::GameAudio sound(device, {{settings::kMasterVolume, "50"},
                                    {settings::kMusicVolume, "50"},
                                    {settings::kSpeechVolume, "0"},
                                    {settings::kEffectsVolume, "200"}});
    CHECK(sound.heard() == &sound.mixer() && device.opened == 2);
    CHECK(heardOf(device, sound, audio::SoundType::kMusic) == 250);
    CHECK(heardOf(device, sound, audio::SoundType::kSpeech) == 0);
    CHECK(heardOf(device, sound, audio::SoundType::kEffects) == 1000);
    // The game's own menu halving its music: a share of the player's.
    sound.mixer().setTypeVolume(audio::SoundType::kMusic, audio::kMaxVolume / 2);
    CHECK(heardOf(device, sound, audio::SoundType::kMusic) == 125);
    CHECK(sound.mixer().playerVolume(audio::SoundType::kMusic) == audio::kMaxVolume / 2);
    // None set: every type as the game plays it.
    Device plain;
    audio::GameAudio full(plain, {});
    CHECK(heardOf(plain, full, audio::SoundType::kSpeech) == 1000);
    // The player's resampling, or each sound's own where it's the default.
    CHECK(!full.mixer().resampling());
    Device cubic;
    audio::GameAudio smooth(cubic, {{settings::kResampling, "cubic"}});
    CHECK(smooth.mixer().resampling() == audio::Resampling::kCubic);
    Device chosenDefault;
    audio::GameAudio asMade(chosenDefault, {{settings::kResampling, "default"}});
    CHECK(!asMade.mixer().resampling());
}

// Stopped once, before the mixer goes: by stop(), or as it's destroyed.
void testStopped() {
    Device device;
    {
        audio::GameAudio sound(device, {});
        CHECK(device.stops == 0);
        sound.stop();
        CHECK(device.stops == 1 && !sound.heard());
    }
    CHECK(device.stops == 1);
    { audio::GameAudio sound(device, {}); }
    CHECK(device.stops == 2);
}

// Without a device the game plays unheard: a mixer all the same, and
// nothing to stop.
void testNoDevice() {
    HeadlessSystem none;
    audio::GameAudio sound(none, {{settings::kMasterVolume, "50"}});
    CHECK(!sound.heard() && sound.error());
    CHECK(sound.mixer().masterVolume() == audio::kMaxVolume / 2);
}

// Surround, the player's: Pro Logic to as many speakers as the device has,
// headphones folded back to two.
void testSurround() {
    Device six(6);
    {
        audio::GameAudio sound(six, {{settings::kSurround, "prologic"}});
        CHECK(six.opened == 6 && sound.heard());
    }
    Device two(2);
    {
        audio::GameAudio sound(two, {{settings::kSurround, "headphones"}});
        CHECK(two.opened == 2 && sound.heard());
    }
    Device off(6);
    {
        audio::GameAudio sound(off, {});
        CHECK(off.opened == 2);
    }
}

const test::Suite kSuite("common.unit.game_audio",
                         {
                             {"volumes", [](const std::filesystem::path &) { testVolumes(); }},
                             {"stopped", [](const std::filesystem::path &) { testStopped(); }},
                             {"no device", [](const std::filesystem::path &) { testNoDevice(); }},
                             {"surround", [](const std::filesystem::path &) { testSurround(); }},
                         });

} // namespace
