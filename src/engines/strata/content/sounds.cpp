// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's own sound effects, made by synthesis: tones swept in pitch,
// filtered noise and a crude voice, each shaped by an envelope
// (docs/engines/strata/systems/content.md).

#include "engines/strata/content/sounds.h"

#include "audio/decode.h"
#include "common/fs.h"
#include "common/maths.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>

namespace reluva::strata {

namespace {

constexpr int kRate = 22050;
// What a sound file may be, in the order one is looked for.
constexpr const char *kExtensions[] = {".wav", ".ogg", ".flac", ".mp3", ".voc"};
constexpr float kTwoPi = 6.2831853f;

enum class Wave { kSine, kSquare, kSaw, kTriangle };

struct Noise {
    uint32_t state;
    float operator()() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return float(state) / 2147483648.0f - 1.0f;
    }
};

// Sound being made: samples from -1 to 1 (more where parts overlap; norm() scales it).
class Clip {
public:
    explicit Clip(float seconds) : _s(size_t(seconds * kRate), 0.0f) {}

    // How loud at `t` seconds into a part of `length`: up over `attack`, then falling by `decay` a second.
    static float envelope(float t, float length, float attack, float decay) {
        float e = attack > 0 && t < attack ? t / attack : 1.0f;
        e *= maths::exp(-decay * std::max(0.0f, t - attack));
        const float tail = length - t;
        if (tail < 0.005f)
            e *= std::max(0.0f, tail / 0.005f);
        return e;
    }

    void tone(float start, float length, Wave wave, float f0, float f1, float amp, float attack, float decay,
              float vibHz = 0, float vibDepth = 0) {
        double phase = 0;
        const size_t a = size_t(start * kRate);
        const size_t n = size_t(length * kRate);
        for (size_t i = 0; i < n && a + i < _s.size(); ++i) {
            const float t = float(i) / kRate;
            const float x = t / length;
            float f = f0 * maths::pow(f1 / f0, x);
            if (vibHz > 0)
                f *= 1 + vibDepth * maths::sin(kTwoPi * vibHz * t);
            phase += double(f) / kRate;
            const float p = float(phase - std::floor(phase));
            float v = 0;
            switch (wave) {
            case Wave::kSine:
                v = maths::sin(kTwoPi * p);
                break;
            case Wave::kSquare:
                v = p < 0.5f ? 0.7f : -0.7f;
                break;
            case Wave::kSaw:
                v = 2 * p - 1;
                break;
            case Wave::kTriangle:
                v = p < 0.5f ? 4 * p - 1 : 3 - 4 * p;
                break;
            }
            _s[a + i] += v * amp * envelope(t, length, attack, decay);
        }
    }

    // White noise through a low-pass filter whose corner sweeps from c0 to c1 Hz.
    void noise(float start, float length, float amp, float attack, float decay, float c0, float c1, uint32_t seed = 1) {
        Noise rng{seed * 2654435761u + 1};
        float low = 0;
        float low2 = 0;
        const size_t a = size_t(start * kRate);
        const size_t n = size_t(length * kRate);
        for (size_t i = 0; i < n && a + i < _s.size(); ++i) {
            const float t = float(i) / kRate;
            const float corner = c0 * maths::pow(c1 / c0, t / length);
            const float k = 1 - maths::exp(-kTwoPi * corner / kRate);
            const float white = rng();
            low += k * (white - low);
            low2 += k * (low - low2);
            _s[a + i] += low2 * amp * 2.2f * envelope(t, length, attack, decay);
        }
    }

