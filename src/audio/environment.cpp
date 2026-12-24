// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A feedback delay network, as published, set to the levels and times
// Creative's documentation defines an environment by
// (docs/common/audio/environments.md).

#include "audio/environment.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>

namespace reluva::audio {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kHigh = 5000;        // Hz, where "high" levels are given
constexpr double kSpeedOfSound = 343; // metres a second
constexpr double kPastSeconds = 0.5;  // more than the longest delays together
// The network's lines, in milliseconds: no two share a rhythm.
constexpr double kLineMs[] = {23.3, 28.9, 33.1, 38.7, 43.9, 50.3, 56.9, 63.7};
constexpr double kDiffuserMs[] = {7.7, 3.1};
// Where each speaker hears the first reflections, from the first of them
// (0) to the reverberation (1), and how loud beside each other.
constexpr double kTapAt[2][4] = {{0, 0.21, 0.43, 0.68}, {0, 0.13, 0.52, 0.83}};
constexpr double kTapLevel[4] = {0.7, 0.5, 0.4, 0.32}; // their squares come to 1

// As Creative's EFX-Util.h gives EAX's own: room, room high, decay time and
// ratio, reflections and delay, reverb and delay, diffusion, air, limit,
// room rolloff, size.
const Environment kNamed[kEnvironments] = {
    {-1000, -100, 1.49f, 0.83f, -2602, 0.007f, 200, 0.011f, 1, -5, true, 0, 7.5f},      // generic
    {-1000, -6000, 0.17f, 0.1f, -1204, 0.001f, 207, 0.002f, 1, -5, true, 0, 1.4f},      // padded cell
    {-1000, -454, 0.4f, 0.83f, -1646, 0.002f, 53, 0.003f, 1, -5, true, 0, 1.9f},        // room
    {-1000, -1200, 1.49f, 0.54f, -370, 0.007f, 1030, 0.011f, 1, -5, true, 0, 1.4f},     // bathroom
    {-1000, -6000, 0.5f, 0.1f, -1376, 0.003f, -1104, 0.004f, 1, -5, true, 0, 2.5f},     // living room
    {-1000, -300, 2.31f, 0.64f, -711, 0.012f, 83, 0.017f, 1, -5, true, 0, 11.6f},       // stone room
    {-1000, -476, 4.32f, 0.59f, -789, 0.02f, -289, 0.03f, 1, -5, true, 0, 21.6f},       // auditorium
    {-1000, -500, 3.92f, 0.7f, -1230, 0.02f, -2, 0.029f, 1, -5, true, 0, 19.6f},        // concert hall
    {-1000, 0, 2.91f, 1.3f, -602, 0.015f, -302, 0.022f, 1, -5, false, 0, 14.6f},        // cave
    {-1000, -698, 7.24f, 0.33f, -1166, 0.02f, 16, 0.03f, 1, -5, true, 0, 36.2f},        // arena
    {-1000, -1000, 10.05f, 0.23f, -602, 0.02f, 198, 0.03f, 1, -5, true, 0, 50.3f},      // hangar
    {-1000, -4000, 0.3f, 0.1f, -1831, 0.002f, -1630, 0.03f, 1, -5, true, 0, 1.9f},      // carpeted hallway
    {-1000, -300, 1.49f, 0.59f, -1219, 0.007f, 441, 0.011f, 1, -5, true, 0, 1.8f},      // hallway
    {-1000, -237, 2.7f, 0.79f, -1214, 0.013f, 395, 0.02f, 1, -5, true, 0, 13.5f},       // stone corridor
    {-1000, -270, 1.49f, 0.86f, -1204, 0.007f, -4, 0.011f, 0.3f, -5, true, 0, 7.5f},    // alley
    {-1000, -3300, 1.49f, 0.54f, -2560, 0.162f, -229, 0.088f, 0.3f, -5, true, 0, 38},   // forest
    {-1000, -800, 1.49f, 0.67f, -2273, 0.007f, -1691, 0.011f, 0.5f, -5, true, 0, 7.5f}, // city
    {-1000, -2500, 1.49f, 0.21f, -2780, 0.3f, -1434, 0.1f, 0.27f, -5, false, 0, 100},   // mountains
    {-1000, -1000, 1.49f, 0.83f, -10000, 0.061f, 500, 0.025f, 1, -5, true, 0, 17.5f},   // quarry
    {-1000, -2000, 1.49f, 0.5f, -2466, 0.179f, -1926, 0.1f, 0.21f, -5, true, 0, 42.5f}, // plain
    {-1000, 0, 1.65f, 1.5f, -1363, 0.008f, -1153, 0.012f, 1, -5, false, 0, 8.3f},       // parking lot
    {-1000, -1000, 2.81f, 0.14f, 429, 0.014f, 1023, 0.021f, 0.8f, -5, true, 0, 1.7f},   // sewer pipe
    {-1000, -4000, 1.49f, 0.1f, -449, 0.007f, 1700, 0.011f, 1, -5, true, 0, 1.8f},      // underwater
    {-1000, 0, 8.39f, 1.39f, -115, 0.002f, 985, 0.03f, 0.5f, -5, false, 0, 1.9f},       // drugged
    {-1000, -400, 17.23f, 0.56f, -1713, 0.02f, -613, 0.03f, 0.6f, -5, false, 0, 1.8f},  // dizzy
    {-1000, -151, 7.56f, 0.91f, -626, 0.02f, 774, 0.03f, 0.5f, -5, false, 0, 1},        // psychotic
};

// The same, as EAX 1.0's documentation lists its presets: volume, decay
// time, damping.
const SimpleEnvironment kSimple[kEnvironments] = {
    {0, 0.5f, 1.493f, 0.5f},       // generic
    {1, 0.25f, 0.1f, 0},           // padded cell
    {2, 0.417f, 0.4f, 0.666f},     // room
    {3, 0.653f, 1.499f, 0.166f},   // bathroom
    {4, 0.208f, 0.478f, 0},        // living room
    {5, 0.5f, 2.309f, 0.888f},     // stone room
    {6, 0.403f, 4.279f, 0.5f},     // auditorium
    {7, 0.5f, 3.961f, 0.5f},       // concert hall
    {8, 0.5f, 2.886f, 1.304f},     // cave
    {9, 0.361f, 7.284f, 0.332f},   // arena
    {10, 0.5f, 10, 0.3f},          // hangar
    {11, 0.153f, 0.259f, 2},       // carpeted hallway
    {12, 0.361f, 1.493f, 0},       // hallway
    {13, 0.444f, 2.697f, 0.638f},  // stone corridor
    {14, 0.25f, 1.752f, 0.776f},   // alley
    {15, 0.111f, 3.145f, 0.472f},  // forest
    {16, 0.111f, 2.767f, 0.224f},  // city
    {17, 0.194f, 7.841f, 0.472f},  // mountains
    {18, 1, 1.499f, 0.5f},         // quarry
    {19, 0.097f, 2.767f, 0.224f},  // plain
    {20, 0.208f, 1.652f, 1.5f},    // parking lot
    {21, 0.652f, 2.886f, 0.25f},   // sewer pipe
    {22, 1, 1.499f, 0},            // underwater
    {23, 0.875f, 8.392f, 1.388f},  // drugged
    {24, 0.139f, 17.234f, 0.666f}, // dizzy
    {25, 0.486f, 7.563f, 0.806f},  // psychotic
};

double fromLevel(double hundredths) {
    return hundredths <= -10000 ? 0.0 : maths::pow(10.0, hundredths / 2000);
}

double toLevel(double gain) {
    return gain <= 1e-5 ? -10000.0 : 2000 * maths::log10(gain);
}

// How far past its minimum distance a source is, as its rolloff has it.
double pastMinimum(const SourcePlace &place, double rolloff) {
    return std::max(place.distance - place.minDistance, 0.0) * std::max(rolloff, 0.0);
}

// How much of its power a directed source still gives, all round, as a
// gain: what a room makes of a source whose cone has `outside` behind it.
double givenAllRound(const SourcePlace &place, double outside) {
    const double inner = std::min(place.insideCone, place.outsideCone);
    if (place.outsideCone >= 360 || outside >= 0)
        return 1;
    constexpr int kSteps = 36;
    double power = 0;
    for (int i = 0; i < kSteps; ++i) {
        const double off = (i + 0.5) * kPi / kSteps; // from where it points
        const double angle = off * 360 / kPi;        // as the cone's angles are
        const double part = angle <= inner               ? 0
                            : angle >= place.outsideCone ? 1
                                                         : (angle - inner) / (place.outsideCone - inner);
        const double gain = fromLevel(outside * part);
        power += gain * gain * maths::sin(off) * kPi / kSteps / 2;
    }
    return std::sqrt(power);
}

} // namespace

