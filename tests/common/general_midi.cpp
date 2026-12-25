// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MIDI music: Reluva's General MIDI instruments, the synthesizer playing
// messages on them, and Standard MIDI Files.
//
//   reluva-tests common.unit.midi

#include "audio/midi.h"
#include "common/maths.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::audio;

namespace {

constexpr int kRate = 44100;

std::vector<int16_t> listen(OutputStream &from, int frames) {
    std::vector<int16_t> out(size_t(frames) * 2);
    from.read(out.data(), frames, kRate);
    return out;
}

double loudness(const std::vector<int16_t> &sound, size_t side = 0) {
    double sum = 0;
    for (size_t i = side; i < sound.size(); i += 2)
        sum += double(sound[i]) * sound[i];
    return std::sqrt(sum / double(sound.size() / 2));
}

// How much of the left side is at `hz`, against all there is.
double shareAt(const std::vector<int16_t> &sound, double hz) {
    double c = 0;
    double s = 0;
    double all = 0;
    const double frames = double(sound.size() / 2);
    for (size_t i = 0; i < sound.size() / 2; ++i) {
        const double window = 1 - maths::cos(6.283185307 * double(i) / frames);
        const double v = sound[2 * i] * window;
        c += v * maths::cos(6.283185307 * hz * double(i) / kRate);
        s += v * maths::sin(6.283185307 * hz * double(i) / kRate);
        all += v * v;
    }
    return (c * c + s * s) * 3 / std::max(all * frames, 1.0);
}

uint32_t note(int channel, int key, int velocity = 100) {
    return uint32_t(0x90 | channel | key << 8 | velocity << 16);
}
uint32_t control(int channel, int controller, int value) {
    return uint32_t(0xb0 | channel | controller << 8 | value << 16);
}

// Every program has a sound for every key, and loops that fit; the drums
// have General MIDI's keys and no others.
void testInstruments() {
    const auto set = generalMidi();
    // One in seven, and each family's first: all of them take seconds unoptimised.
    for (uint32_t program = 0; program < 128; ++program) {
        if (program % 7 && program % 8)
            continue;
        const MidiInstruments::Patch patch = set->patch(0, program);
        CHECK(patch.instrument && patch.instrument->program == program);
        int next = 0;
        for (const DlsRegion &r : patch.instrument->regions) {
            CHECK(r.keyLow == next && r.wave < patch.collection->waves.size());
            next = r.keyHigh + 1;
            const DlsWave &w = patch.collection->waves[r.wave];
            const size_t end = size_t(w.info.loopStart) + w.info.loopLength;
            CHECK(w.info.looped && end == w.samples.size());
            CHECK(std::any_of(w.samples.begin(), w.samples.end(), [](int16_t v) { return std::abs(v) > 500; }));
        }
        CHECK(next == 128);
    }
    const MidiInstruments::Patch drums = set->patch(DlsInstrument::kDrums, 0);
    int key = 35;
    for (const DlsRegion &r : drums.instrument->regions)
        CHECK(r.keyLow == key && r.keyHigh == key++);
    CHECK(key == 82);
    CHECK(set->patch(3 << 8, 5).instrument == set->patch(0, 5).instrument);
}

// Notes have their keys' pitch, moved by the wheel and by tuning.
void testPitch() {
    const auto pitchOf = [](const std::vector<uint32_t> &messages, double hz) {
        GeneralMidiSynth synth(generalMidi());
        for (const uint32_t m : messages)
            synth.send(m);
        return shareAt(listen(synth, kRate / 2), hz);
    };
    const uint32_t ocarina = 0xc0 | 79 << 8; // near enough a sine
    CHECK(pitchOf({ocarina, note(0, 69)}, 440) > 0.7);
    CHECK(pitchOf({ocarina, note(0, 57)}, 220) > 0.7);
    CHECK(pitchOf({ocarina, note(0, 69)}, 466.16) < 0.05);
    // The wheel right up: two semitones, then twelve once asked for.
    const uint32_t up = 0xe0 | 0x7f << 8 | 0x7f << 16;
    CHECK(pitchOf({ocarina, up, note(0, 69)}, 493.88) > 0.7);
    const std::vector<uint32_t> range = {control(0, 101, 0), control(0, 100, 0), control(0, 6, 12)};
    CHECK(pitchOf({ocarina, range[0], range[1], range[2], up, note(0, 69)}, 880) > 0.7);
    // Coarse tuning down three semitones, and controllers reset leave it.
    CHECK(pitchOf(
              {ocarina, control(0, 101, 0), control(0, 100, 2), control(0, 6, 61), up, control(0, 121, 0), note(0, 69)},
              369.99) > 0.7);
}

void testMessages() {
    GeneralMidiSynth synth(generalMidi());
    synth.send(0xc0 | 16 << 8); // an organ: held till let go
    synth.send(note(0, 60));
    const double full = loudness(listen(synth, 4410));
    CHECK(full > 500 && synth.voices() == 1);
    synth.send(control(0, 7, 50)); // half the volume a channel starts with: a quarter as loud
    listen(synth, 441);
    CHECK(std::abs(loudness(listen(synth, 4410)) / full - 0.25) < 0.04);
    synth.send(control(0, 7, 100));
    synth.send(control(0, 10, 0)); // to the left
    listen(synth, 441);
    const std::vector<int16_t> left = listen(synth, 4410);
    CHECK(loudness(left, 0) > full * 1.3 && loudness(left, 1) < 5);
    // The pedal holds a note let go of; All Notes Off lets it go.
    synth.send(control(0, 64, 127));
    synth.send(note(0, 60, 0));
    listen(synth, kRate);
    CHECK(synth.voices() == 1);
    synth.send(control(0, 123, 0));
    listen(synth, kRate);
    CHECK(synth.voices() == 0);
    // Master volume, and GM System On, which puts it all back.
    synth.send(control(0, 10, 64));
    synth.send(note(0, 60));
    synth.sendExclusive({0xf0, 0x7f, 0x7f, 4, 1, 0, 0x40, 0xf7});
    listen(synth, 441);
    CHECK(std::abs(loudness(listen(synth, 4410)) / full - 0.5) < 0.05);
    synth.sendExclusive({0xf0, 0x7e, 0x7f, 9, 1, 0xf7});
    CHECK(loudness(listen(synth, 441)) == 0 && synth.voices() == 0);
    // An open hi-hat, cut by a closed one.
    synth.send(note(9, 46));
    listen(synth, 441);
    synth.send(note(9, 42));
    listen(synth, 441);
    CHECK(synth.voices() == 1);
    // It never runs out: the oldest note gives way.
    for (int key = 0; key < 128; ++key)
        synth.send(note(1, key));
    listen(synth, 64);
    CHECK(synth.voices() == 64);
}

// A message is heard at its time to the sample, however the sound is read.
void testTiming() {
    double clock = 5000;
    GeneralMidiSynth synth(generalMidi(), [&] { return clock; });
    synth.send(0xc0 | 16 << 8, 5000);
    synth.send(note(0, 72), 5100);
    std::vector<int16_t> all;
    for (const int frames : {441, 2205, 882, 1323, 441}) {
        clock += frames * 1000.0 / kRate;
        const std::vector<int16_t> part = listen(synth, frames);
        all.insert(all.end(), part.begin(), part.end());
    }
    const auto first = std::find_if(all.begin(), all.end(), [](int16_t v) { return v != 0; });
    const long frame = (first - all.begin()) / 2;
    // Its envelope is still at nothing for the first of the synthesizer's blocks of 32.
    CHECK(frame >= 4410 && frame <= 4410 + 33);
}

std::vector<uint8_t> midiFile(int format, uint16_t division, const std::vector<std::vector<uint8_t>> &tracks) {
    std::vector<uint8_t> f = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, uint8_t(format), 0, uint8_t(tracks.size())};
    f.push_back(uint8_t(division >> 8));
    f.push_back(uint8_t(division));
    for (const std::vector<uint8_t> &t : tracks) {
        f.insert(f.end(), {'M', 'T', 'r', 'k', 0, 0, uint8_t(t.size() >> 8), uint8_t(t.size())});
        f.insert(f.end(), t.begin(), t.end());
    }
    return f;
}