    // A voice: a buzz at a pitch sliding from p0 to p1, through two resonances (its vowel).
    void voice(float start, float length, float p0, float p1, float formant1, float formant2, float amp, float rough,
               float attack, float decay, uint32_t seed = 3) {
        std::vector<float> buzz(size_t(length * kRate), 0.0f);
        Noise rng{seed * 747796405u + 7};
        double phase = 0;
        for (size_t i = 0; i < buzz.size(); ++i) {
            const float t = float(i) / kRate;
            float f = p0 * maths::pow(p1 / p0, t / length);
            f *= 1 + 0.03f * maths::sin(kTwoPi * 6 * t);
            phase += double(f) / kRate;
            const float p = float(phase - std::floor(phase));
            buzz[i] = (2 * p - 1) * (1 - rough) + rng() * rough;
        }
        const size_t a = size_t(start * kRate);
        for (float formant : {formant1, formant2}) {
            // A two-pole resonator at the formant.
            const float r = 0.97f;
            const float c = 2 * r * maths::cos(kTwoPi * formant / kRate);
            float y1 = 0;
            float y2 = 0;
            for (size_t i = 0; i < buzz.size() && a + i < _s.size(); ++i) {
                const float y = buzz[i] * (1 - r) + c * y1 - r * r * y2;
                y2 = y1;
                y1 = y;
                const float t = float(i) / kRate;
                _s[a + i] += y * amp * 3 * envelope(t, length, attack, decay);
            }
        }
    }