// |1 - p| = ratio * |1 - p e^-jw|, solved for p.
double highPole(double ratio, int rate) {
    const double g = std::max(ratio, 1e-5) * std::max(ratio, 1e-5);
    if (std::fabs(g - 1) < 1e-9)
        return 0;
    const double c = maths::cos(2 * kPi * std::min(kHigh, rate * 0.45) / rate);
    const double half = (1 - g * c) / (1 - g);
    if (g > 1 && half > -1)
        return -0.99; // more than one pole can lift it: as much as it can
    const double root = std::sqrt(std::max(half * half - 1, 0.0));
    return g < 1 ? half - root : half + root;
}

const Environment &namedEnvironment(int number) {
    return kNamed[std::clamp(number, 0, kEnvironments - 1)];
}

Environment resized(const Environment &environment, float metres, const SizeScales &scales) {
    Environment e = environment;
    e.size = std::clamp(metres, 1.0f, 100.0f);
    const float times = e.size / std::max(environment.size, 1.0f);
    const double level = toLevel(times);
    if (scales.decayTime)
        e.decayTime = std::clamp(e.decayTime * times, 0.1f, 20.0f);
    // The walls are farther off, so what comes from them has spread more.
    if (scales.reflections && scales.reflectionsDelay)
        e.reflections = int32_t(std::clamp(e.reflections - level, -10000.0, 1000.0));
    if (scales.reflectionsDelay)
        e.reflectionsDelay = std::clamp(e.reflectionsDelay * times, 0.0f, 0.3f);
    // Its energy goes as the decay time over the room's volume.
    if (scales.reverb)
        e.reverb = int32_t(std::clamp(e.reverb - level * (scales.decayTime ? 2 : 3), -10000.0, 2000.0));
    if (scales.reverbDelay)
        e.reverbDelay = std::clamp(e.reverbDelay * times, 0.0f, 0.1f);
    return e;
}

