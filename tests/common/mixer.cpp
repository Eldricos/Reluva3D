// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The mixer's additions for sound made at the output's rate: sounds
// queued one after another (SoundQueue), a sound's loop and rate, and an
// OutputStream; and its filters and reverb.
//
//   reluva-tests common.unit.mixer

#include "audio/environment.h"
#include "audio/mixer.h"
#include "audio/resample.h"
#include "audio/sound.h"
#include "audio/stream.h"
#include "common/maths.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

using namespace reluva;

namespace {

void testSoundQueue() {
    using namespace reluva::audio;
    auto mono = [](int rate, std::vector<int16_t> samples) {
        auto s = std::make_shared<Sound>();
        s->rate = rate;
        s->channels = 1;
        s->samples = std::move(samples);
        return s;
    };
    SoundQueue q;
    q.push(mono(22050, {100, 200, 300}), 7);
    q.push(mono(22050, {400, 500}), 8);
    CHECK(q.playing() == 7 && q.queued() == 2);
    int16_t out[12];
    q.read(out, 6, 22050);
    const int16_t expected[] = {100, 200, 300, 400, 500, 0};
    for (int i = 0; i < 6; ++i)
        CHECK(out[2 * i] == expected[i] && out[2 * i + 1] == expected[i]);
    CHECK(q.playing() == -1 && q.queued() == 0);

    // Two sounds played three times over between two others, all queued till
    // they're done; then a loop without end, broken as its second time round ends.
    SoundQueue looped;
    looped.push(mono(22050, {1}), 1);
    looped.push(mono(22050, {2, 3}), 2, {true, false, 3});
    looped.push(mono(22050, {4}), 3, {false, true, 0});
    looped.push(mono(22050, {5}), 4, {true, true, 0xffffffff});
    looped.push(mono(22050, {6}), 5);
    int16_t round[2 * 16];
    looped.read(round, 9, 22050);
    CHECK(looped.queued() == 4 && looped.playing() == 2 && looped.played() == 9);
    looped.read(round + 18, 3, 22050);
    looped.breakLoop();
    looped.read(round + 24, 4, 22050);
    const int16_t rounds[] = {1, 2, 3, 4, 2, 3, 4, 2, 3, 4, 5, 5, 6, 0, 0, 0};
    for (int i = 0; i < 16; ++i)
        CHECK(round[2 * i] == rounds[i]);
    CHECK(looped.queued() == 0 && looped.played() == 13);

    // At half the output rate: each frame twice, halfway between them.
    SoundQueue half;
    half.push(mono(11025, {0, 100}), 1);
    half.push(mono(11025, {200}), 2);
    half.read(out, 3, 22050);
    CHECK(out[0] == 0 && out[2] == 50 && out[4] == 100 && half.playing() == 1);
    half.read(out, 3, 22050);
    CHECK(out[0] == 150 && out[2] == 200 && out[4] == 200 && half.playing() == 2);

    // Played again, each time running into the next, until it's told not to.
    SoundQueue again;
    again.push(mono(11025, {0, 100}), 1, SoundQueue::Loop{true, true, 101});
    again.push(mono(11025, {300}), 2);
    again.read(out, 5, 22050);
    CHECK(out[4] == 100 && out[6] == 50 && out[8] == 0 && again.played() == 2);
    again.breakLoop();
    again.read(out, 5, 22050);
    CHECK(out[2] == 100 && out[4] == 200 && out[6] == 300 && again.playing() == 2);
    again.read(out, 1, 22050);
    CHECK(again.playing() == -1 && again.played() == 5);
}

std::shared_ptr<audio::Sound> mono(int rate, std::vector<int16_t> samples) {
    auto s = std::make_shared<audio::Sound>();
    s->rate = rate;
    s->channels = 1;
    s->samples = std::move(samples);
    return s;
}

// A loop: frames 1 and 2 over and over, after the first; then a sound at
// twice its rate.
void testLoopAndRate() {
    using namespace reluva::audio;
    Mixer m(22050);
    std::vector<int16_t> out(40);
    auto looped = mono(22050, {10, 20, 30, 40});
    looped->loopStart = 1, looped->loopEnd = 3;
    const SoundHandle l = m.play(looped, SoundType::kEffects, kMaxVolume, 0, true);
    m.mix(out.data(), 6);
    CHECK(out[0] == 10 && out[2] == 20 && out[4] == 30 && out[6] == 20 && out[8] == 30 && out[10] == 20);
    m.stop(l);
    // Twice the rate: every other frame.
    const SoundHandle r = m.play(mono(22050, {0, 10, 20, 30, 40, 50}), SoundType::kEffects);
    m.setRate(r, 2.0);
    m.mix(out.data(), 4);
    CHECK(out[0] == 0 && out[2] == 20 && out[4] == 40 && out[6] == 0 && !m.isPlaying(r));
}

// An OutputStream is asked for frames at the output rate, and scaled by its volumes.
void testOutputStream() {
    using namespace reluva::audio;
    Mixer m(22050);
    std::vector<int16_t> out(40);
    struct Ramp : OutputStream {
        int16_t next = 0;
        int16_t rate = 0;
        void read(int16_t *o, int frames, int r) override {
            rate = int16_t(r);
            for (int i = 0; i < frames; ++i, next += 100)
                o[2 * i] = o[2 * i + 1] = next;
        }
    };
    auto ramp = std::make_shared<Ramp>();
    const SoundHandle st = m.playOutput(ramp, SoundType::kEffects, kMaxVolume / 2);
    m.mix(out.data(), 3);
    CHECK(ramp->rate == 22050 && out[0] == 0 && out[2] == 50 && out[5] == 100 && m.isPlaying(st));
    m.stop(st);
    m.mix(out.data(), 1);
    CHECK(!m.isPlaying(st) && out[0] == 0 && m.playOutput(nullptr, SoundType::kEffects) == kNoSound);
}

// Seeking, muffling, the Butterworth filters and the reverb (with its
// tail), as the Unreal engine uses them for Miles' sample filters.
void testFilters() {
    using namespace reluva::audio;
    auto make = [](int rate, int channels, std::vector<int16_t> samples) {
        auto s = std::make_shared<Sound>();
        s->rate = rate;
        s->channels = channels;
        s->samples = std::move(samples);
        return s;
    };
    Mixer m(22050);
    std::vector<int16_t> out(8);
    // Rate 2 plays every other frame; seek starts it further in.
    const SoundHandle p = m.play(make(22050, 1, {0, 100, 200, 300, 400, 500}), SoundType::kEffects);
    m.setRate(p, 2);
    m.seek(p, 1);
    m.mix(out.data(), 2);
    CHECK(out[0] == 100 && out[2] == 300 && m.position(p) == 5.0);
    m.stopAll();
    // Muffled: a tone at the top of the band (alternating samples) all but
    // goes; a steady level passes once the filter settles.
    std::vector<int16_t> high(2000);
    std::vector<int16_t> steady(2000, 1000);
    for (size_t k = 0; k < high.size(); ++k)
        high[k] = k % 2 ? -1000 : 1000;
    std::vector<int16_t> big(4000);
    const SoundHandle h = m.play(make(22050, 1, high), SoundType::kEffects);
    m.setMuffle(h, 1);
    m.mix(big.data(), 2000);
    CHECK(std::abs(big[3000]) < 200 && std::abs(big[3002]) < 200); // a seventh, at 22 kHz
    const SoundHandle st = m.play(make(22050, 1, steady), SoundType::kEffects);
    m.setMuffle(st, 1);
    m.mix(big.data(), 2000);
    CHECK(std::abs(big[3000] - 1000) < 5);
    m.stopAll();
    // The Butterworth filters: a low-pass at 1 kHz takes the top of the
    // band away, a high-pass at 600 Hz a steady level; the other way
    // round each passes it.
    const SoundHandle lp = m.play(make(22050, 1, high), SoundType::kEffects);
    m.setFilter(lp, Mixer::Filter::kLowPass, 1000);
    m.mix(big.data(), 2000);
    CHECK(std::abs(big[3000]) < 5 && std::abs(big[3002]) < 5);
    const SoundHandle hp = m.play(make(22050, 1, steady), SoundType::kEffects);
    m.setFilter(hp, Mixer::Filter::kHighPass, 600);
    m.mix(big.data(), 2000);
    CHECK(std::abs(big[3000]) < 5);
    const SoundHandle lp2 = m.play(make(22050, 1, steady), SoundType::kEffects);
    m.setFilter(lp2, Mixer::Filter::kLowPass, 1000);
    m.mix(big.data(), 2000);
    CHECK(std::abs(big[3000] - 1000) < 5);
    m.stopAll();
    // The reverb: a click, then its echoes from the first comb (29.7 ms,
    // 655 frames) on; dry before, and the dry part weighed by 1 - mix.
    std::vector<int16_t> click(3000, 0);
    click[0] = 10000;
    const SoundHandle rv = m.play(make(22050, 1, click), SoundType::kEffects);
    m.setReverb(rv, {0.5f, 1.5f, 5000, 0});
    std::vector<int16_t> tail(6000);
    m.mix(tail.data(), 3000);
    CHECK(tail[0] == 5000 && tail[2 * 300] == 0);
    int echoes = 0;
    for (size_t k = 2 * 640; k < tail.size(); k += 2)
        echoes += tail[k] != 0;
    CHECK(echoes > 100 && tail[2 * 655] != tail[2 * 655 + 1]); // left and right differ
    m.stopAll();
    // Its tail: once a short sound has ended, the reverb goes on through
    // silence for the tail's time, then the sound is done.
    std::vector<int16_t> blip(10, 0);
    blip[0] = 10000;
    const SoundHandle tb = m.play(make(22050, 1, blip), SoundType::kEffects);
    m.setReverb(tb, {0.5f, 1.5f, 5000, 0, 0.1f});
    m.mix(tail.data(), 1000);
    CHECK(m.isPlaying(tb) && tail[2 * 655] != 0);
    m.mix(tail.data(), 2000);
    CHECK(!m.isPlaying(tb));
}

// The balance quietens the far side linearly, and leaves the near side.
void testBalance() {
    using namespace reluva::audio;
    Mixer m(22050);
    std::vector<int16_t> out(8);
    auto s = std::make_shared<Sound>();
    s->rate = 22050;
    s->channels = 1;
    s->samples = {1000, 1000, 1000, 1000};
    m.play(s, SoundType::kEffects);
    m.setBalance(kMaxPan);
    m.mix(out.data(), 1);
    CHECK(out[0] == 0 && out[1] == 1000);
    m.setBalance(-kMaxPan / 2 - 1);
    m.mix(out.data(), 1);
    CHECK(out[0] == 1000 && out[1] > 450 && out[1] < 550);
    m.setBalance(0);
    m.mix(out.data(), 1);
    CHECK(out[0] == 1000 && out[1] == 1000);
}

// Decibels, of a sum of squares.
double decibelsOf(double energy) {
    return 10 * maths::log10(std::max(energy, 1e-30));
}

// What a place makes of one click, at 44.1 kHz.
std::vector<double> reflectedOf(const audio::Environment &place, double seconds) {
    std::vector<double> in(size_t(seconds * 44100), 0);
    in[0] = 1;
    std::vector<double> out(2 * in.size(), 0);
    audio::EnvironmentReverb reverb;
    reverb.set(place, 44100);
    reverb.add(in.data(), out.data(), in.size());
    return out;
}

// One speaker's energy between two times.
double energyOf(const std::vector<double> &out, double from, double to, size_t side = 0) {
    double sum = 0;
    for (auto i = size_t(from * 44100); i < size_t(to * 44100) && 2 * i + side < out.size(); ++i)
        sum += out[2 * i + side] * out[2 * i + side];
    return sum;
}

// An environment's levels, delays and decay, as they're asked for, measured
// from what it makes of a click.
void testEnvironments() {
    using namespace reluva::audio;
    Environment hall = namedEnvironment(7);
    CHECK(hall.reflections == -1230 && !namedEnvironment(8).limitHighDecay);
    hall.room = 0;
    hall.roomHigh = 0;
    hall.decayHighRatio = 1;
    hall.limitHighDecay = false;
    const std::vector<double> all = reflectedOf(hall, 5);
    CHECK(energyOf(all, 0, 0.0199) == 0); // nothing before the first reflection
    Environment part = hall;
    part.reverb = -10000;
    for (size_t side : {0u, 1u}) {
        CHECK(std::fabs(decibelsOf(energyOf(reflectedOf(part, 1), 0, 1, side)) + 12.3) < 0.2);
        CHECK(energyOf(reflectedOf(part, 1), 0.049, 1, side) == 0); // the reverberation's time
    }
    // The reverberation: its level whatever its decay, and that decay.
    part = hall;
    part.reflections = -10000;
    for (const float decay : {0.4f, 1.5f, 6.0f}) {
        part.decayTime = decay;
        const std::vector<double> late = reflectedOf(part, 2.0 * double(decay) + 0.2);
        for (size_t side : {0u, 1u}) {
            CHECK(energyOf(late, 0, 0.0489, side) == 0);
            CHECK(std::fabs(decibelsOf(energyOf(late, 0, 100, side))) < 2);
        }
        const double start = 0.15;
        const double fell = decibelsOf(energyOf(late, start, start + 0.1 * double(decay))) -
                            decibelsOf(energyOf(late, start + 0.5 * double(decay), start + 0.6 * double(decay)));
        CHECK(std::fabs(fell - 30) < 3);
    }
    // High frequencies dying sooner, by the ratio or by the air.
    auto fallOf = [](const Environment &place, double about) {
        std::vector<double> out = reflectedOf(place, 2);
        // A band about the frequency: wide enough for many of the
        // reverberation's own, narrow enough to be one's decay.
        const double w = 2 * 3.14159265 * about / 44100;
        const double a = maths::sin(w) / (about < 1000 ? 3 : 16);
        double x[2] = {};
        double y[2] = {};
        for (size_t i = 0; i < out.size(); i += 2) {
            const double now = (a * (out[i] - x[1]) + 2 * maths::cos(w) * y[0] - (1 - a) * y[1]) / (1 + a);
            x[1] = x[0];
            x[0] = out[i];
            y[1] = y[0];
            out[i] = y[0] = now;
        }
        return decibelsOf(energyOf(out, 0.3, 0.5)) - decibelsOf(energyOf(out, 0.8, 1.0));
    };
    part.decayTime = 3;
    part.decayHighRatio = 0.5f;
    CHECK(std::fabs(fallOf(part, 200) - 10) < 2 && std::fabs(fallOf(part, 5000) - 20) < 3);
    part.decayTime = 20;
    part.decayHighRatio = 1;
    part.limitHighDecay = true;
    CHECK(std::fabs(fallOf(part, 200) - 1.5) < 1.5 && std::fabs(fallOf(part, 5000) - 8.6) < 2.5);
    // Every one of them dies away, those whose high frequencies last longer too.
    for (int i = 0; i < kEnvironments; ++i) {
        const std::vector<double> out = reflectedOf(namedEnvironment(i), 4);
        CHECK(energyOf(out, 0, 1) > 0 && energyOf(out, 3, 4) < energyOf(out, 0, 1) / 2);
    }
}

// What each of a source's properties takes from its direct sound and from
// what's reflected of it.
void testEnvironmentSources() {
    using namespace reluva::audio;
    const auto near = [](double gain, double decibels) {
        return std::fabs(20 * maths::log10(std::max(gain, 1e-6)) - decibels) < 0.05;
    };
    Environment room = namedEnvironment(0);
    room.decayTime = 1;
    room.airAbsorptionHigh = 0;
    SourcePlace place;
    place.minDistance = 2;
    // Farther off, less is reflected: 60 dB in the time sound takes over it.
    EnvironmentSends s = sendsOf(room, {}, &place);
    CHECK(s.direct == 1 && s.directHigh == 1 && s.room == 1 && s.roomHigh == 1);
    place.distance = 345;
    CHECK(near(sendsOf(room, {}, &place).room, -60));
    place.rolloff = 0;
    CHECK(near(sendsOf(room, {}, &place).room, 0));
    place.rolloff = 1;
    EnvironmentSource source;
    source.roomAuto = false;
    CHECK(near(sendsOf(room, source, &place).room, 0));
    source.roomRolloff = 1;
    place.distance = 4;
    CHECK(near(sendsOf(room, source, &place).room, -6.02));

    // The air: 0.05 dB a metre past the minimum distance, times its factor.
    source = {};
    source.airAbsorption = 2;
    room.airAbsorptionHigh = -5;
    place.distance = 102;
    s = sendsOf(room, source, &place);
    CHECK(near(s.directHigh, -10) && near(s.roomHigh, -10));

    // Obstruction muffles the direct sound; occlusion what's reflected too,
    // and more so.
    source = {};
    place.distance = 0;
    source.obstruction = -2000;
    source.obstructionLowRatio = 0.25f;
    s = sendsOf(room, source, &place);
    CHECK(near(s.direct, -5) && near(s.directHigh, -15) && s.room == 1 && s.roomHigh == 1);
    source.occlusion = -1000;
    source.occlusionLowRatio = 0.5f;
    s = sendsOf(room, source, &place);
    CHECK(near(s.direct, -10) && near(s.directHigh, -20) && near(s.room, -10) && near(s.roomHigh, -5));
    s = sendsOf(room, source, nullptr); // nothing's in the way of what isn't in 3D
    CHECK(s.direct == 1 && s.directHigh == 1 && s.room == 1 && s.roomHigh == 1);

    // Corrections, never past the source's own level.
    source = {};
    source.direct = 1000;
    source.room = 1000;
    place.attenuation = 0.5;
    s = sendsOf(room, source, &place);
    CHECK(near(s.direct, 6.02) && near(s.room, 10));
    room.room = 0;
    CHECK(sendsOf(room, source, &place).room == 1);

    // A directed source: behind it, less that's high; half the power goes
    // to the room when nothing goes back.
    source = {};
    source.outsideHigh = -1000;
    place.insideCone = place.outsideCone = 180;
    place.outsideVolume = -10000;
    place.outside = 0.5;
    s = sendsOf(room, source, &place);
    CHECK(near(s.directHigh, -5) && near(s.room, -3.01) && near(s.roomHigh, 0));
    place.outsideVolume = 0;
    CHECK(near(sendsOf(room, source, &place).roomHigh, -2.6));
    source.directHighAuto = source.roomHighAuto = false;
    s = sendsOf(room, source, &place);
    CHECK(s.directHigh == 1 && s.roomHigh == 1);

    // The filter: as much of 5000 Hz as asked for, whatever the rate.
    for (const int rate : {22050, 44100}) {
        const double p = highPole(0.1, rate);
        const double w = 2 * 3.14159265358979 * 5000 / rate;
        CHECK(near((1 - p) / maths::hypot(1 - p * maths::cos(w), p * maths::sin(w)), -20));
    }
}

// An environment's size, and EAX 1.0's way of describing one.
void testEnvironmentSizes() {
    using namespace reluva::audio;
    const Environment hall = namedEnvironment(6);
    Environment e = resized(hall, hall.size * 2);
    CHECK(e.decayTime == hall.decayTime * 2 && e.reflectionsDelay == hall.reflectionsDelay * 2);
    CHECK(e.reverbDelay == hall.reverbDelay * 2);
    CHECK(std::abs(hall.reflections - e.reflections - 602) <= 1 && std::abs(hall.reverb - e.reverb - 1204) <= 1);
    SizeScales scales;
    scales.reflectionsDelay = false; // and with it the reflections
    scales.decayTime = false;
    e = resized(hall, hall.size / 2, scales);
    CHECK(e.decayTime == hall.decayTime && e.reflections == hall.reflections);
    CHECK(e.reflectionsDelay == hall.reflectionsDelay && std::abs(e.reverb - hall.reverb - 1806) <= 1);
    e = resized(hall, 1000);
    CHECK(e.size == 100 && e.decayTime <= 20 && e.reverbDelay <= 0.1f);

    SimpleEnvironment simple = simpleEnvironment(8);
    CHECK(simple.number == 8 && simple.damping == 1.304f);
    CHECK(environmentOf(simple).room == namedEnvironment(8).room);
    simple.volume /= 2;
    simple.decayTime = 4;
    CHECK(std::abs(environmentOf(simple).room - namedEnvironment(8).room + 602) <= 1);
    CHECK(environmentOf(simple).decayTime == 4 && environmentOf(simple).decayHighRatio == 1.304f);
    simple.volume = 0;
    CHECK(environmentOf(simple).room == -10000);
}

// Between samples, by the player's choice: the curve through four, exact
// for a parabola, the line through two, or the sample before; in sounds,
// streams and queues alike, and a line where none was chosen.
void testResampling() {
    using namespace reluva::audio;
    CHECK(interpolate(Resampling::kNearest, 0, 1, 4, 9, 0.5) == 1);
    CHECK(interpolate(Resampling::kLinear, 0, 1, 4, 9, 0.5) == 2.5);
    CHECK(interpolate(Resampling::kCubic, 0, 1, 4, 9, 0.5) == 2.25);
    CHECK(interpolate(Resampling::kCubic, 0, 1, 4, 9, 0) == 1 && interpolate(Resampling::kCubic, 0, 1, 4, 9, 1) == 4);
    CHECK(resamplingFromSetting("cubic") == Resampling::kCubic &&
          resamplingFromSetting("nearest") == Resampling::kNearest);
    CHECK(resamplingFromSetting("linear") == Resampling::kLinear && !resamplingFromSetting("default") &&
          !resamplingFromSetting(""));
    const std::vector<int16_t> squares = {0, 100, 400, 900, 1600, 2500, 3600};
    // At half the output's rate the fourth frame is halfway from 100 to 400.
    const std::optional<Resampling> kinds[] = {std::nullopt, Resampling::kNearest, Resampling::kLinear,
                                               Resampling::kCubic};
    const int16_t expected[] = {250, 100, 250, 225};
    for (size_t k = 0; k < 4; ++k) {
        Mixer m(22050);
        m.setResampling(kinds[k]);
        CHECK(m.resampling() == kinds[k]);
        std::vector<int16_t> out(16);
        m.play(mono(11025, squares), SoundType::kEffects);
        m.mix(out.data(), 8);
        CHECK(out[6] == expected[k] && out[7] == expected[k] && out[4] == 100);
        // A stream of the same.
        std::vector<uint8_t> bytes(squares.size() * 2);
        std::memcpy(bytes.data(), squares.data(), bytes.size());
        Mixer streamed(22050);
        streamed.setResampling(kinds[k]);
        streamed.play(std::make_shared<RawStream>(bytes, RawStream::Format::kS16LE, 11025), SoundType::kMusic);
        streamed.mix(out.data(), 8);
        CHECK(out[6] == expected[k] && out[4] == 100);
        // A queue, told by the mixer as it reads.
        auto q = std::make_shared<SoundQueue>();
        q->push(mono(11025, squares), 1);
        Mixer queued(22050);
        queued.setResampling(kinds[k]);
        queued.playOutput(q, SoundType::kMusic);
        queued.mix(out.data(), 8);
        CHECK(out[6] == expected[k] && out[4] == 100);
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.mixer",
           {
               {"sound queue", [](const std::filesystem::path &) { testSoundQueue(); }},
               {"loop and rate", [](const std::filesystem::path &) { testLoopAndRate(); }},
               {"output stream", [](const std::filesystem::path &) { testOutputStream(); }},
               {"filters", [](const std::filesystem::path &) { testFilters(); }},
               {"balance", [](const std::filesystem::path &) { testBalance(); }},
               {"environments", [](const std::filesystem::path &) { testEnvironments(); }},
               {"environment sources", [](const std::filesystem::path &) { testEnvironmentSources(); }},
               {"environment sizes", [](const std::filesystem::path &) { testEnvironmentSizes(); }},
               {"resampling", [](const std::filesystem::path &) { testResampling(); }},
           });