    std::shared_ptr<audio::Sound> finish(float peak = 0.85f) const {
        float most = 1e-6f;
        for (float v : _s)
            most = std::max(most, std::fabs(v));
        auto out = std::make_shared<audio::Sound>();
        out->rate = kRate;
        out->channels = 1;
        out->samples.resize(_s.size());
        for (size_t i = 0; i < _s.size(); ++i)
            out->samples[i] = int16_t(std::clamp(_s[i] / most * peak, -1.0f, 1.0f) * 32767);
        return out;
    }

private:
    std::vector<float> _s;
};

std::shared_ptr<audio::Sound> make(Sound s) {
    switch (s) {
    case Sound::kNone:
    case Sound::kCount:
        break;
    case Sound::kPistol: {
        Clip c(0.3f);
        c.noise(0, 0.25f, 1, 0.001f, 18, 6000, 900, 1);
        c.tone(0, 0.18f, Wave::kSine, 180, 60, 0.8f, 0.001f, 20);
        return c.finish();
    }
    case Sound::kShotgun: {
        Clip c(0.7f);
        c.noise(0, 0.6f, 1, 0.001f, 7, 5000, 400, 2);
        c.tone(0, 0.3f, Wave::kSine, 140, 40, 1, 0.001f, 10);
        c.noise(0.42f, 0.08f, 0.3f, 0.001f, 30, 3000, 2000, 3); // the pump
        c.noise(0.52f, 0.08f, 0.3f, 0.001f, 30, 2500, 1500, 4);
        return c.finish();
    }
    case Sound::kRifle: {
        Clip c(0.16f);
        c.noise(0, 0.14f, 1, 0.0005f, 30, 7000, 1500, 5);
        c.tone(0, 0.1f, Wave::kSine, 220, 90, 0.6f, 0.0005f, 30);
        return c.finish();
    }
    case Sound::kPlasma: {
        Clip c(0.35f);
        c.tone(0, 0.32f, Wave::kSaw, 1400, 300, 0.6f, 0.002f, 8, 40, 0.05f);
        c.tone(0, 0.32f, Wave::kSine, 900, 200, 0.6f, 0.002f, 6);
        c.noise(0, 0.1f, 0.3f, 0.001f, 30, 8000, 3000, 6);
        return c.finish(0.7f);
    }
    case Sound::kRocket: {
        Clip c(0.7f);
        c.noise(0, 0.65f, 1, 0.03f, 3, 400, 2500, 7);
        c.tone(0, 0.2f, Wave::kSine, 120, 50, 0.7f, 0.001f, 12);
        return c.finish();
    }
    case Sound::kExplode: {
        Clip c(1.4f);
        c.noise(0, 1.35f, 1, 0.002f, 3.2f, 2500, 120, 8);
        c.tone(0, 0.6f, Wave::kSine, 90, 30, 1, 0.002f, 4);
        c.noise(0.05f, 0.5f, 0.4f, 0.01f, 6, 6000, 800, 9);
        return c.finish(0.95f);
    }
    case Sound::kPunch: {
        Clip c(0.15f);
        c.tone(0, 0.14f, Wave::kSine, 160, 50, 1, 0.001f, 25);
        c.noise(0, 0.05f, 0.5f, 0.001f, 60, 3000, 600, 10);
        return c.finish();
    }
    case Sound::kPlayerPain: {
        Clip c(0.3f);
        c.voice(0, 0.28f, 190, 130, 600, 1100, 1, 0.25f, 0.01f, 6, 11);
        return c.finish(0.8f);
    }
    case Sound::kPlayerDeath: {
        Clip c(1.0f);
        c.voice(0, 0.95f, 220, 80, 700, 1200, 1, 0.3f, 0.02f, 2.5f, 12);
        return c.finish(0.85f);
    }
    case Sound::kOof: {
        Clip c(0.16f);
        c.voice(0, 0.15f, 130, 100, 450, 900, 1, 0.2f, 0.005f, 12, 13);
        return c.finish(0.6f);
    }
    case Sound::kNoWay: {
        Clip c(0.35f);
        c.tone(0, 0.14f, Wave::kSquare, 220, 220, 0.6f, 0.002f, 4);
        c.tone(0.16f, 0.16f, Wave::kSquare, 165, 165, 0.6f, 0.002f, 4);
        return c.finish(0.5f);
    }
    case Sound::kItem: {
        Clip c(0.16f);
        c.tone(0, 0.07f, Wave::kTriangle, 880, 880, 0.8f, 0.002f, 10);
        c.tone(0.06f, 0.09f, Wave::kTriangle, 1320, 1320, 0.8f, 0.002f, 14);
        return c.finish(0.55f);
    }
    case Sound::kWeaponUp: {
        Clip c(0.3f);
        c.noise(0, 0.05f, 1, 0.001f, 50, 5000, 2000, 14);
        c.tone(0, 0.05f, Wave::kSquare, 600, 400, 0.3f, 0.001f, 50);
        c.noise(0.15f, 0.06f, 1, 0.001f, 45, 4000, 1500, 15);
        c.tone(0.15f, 0.06f, Wave::kSquare, 500, 300, 0.3f, 0.001f, 45);
        return c.finish(0.6f);
    }
    case Sound::kPowerup: {
        Clip c(0.6f);
        const float notes[] = {523, 659, 784, 1047};
        for (int i = 0; i < 4; ++i)
            c.tone(float(i) * 0.1f, 0.25f, Wave::kTriangle, notes[i], notes[i], 0.6f, 0.003f, 6, 6, 0.01f);
        return c.finish(0.6f);
    }
    case Sound::kDoorOpen:
    case Sound::kDoorClose: {
        const bool open = s == Sound::kDoorOpen;
        Clip c(0.9f);
        c.tone(0, 0.85f, Wave::kSaw, open ? 55 : 75, open ? 75 : 50, 0.5f, 0.05f, 0.6f, 9, 0.05f);
        c.noise(0, 0.85f, 0.6f, 0.05f, 0.8f, open ? 300 : 500, open ? 700 : 250, 16);
        c.noise(0.78f, 0.1f, 0.8f, 0.001f, 30, 1500, 300, 17); // the stop
        return c.finish(0.7f);
    }
    case Sound::kLift: {
        Clip c(0.7f);
        c.tone(0, 0.65f, Wave::kSaw, 70, 70, 0.4f, 0.05f, 0.5f, 12, 0.04f);
        c.noise(0, 0.65f, 0.5f, 0.05f, 0.5f, 400, 400, 18);
        return c.finish(0.6f);
    }
    case Sound::kLiftStop: {
        Clip c(0.25f);
        c.noise(0, 0.2f, 1, 0.001f, 18, 1800, 250, 19);
        c.tone(0, 0.15f, Wave::kSine, 90, 50, 0.8f, 0.001f, 20);
        return c.finish(0.7f);
    }
    case Sound::kSwitch: {
        Clip c(0.12f);
        c.noise(0, 0.03f, 1, 0.0005f, 80, 6000, 3000, 20);
        c.tone(0.03f, 0.08f, Wave::kSquare, 1200, 900, 0.4f, 0.001f, 40);
        return c.finish(0.6f);
    }
    case Sound::kTeleport: {
        Clip c(1.0f);
        for (int i = 0; i < 4; ++i)
            c.tone(float(i) * 0.04f, 0.9f, Wave::kSine, 200.0f * float(i + 1), 1600.0f * float(i + 1), 0.4f, 0.05f, 2,
                   11, 0.04f);
        c.noise(0, 0.9f, 0.4f, 0.1f, 2, 2000, 8000, 21);
        return c.finish(0.7f);
    }
    case Sound::kSecret: {
        Clip c(0.9f);
        const float notes[] = {659, 831, 988};
        for (int i = 0; i < 3; ++i)
            c.tone(float(i) * 0.12f, 0.6f, Wave::kSine, notes[i], notes[i], 0.6f, 0.005f, 3);
        return c.finish(0.6f);
    }
    case Sound::kHumanSight: {
        Clip c(0.45f);
        c.voice(0, 0.42f, 140, 190, 700, 1200, 1, 0.3f, 0.02f, 3, 22);
        return c.finish(0.8f);
    }
    case Sound::kHumanPain: {
        Clip c(0.3f);
        c.voice(0, 0.28f, 170, 120, 650, 1000, 1, 0.3f, 0.005f, 7, 23);
        return c.finish(0.8f);
    }
    case Sound::kHumanDeath: {
        Clip c(0.8f);
        c.voice(0, 0.75f, 200, 70, 650, 1050, 1, 0.35f, 0.01f, 3, 24);
        return c.finish(0.85f);
    }
    case Sound::kDroneSight: {
        Clip c(0.6f);
        c.tone(0, 0.25f, Wave::kSquare, 600, 1200, 0.4f, 0.005f, 2, 20, 0.05f);
        c.tone(0.28f, 0.28f, Wave::kSquare, 1200, 600, 0.4f, 0.005f, 2, 20, 0.05f);
        return c.finish(0.5f);
    }
    case Sound::kDronePain: {
        Clip c(0.25f);
        c.tone(0, 0.22f, Wave::kSaw, 900, 250, 0.6f, 0.001f, 8, 60, 0.2f);
        c.noise(0, 0.1f, 0.5f, 0.001f, 30, 8000, 4000, 25);
        return c.finish(0.6f);
    }
    case Sound::kDroneDeath: {
        Clip c(1.0f);
        c.tone(0, 0.6f, Wave::kSaw, 1000, 80, 0.5f, 0.001f, 3, 30, 0.1f);
        c.noise(0.1f, 0.85f, 1, 0.005f, 4, 3000, 200, 26);
        return c.finish(0.8f);
    }
    case Sound::kBeastSight: {
        Clip c(0.9f);
        c.voice(0, 0.85f, 90, 70, 400, 800, 1, 0.6f, 0.05f, 1.5f, 27);
        c.noise(0, 0.85f, 0.4f, 0.05f, 1.5f, 1200, 500, 28);
        return c.finish(0.85f);
    }
    case Sound::kBeastPain: {
        Clip c(0.35f);
        c.voice(0, 0.33f, 120, 90, 450, 900, 1, 0.55f, 0.005f, 6, 29);
        return c.finish(0.8f);
    }
    case Sound::kBeastDeath: {
        Clip c(1.2f);
        c.voice(0, 1.15f, 110, 45, 400, 750, 1, 0.6f, 0.02f, 1.8f, 30);
        c.noise(0.2f, 0.9f, 0.4f, 0.05f, 2, 800, 200, 31);
        return c.finish(0.85f);
    }
    case Sound::kBruteSight: {
        Clip c(1.2f);
        c.voice(0, 1.1f, 60, 50, 300, 650, 1, 0.5f, 0.08f, 1.2f, 32);
        c.tone(0, 1.1f, Wave::kSaw, 40, 38, 0.4f, 0.1f, 1, 7, 0.05f);
        return c.finish(0.9f);
    }
    case Sound::kBruteDeath: {
        Clip c(1.8f);
        c.voice(0, 1.2f, 70, 30, 300, 600, 1, 0.5f, 0.02f, 1.5f, 33);
        c.noise(0.3f, 1.4f, 0.9f, 0.01f, 2.2f, 2000, 100, 34);
        return c.finish(0.95f);
    }
    case Sound::kActive: {
        Clip c(0.5f);
        c.voice(0, 0.45f, 80, 75, 350, 700, 0.6f, 0.7f, 0.1f, 2, 35);
        return c.finish(0.45f);
    }
    case Sound::kClaw: {
        Clip c(0.2f);
        c.noise(0, 0.18f, 1, 0.01f, 12, 1500, 6000, 36);
        return c.finish(0.7f);
    }
    case Sound::kBolt: {
        Clip c(0.3f);
        c.tone(0, 0.28f, Wave::kSquare, 1500, 400, 0.5f, 0.001f, 7, 50, 0.1f);
        return c.finish(0.55f);
    }
    case Sound::kSplash: {
        Clip c(0.4f);
        c.noise(0, 0.38f, 1, 0.001f, 8, 7000, 1500, 37);
        c.tone(0, 0.15f, Wave::kSine, 400, 100, 0.4f, 0.001f, 20);
        return c.finish(0.6f);
    }
    case Sound::kBreak: {
        // A crack, then pieces falling: noise bursts, brighter first, that ring a little.
        Clip c(0.7f);
        c.noise(0, 0.12f, 1, 0.001f, 18, 6000, 2500, 38);
        c.noise(0.08f, 0.55f, 0.5f, 0.01f, 6, 4000, 800, 39);
        c.tone(0, 0.3f, Wave::kSine, 2600, 1900, 0.15f, 0.001f, 12);
        c.tone(0.05f, 0.25f, Wave::kSine, 3400, 3100, 0.1f, 0.001f, 14);
        return c.finish(0.7f);
    }
    case Sound::kMessage: {
        Clip c(0.25f);
        c.tone(0, 0.08f, Wave::kSquare, 1047, 1047, 0.4f, 0.001f, 5);
        c.tone(0.11f, 0.1f, Wave::kSquare, 1397, 1397, 0.4f, 0.001f, 5);
        return c.finish(0.4f);
    }
    case Sound::kMenu: {
        Clip c(0.05f);
        c.tone(0, 0.04f, Wave::kSquare, 900, 900, 0.4f, 0.001f, 30);
        return c.finish(0.35f);
    }
    case Sound::kMenuChoose: {
        Clip c(0.18f);
        c.tone(0, 0.06f, Wave::kSquare, 660, 660, 0.4f, 0.001f, 10);
        c.tone(0.07f, 0.1f, Wave::kSquare, 990, 990, 0.4f, 0.001f, 10);
        return c.finish(0.4f);
    }
    }
    auto silent = std::make_shared<audio::Sound>();
    silent->rate = kRate;
    silent->channels = 1;
    silent->samples.assign(16, 0);
    return silent;
}

} // namespace