// Two tracks at 96 ticks a quarter: the first's tempo doubles after one, the
// second plays two notes, by running status.
const std::vector<std::vector<uint8_t>> kTracks = {
    {0, 0xff, 0x51, 3, 0x07, 0xa1, 0x20, 96, 0xff, 0x51, 3, 0x03, 0xd0, 0x90, 0x81, 0x40, 0xff, 0x2f, 0},
    {0,   0xf0, 5,  0x7e, 0x7f, 9,  1,   0xf7, 0,  0xc0, 16, 0,    0x90, 60,
     100, 96,   60, 0,    0,    64, 100, 96,   64, 0,    0,  0xff, 0x2f, 0},
};

void testFiles() {
    MidiSequence s;
    CHECK(!readMidiFile(midiFile(1, 96, kTracks), s));
    CHECK(s.ticksPerQuarter == 96 && s.lengthTicks == 288 && std::abs(s.lengthMs - 1000) < 1e-6);
    CHECK(s.events.size() == 8);
    CHECK(s.events[2].message == 0x10c0 && s.events[1].exclusive.size() == 6 && s.events[1].exclusive[0] == 0xf0);
    CHECK(s.events[3].message == note(0, 60) && s.events[6].message == note(0, 64) && s.events[6].ms == 500);
    CHECK(s.events[7].tick == 192 && s.events[7].ms == 750);
    CHECK(s.msAt(48) == 250 && s.msAt(144) == 625 && s.tickAt(625) == 144 && s.tickAt(250) == 48);
    // In a RIFF file; one after another; and by the clock, 25 frames of 40.
    const std::vector<uint8_t> plain = midiFile(1, 96, kTracks);
    std::vector<uint8_t> riff;
    riff.reserve(20 + plain.size());
    riff = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'R', 'M', 'I', 'D', 'd', 'a', 't', 'a', 0, 0, 0, 0};
    riff[16] = uint8_t(plain.size());
    riff.insert(riff.end(), plain.begin(), plain.end());
    CHECK(!readMidiFile(riff, s) && s.events.size() == 8);
    CHECK(!readMidiFile(midiFile(2, 96, kTracks), s) && s.lengthTicks == 480 && s.events[2].tick == 288);
    CHECK(!readMidiFile(midiFile(0, 0xe728, {kTracks[1]}), s) && s.ticksPerQuarter == 0 && s.lengthMs == 192);
    // Cut short, or no MIDI file at all.
    std::vector<uint8_t> cut = plain;
    cut.resize(cut.size() - 5);
    CHECK(!readMidiFile(cut, s) && s.events.size() == 7);
    for (size_t size = 0; size < plain.size(); ++size)
        (void)readMidiFile({plain.begin(), plain.begin() + long(size)}, s); // read or refused
    CHECK(bool(readMidiFile({1, 2, 3}, s)) && bool(readMidiFile(midiFile(1, 0, kTracks), s)));
    CHECK(bool(readMidiFile(midiFile(1, 96, {}), s)));
}