const SimpleEnvironment &simpleEnvironment(int number) {
    return kSimple[std::clamp(number, 0, kEnvironments - 1)];
}

Environment environmentOf(const SimpleEnvironment &simple) {
    Environment e = namedEnvironment(simple.number);
    // Its own volume is the named environment's level.
    const double level = toLevel(std::clamp(simple.volume, 0.0f, 1.0f) / simpleEnvironment(simple.number).volume);
    e.room = level <= -10000 ? -10000 : int32_t(std::clamp(e.room + level, -10000.0, 0.0));
    e.decayTime = std::clamp(simple.decayTime, 0.1f, 20.0f);
    e.decayHighRatio = std::clamp(simple.damping, 0.1f, 2.0f);
    return e;
}

EnvironmentSends sendsOf(const Environment &environment, const EnvironmentSource &source, const SourcePlace *place) {
    double direct = source.direct;
    double directHigh = source.directHigh;
    double room = source.room;
    double roomHigh = source.roomHigh;
    double attenuation = 0;
    if (place) {
        attenuation = toLevel(place->attenuation);
        direct += source.obstruction * source.obstructionLowRatio + source.occlusion * source.occlusionLowRatio;
        const double occludedHigh = source.occlusion * (1 - source.occlusionLowRatio);
        directHigh += source.obstruction * (1 - source.obstructionLowRatio) + occludedHigh;
        room += source.occlusion * (source.occlusionLowRatio + source.occlusionRoomRatio);
        roomHigh += occludedHigh;

        const double air = environment.airAbsorptionHigh * source.airAbsorption * pastMinimum(*place, 1);
        directHigh += air;
        roomHigh += air;
        if (source.directHighAuto)
            directHigh += source.outsideHigh * place->outside;
        const double given = givenAllRound(*place, place->outsideVolume);
        if (source.roomHighAuto)
            roomHigh += toLevel(givenAllRound(*place, place->outsideVolume + source.outsideHigh) / given);
        if (source.roomAuto) {
            // The reverberation can't arrive before the sound itself would,
            // and has been dying away since it was made: 60 dB each decay
            // time.
            const double late = pastMinimum(*place, place->rolloff) / kSpeedOfSound;
            room += toLevel(given) - 6000 * late / std::max<double>(environment.decayTime, 0.1);
        }
        const double rolled = pastMinimum(*place, environment.roomRolloff + source.roomRolloff);
        if (rolled > 0 && place->minDistance > 0)
            room += toLevel(place->minDistance / (place->minDistance + rolled));
    }
    // Neither is ever louder than the source itself.
    return {fromLevel(std::min(direct, -attenuation)), fromLevel(std::min(directHigh, 0.0)),
            fromLevel(std::min(room, double(-environment.room))), fromLevel(std::min(roomHigh, 0.0))};
}