const char *builtInCaption(Sound s) {
    // What a player who can't hear it would want to know: what made it, and what's happening.
    static constexpr std::array kCaptions = {
        "",
        "Pistol fires",
        "Scattergun fires",
        "Rifle fires",
        "Plasma fires",
        "Rocket fires",
        "Explosion",
        "Punch",
        "You're hurt",
        "You die",
        "Thud",
        "Locked",
        "Item picked up",
        "Weapon picked up",
        "Power picked up",
        "Door opens",
        "Door closes",
        "Lift moves",
        "Lift stops",
        "Switch",
        "Teleport",
        "Secret found",
        "Soldier alerted",
        "Soldier hurt",
        "Soldier dies",
        "Drone alerted",
        "Drone hurt",
        "Drone dies",
        "Beast growls",
        "Beast hurt",
        "Beast dies",
        "Brute roars",
        "Brute dies",
        "Monster nearby",
        "Claws slash",
        "Bolt fired",
        "Bolt hits",
        "Something breaks",
        "",
        "",
        "",
    };
    static_assert(kCaptions.size() == size_t(Sound::kCount));
    return size_t(s) < kCaptions.size() ? kCaptions[size_t(s)] : "";
}

SoundBank::SoundBank() {
    for (size_t i = 0; i < size_t(Sound::kCount); ++i) {
        _sounds.push_back(make(Sound(i)));
        _names.emplace_back(soundName(Sound(i)));
        _captions.emplace_back(builtInCaption(Sound(i)));
    }
}