// A song from its middle: the programs set before are there, the notes
// begun before aren't, and it goes quiet at the end asked for.
void testSong() {
    auto s = std::make_shared<MidiSequence>();
    CHECK(!readMidiFile(midiFile(1, 96, kTracks), *s));
    MidiSong whole(s, generalMidi(), 0, s->lengthMs);
    CHECK(shareAt(listen(whole, kRate / 2), 261.63) > 0.2);
    CHECK(shareAt(listen(whole, kRate / 4), 329.63) > 0.2);
    listen(whole, kRate / 4);
    CHECK(loudness(listen(whole, 4410)) == 0);
    MidiSong part(s, generalMidi(), 300, 600);
    CHECK(loudness(listen(part, kRate / 5 - 10)) == 0);
    CHECK(loudness(listen(part, kRate / 10)) > 500);
    listen(part, kRate / 5);
    CHECK(loudness(listen(part, 4410)) == 0);
    // Twice as fast: the second note in half the time, at its own pitch.
    MidiSong fast(s, generalMidi(), 0, s->lengthMs, 2);
    CHECK(shareAt(listen(fast, kRate / 4), 261.63) > 0.2);
    CHECK(shareAt(listen(fast, kRate / 8), 329.63) > 0.2);
}

// A file written twice over for Windows 3.1's MIDI Mapper.
void testTwoParts() {
    MidiSequence s;
    const auto add = [&s](uint32_t message) { s.events.emplace_back().message = message; };
    add(note(0, 60));
    add(note(9, 36));
    CHECK(!hasTwoParts(s));
    add(0x10cc);
    CHECK(!hasTwoParts(s)); // a program alone isn't a part
    add(note(12, 60));
    CHECK(hasTwoParts(s));
    keepExtendedPart(s);
    CHECK(s.events.size() == 2 && s.events[1].message == note(9, 36) && !hasTwoParts(s));
    add(note(12, 60));
    add(note(10, 60));
    CHECK(!hasTwoParts(s)); // one for all channels
}

test::Case plain(const char *name, void (*function)()) {
    return {name, [function](const std::filesystem::path &) { function(); }};
}

const test::Suite kSuite("common.unit.general_midi",
                         {plain("instruments", testInstruments), plain("pitch", testPitch),
                          plain("messages", testMessages), plain("timing", testTiming), plain("files", testFiles),
                          plain("song", testSong), plain("two parts", testTwoParts)});

} // namespace