void EnvironmentReverb::resize() {
    const auto frames = [this](double seconds) { return std::max<size_t>(1, size_t(std::lround(seconds * _rate))); };
    _past.assign(frames(kPastSeconds), 0);
    _pastAt = 0;
    _roomDamping.last = 0;
    for (size_t i = 0; i < kDiffusers; ++i)
        _diffusers[i] = {std::vector<double>(frames(kDiffuserMs[i] / 1000), 0), 0, {}};
    for (size_t i = 0; i < kLines; ++i)
        _lines[i] = {std::vector<double>(frames(kLineMs[i] / 1000), 0), 0, {}};
}

void EnvironmentReverb::set(const Environment &e, int rate) {
    rate = std::max(rate, 1000);
    if (rate != _rate) {
        _rate = rate;
        resize();
    }
    const double reflectionsAt = std::clamp<double>(e.reflectionsDelay, 0, 0.3);
    const double reverbAfter = std::clamp<double>(e.reverbDelay, 0, 0.1);
    for (size_t side = 0; side < 2; ++side)
        for (size_t i = 0; i < kTaps; ++i)
            _taps[side][i] = size_t((reflectionsAt + reverbAfter * kTapAt[side][i]) * rate);
    _reverbFrom = size_t((reflectionsAt + reverbAfter) * rate);
    _roomDamping.gain = fromLevel(e.room);
    _roomDamping.pole = highPole(fromLevel(e.roomHigh), rate);
    _reflectionsGain = fromLevel(e.reflections);
    _diffusion = 0.7 * std::clamp<double>(e.diffusion, 0, 1);

    const double decay = std::clamp<double>(e.decayTime, 0.1, 20);
    double highDecay = decay * std::clamp<double>(e.decayHighRatio, 0.1, 2);
    if (e.limitHighDecay && e.airAbsorptionHigh < 0) // when the air alone would have taken 60 dB
        highDecay = std::min(highDecay, 6000 / (-e.airAbsorptionHigh * kSpeedOfSound));
    double kept = 0;
    for (Line &line : _lines) {
        const double seconds = double(line.frames.size()) / rate;
        const double gain = maths::pow(10.0, -3 * seconds / decay);
        const double high = maths::pow(10.0, -3 * seconds / highDecay);
        line.damping.gain = gain;
        // However much longer the high lasts, nothing may grow as it goes round.
        const double most = 0.9999;
        line.damping.pole = std::max(highPole(high / gain, rate), (gain - most) / (gain + most));
        kept += gain * gain / double(kLines);
    }
    // The level is of all its energy: what each time round keeps, summed,
    // for a speaker that hears an eighth of it.
    _reverbGain = fromLevel(e.reverb) * std::sqrt(double(kLines) * (1 - kept));
}

void EnvironmentReverb::add(const double *in, double *out, size_t frames) {
    if (!_rate)
        return;
    const auto past = [this](size_t back) { return _past[(_pastAt + _past.size() - back) % _past.size()]; };
    const double share = 1 / std::sqrt(double(kLines));
    for (size_t f = 0; f < frames; ++f) {
        double x = _roomDamping.run(in[f]);
        if (std::fabs(x) < 1e-12)
            x = _roomDamping.last = 0;
        _past[_pastAt] = x;
        for (size_t side = 0; side < 2; ++side)
            for (size_t i = 0; i < kTaps; ++i)
                out[2 * f + side] += _reflectionsGain * kTapLevel[i] * past(_taps[side][i]);

        double late = past(_reverbFrom);
        for (Line &d : _diffusers) { // all-passes: each echo made many
            double &oldest = d.frames[d.at];
            const double w = late + _diffusion * oldest;
            late = oldest - _diffusion * w;
            oldest = w;
            d.at = (d.at + 1) % d.frames.size();
        }
        double heard[kLines];
        double sum = 0;
        for (size_t i = 0; i < kLines; ++i) {
            heard[i] = _lines[i].frames[_lines[i].at];
            sum += heard[i];
        }
        double left = 0;
        double right = 0;
        for (size_t i = 0; i < kLines; ++i) {
            left += i & 1 ? -heard[i] : heard[i];
            right += i & 2 ? -heard[i] : heard[i];
            // Reflected about the lines' mean, which keeps their energy.
            const double round = heard[i] - 2 * sum / double(kLines);
            const double next = _lines[i].damping.run(round) + share * (i & 4 ? -late : late);
            _lines[i].frames[_lines[i].at] = std::fabs(next) < 1e-12 ? 0 : next;
            _lines[i].at = (_lines[i].at + 1) % _lines[i].frames.size();
        }
        out[2 * f] += _reverbGain * share * left;
        out[2 * f + 1] += _reverbGain * share * right;
        _pastAt = (_pastAt + 1) % _past.size();
    }
}

} // namespace reluva::audio