std::vector<std::string> soundNames(const std::filesystem::path &dir) {
    std::vector<std::string> names;
    for (size_t i = 0; i < size_t(Sound::kCount); ++i)
        names.emplace_back(soundName(Sound(i)));
    std::vector<std::string> added;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec))
            continue;
        const std::string ext = text::toLower(it->path().extension().string());
        if (std::find(std::begin(kExtensions), std::end(kExtensions), ext) == std::end(kExtensions))
            continue;
        const std::string name = text::toLower(it->path().stem().string());
        if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end() &&
            std::find(added.begin(), added.end(), name) == added.end())
            added.push_back(name);
    }
    // Sorted, as a folder's listing comes in no order: a sound's number mustn't hang on the system.
    std::stable_sort(added.begin(), added.end());
    const size_t room = size_t(UINT16_MAX) - names.size();
    if (added.size() > room)
        added.resize(room);
    names.insert(names.end(), added.begin(), added.end());
    return names;
}

void SoundBank::loadFolder(const std::filesystem::path &dir, std::vector<std::string> &warnings) {
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec))
        return;
    _names = soundNames(dir);
    _sounds.resize(_names.size(), _sounds[0]);
    _captions.resize(_names.size());
    if (const auto captions = fs::findFile(dir, kCaptionsFile))
        loadCaptions(*captions, warnings);
    for (size_t i = 1; i < _names.size(); ++i) {
        for (const char *ext : kExtensions) {
            const auto found = fs::findFile(dir, _names[i] + ext);
            if (!found)
                continue;
            const std::filesystem::path &file = *found;
            std::ifstream in(file, std::ios::binary);
            std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            auto sound = std::make_shared<audio::Sound>();
            if (Error e = audio::decodeSound(data, *sound)) {
                warnings.push_back(file.filename().string() + ": " + e.message);
                continue;
            }
            _sounds[i] = std::move(sound);
            break;
        }
    }
}

void SoundBank::loadCaptions(const std::filesystem::path &file, std::vector<std::string> &warnings) {
    std::ifstream in(file);
    std::string line;
    for (int number = 1; std::getline(in, line); ++number) {
        const std::string t = text::trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';')
            continue;
        const size_t eq = t.find('=');
        const std::string where = std::string(kCaptionsFile) + " line " + std::to_string(number) + ": ";
        if (eq == std::string::npos) {
            warnings.push_back(where + "not name=Caption");
            continue;
        }
        const std::string name = text::toLower(text::trim(t.substr(0, eq)));
        const auto it = std::find(_names.begin(), _names.end(), name);
        if (name.empty() || it == _names.begin() || it == _names.end()) {
            warnings.push_back(where + "no sound named " + name);
            continue;
        }
        std::string caption = text::trim(t.substr(eq + 1));
        // Cut at a whole character, not within one's bytes.
        if (caption.size() > kMaxCaption) {
            size_t at = kMaxCaption;
            while (at > 0 && (uint8_t(caption[at]) & 0xc0) == 0x80)
                --at;
            caption.resize(at);
        }
        _captions[size_t(it - _names.begin())] = std::move(caption);
    }
}

} // namespace reluva::strata
