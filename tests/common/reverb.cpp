// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The reverb (audio/reverb.h) and the mixer's filters and reverb send,
// on synthetic signals.

#include "audio/mixer.h"
#include "audio/reverb.h"
#include "tests/support/test.h"

#include <filesystem>

#include <cmath>
#include <memory>
#include <vector>

namespace {

using namespace reluva::audio;

constexpr int kRate = 44100;

// The reverb's answer to a single impulse, `seconds` long, stereo.
std::vector<float> impulseResponse(const ReverbSettings &s, float seconds) {
    Reverb reverb(kRate);
    reverb.set(s);
    const int frames = int(seconds * kRate);
    std::vector<float> send(size_t(frames), 0.0f);
    send[0] = 10000.0f;
    std::vector<float> out(size_t(frames) * 2, 0.0f);
    reverb.process(send.data(), out.data(), frames);
    return out;
}

// Its energy from `from` to `to` seconds, in dB.
double energyDb(const std::vector<float> &out, double from, double to) {
    double sum = 1e-12;
    for (size_t i = size_t(from * kRate); i < size_t(to * kRate) && i * 2 + 1 < out.size(); ++i)
        sum += double(out[i * 2]) * out[i * 2] + double(out[i * 2 + 1]) * out[i * 2 + 1];
    return 10.0 * std::log10(sum);
}

void testLevels() {
    CHECK(millibelGain(0) == 1.0f);
    CHECK(std::abs(millibelGain(-2000) - 0.1f) < 1e-6f);
    CHECK(millibelGain(-10000) == 0.0f);
}

void testDecay() {
    // Nothing before the reflections' delay; then 60 dB lost over the
    // decay time (30 dB over half of it, give or take the network's
    // ripple).
    ReverbSettings s;
    s.decayTime = 1.0f;
    s.decayHFRatio = 1.0f;
    s.reflectionsDelay = 0.02f;
    const std::vector<float> out = impulseResponse(s, 1.2f);
    CHECK(energyDb(out, 0, 0.019) < -100);
    CHECK(energyDb(out, 0.019, 0.03) > 0);
    const double drop = energyDb(out, 0.3, 0.4) - energyDb(out, 0.8, 0.9);
    CHECK(drop > 24 && drop < 36);
    // The highs die sooner with a lower HF ratio.
    s.decayHFRatio = 0.3f;
    CHECK(energyDb(impulseResponse(s, 1.2f), 0.6, 0.7) < energyDb(out, 0.6, 0.7) - 3);
}

void testLonger() {
    // A longer decay is longer, not louder at its start.
    ReverbSettings s;
    s.decayTime = 1.0f;
    const double shortStart = energyDb(impulseResponse(s, 0.2f), 0.05, 0.15);
    s.decayTime = 4.0f;
    const std::vector<float> longer = impulseResponse(s, 1.0f);
    CHECK(std::abs(energyDb(longer, 0.05, 0.15) - shortStart) < 6);
    // A room at -10000 mB is silent.
    s.room = -10000;
    CHECK(energyDb(impulseResponse(s, 0.5f), 0, 0.5) < -100);
}

void testMixerSend() {
    // A sound with a filter that keeps it as it is plays as without one;
    // with a room path and a reverb, it rings on after it ends.
    auto sound = std::make_shared<Sound>();
    sound->rate = kRate;
    sound->channels = 1;
    sound->samples.assign(4410, 0);
    for (size_t i = 0; i < sound->samples.size(); ++i)
        sound->samples[i] = int16_t(i % 50 < 25 ? 8000 : -8000);
    std::vector<int16_t> plain(8820 * 2);
    std::vector<int16_t> kept(8820 * 2);
    {
        Mixer m(kRate);
        m.play(sound, SoundType::kEffects);
        m.mix(plain.data(), 8820);
    }
    {
        Mixer m(kRate);
        m.setRoomPaths(m.play(sound, SoundType::kEffects), Mixer::RoomPaths{});
        m.mix(kept.data(), 8820);
    }
    CHECK(plain == kept);
    Mixer m(kRate);
    ReverbSettings s;
    m.setRoom(&s);
    m.setRoomPaths(m.play(sound, SoundType::kEffects), Mixer::RoomPaths{1, 1, 1, 1});
    std::vector<int16_t> wet(8820 * 2);
    m.mix(wet.data(), 8820);
    int64_t tail = 0;
    for (size_t i = 4410 * 2 + 400; i < wet.size(); ++i)
        tail += std::abs(wet[i]);
    CHECK(tail > 0);
    // Above the HF reference the direct path's high gain rules.
    Mixer muffled(kRate);
    muffled.setRoomPaths(muffled.play(sound, SoundType::kEffects), Mixer::RoomPaths{1, 0, 0, 0});
    std::vector<int16_t> low(8820 * 2);
    muffled.mix(low.data(), 8820);
    int64_t plainSum = 0;
    int64_t lowSum = 0;
    for (size_t i = 0; i < 4410 * 2; ++i) {
        plainSum += std::abs(plain[i]);
        lowSum += std::abs(low[i]);
    }
    CHECK(lowSum < plainSum && lowSum > plainSum / 10);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.reverb",
                                        {
                                            {"levels", [](const std::filesystem::path &) { testLevels(); }},
                                            {"decay", [](const std::filesystem::path &) { testDecay(); }},
                                            {"longer", [](const std::filesystem::path &) { testLonger(); }},
                                            {"mixer send", [](const std::filesystem::path &) { testMixerSend(); }},
                                        });
