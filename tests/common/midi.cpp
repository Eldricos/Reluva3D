// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows 3.1's sound and music: Microsoft ADPCM, A-law and mu-law WAVs,
// Creative Voice files, MIDI files, the sequencer, and MIDI on FM and on a
// SoundFont's samples.
//
//   reluva-tests common.unit.midi

#include "audio/decode.h"
#include "audio/fm_synth.h"
#include "audio/midi_file.h"
#include "audio/midi_player.h"
#include "audio/sample_synth.h"
#include "audio/voc.h"
#include "audio/wav.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::audio;

namespace {

using Bytes = std::vector<uint8_t>;

void put(Bytes &b, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i)
        b.push_back(uint8_t(v >> (8 * i)));
}

void put(Bytes &b, std::string_view text) {
    b.insert(b.end(), text.begin(), text.end());
}

Bytes wav(int tag, int channels, int blockAlign, int bits, const Bytes &data) {
    Bytes b;
    put(b, "RIFF");
    put(b, 0, 4);
    put(b, "WAVEfmt ");
    put(b, 16, 4);
    put(b, uint32_t(tag), 2);
    put(b, uint32_t(channels), 2);
    put(b, 8000, 4);
    put(b, 8000, 4);
    put(b, uint32_t(blockAlign), 2);
    put(b, uint32_t(bits), 2);
    put(b, "data");
    put(b, uint32_t(data.size()), 4);
    b.insert(b.end(), data.begin(), data.end());
    return b;
}

void testWavFormats() {
    // G.711's ends and middles, from its tables.
    CHECK(decodeALaw(0xd5) == 8 && decodeALaw(0x55) == -8 && decodeALaw(0xaa) == 32256 && decodeALaw(0x2a) == -32256);
    CHECK(decodeMuLaw(0xff) == 0 && decodeMuLaw(0x7f) == 0 && decodeMuLaw(0x80) == 32124 && decodeMuLaw(0) == -32124);
    Sound s;
    CHECK(!decodeSound(wav(kWaveMuLaw, 2, 2, 8, {0x80, 0x00}), s));
    CHECK(s.frames() == 1 && s.samples[1] == -32124 && std::string_view(formatName(s.format)) == "mu-law");

    // Microsoft ADPCM, the pair 256, 0 (each sample from the last): the
    // block starts with the older sample; then codes 1 and -1 at step 16,
    // which shrinks to its least, 16.
    const Bytes block = {0, 16, 0, 100, 0, 50, 0, 0x1f};
    CHECK(!decodeSound(wav(kWaveMSADPCM, 1, 8, 4, block), s));
    CHECK(s.samples == std::vector<int16_t>({50, 100, 116, 100}));
    // Stereo: every field for the left and then the right.
    const Bytes stereo = {0, 0, 16, 0, 32, 0, 100, 0, 200, 0, 50, 0, 60, 0, 0x11};
    CHECK(!decodeSound(wav(kWaveMSADPCM, 2, 15, 4, stereo), s));
    CHECK(s.samples == std::vector<int16_t>({50, 60, 100, 200, 116, 232}));
    // A step that only grows, as damage can make it, stays in range.
    Bytes growing = {0, 0xff, 0x7f, 0xff, 0x7f, 0xff, 0x7f};
    growing.resize(200, 0x88);
    CHECK(!decodeWav(wav(kWaveMSADPCM, 1, 200, 4, growing), s) && s.samples.back() == -32768);
    CHECK(decodeWav(wav(kWaveMSADPCM, 1, 8, 4, {7, 16, 0, 0, 0, 0, 0, 0}), s)); // there's no pair 7
    CHECK(decodeWav(wav(kWaveMSADPCM, 1, 6, 4, block), s));                     // blocks smaller than their header
}

Bytes voc(const std::vector<std::pair<int, Bytes>> &blocks) {
    Bytes b;
    put(b, "Creative Voice File\x1a");
    put(b, 26, 2);
    put(b, 0x010a, 2);
    put(b, 0x1129, 2);
    for (const auto &[type, data] : blocks) {
        put(b, uint32_t(type), 1);
        put(b, uint32_t(data.size()), 3);
        b.insert(b.end(), data.begin(), data.end());
    }
    put(b, 0, 1);
    return b;
}

void testVoc() {
    // A time constant of 156 is 10,000 Hz; then more of the same, and
    // silence at half the rate, 2 samples of it.
    Sound s;
    CHECK(!decodeSound(voc({{1, {156, 0, 0x80, 0xc0}}, {2, {0x40}}, {3, {1, 0, 56}}}), s));
    CHECK(s.rate == 10000 && s.channels == 1 && s.sourceBits == 8);
    CHECK(s.samples == std::vector<int16_t>({0, 0x4000, -0x4000, 0, 0, 0, 0}));
    // Repeated twice more; and for ever.
    CHECK(!decodeVoc(voc({{6, {2, 0}}, {1, {156, 0, 0x90}}, {7, {}}}), s) && s.samples.size() == 3 && !s.loopEnd);
    CHECK(!decodeVoc(voc({{1, {156, 0, 0x80}}, {6, {0xff, 0xff}}, {2, {0x90, 0xa0}}, {7, {}}, {2, {0}}}), s));
    CHECK(s.samples.size() == 3 && s.loopStart == 1 && s.loopEnd == 3);
    // The newer block: 16-bit stereo. And stereo by an extended block.
    CHECK(!decodeVoc(voc({{9, {0x44, 0xac, 0, 0, 16, 2, 4, 0, 0, 0, 0, 0, 1, 0, 2, 0}}}), s));
    CHECK(s.rate == 44100 && s.channels == 2 && s.samples == std::vector<int16_t>({1, 2}));
    CHECK(!decodeVoc(voc({{8, {0x00, 0xce, 0, 1}}, {1, {0, 0, 0x80, 0x80}}}), s) && s.channels == 2 && s.rate == 10000);
    // Creative's ADPCM, a changing rate, cut-short blocks, no sound.
    CHECK(decodeVoc(voc({{1, {156, 1, 0}}}), s));
    CHECK(decodeVoc(voc({{1, {156, 0, 0}}, {1, {100, 0, 0}}}), s));
    CHECK(decodeVoc(voc({{1, {156}}}), s) && decodeVoc(voc({{3, {1}}}), s) && decodeVoc(voc({}), s));
    CHECK(decodeVoc(voc({{3, {0xff, 0xff, 0}}, {6, {0xfe, 0xff}}, {3, {0xff, 0xff, 0}}, {7, {}}}), s));
}

void putBig(Bytes &b, uint32_t v, int bytes) {
    for (int i = bytes - 1; i >= 0; --i)
        b.push_back(uint8_t(v >> (8 * i)));
}

Bytes midi(int format, int division, const std::vector<Bytes> &tracks) {
    Bytes b;
    put(b, "MThd");
    putBig(b, 6, 4);
    putBig(b, uint32_t(format), 2);
    putBig(b, uint32_t(tracks.size()), 2);
    putBig(b, uint32_t(division), 2);
    for (const Bytes &t : tracks) {
        put(b, "MTrk");
        putBig(b, uint32_t(t.size()), 4);
        b.insert(b.end(), t.begin(), t.end());
    }
    return b;
}

bool near(double a, double b) {
    return std::abs(a - b) < 1e-6;
}

void testMidiFile() {
    // 100 ticks to a quarter; the tempo doubles after two quarters.
    const Bytes tempo = {0,    0xff, 3,    1, 'x', 0x81, 0x48, 0xff, 0x51, 3, 0x03, 0xd0, 0x90, // 250,000 us, at 200
                         0x64, 0xff, 0x2f, 0};
    // A note by running status, a system exclusive message, a program.
    const Bytes notes = {0, 0xc1, 5,    0,    0x91, 60, 100, 0x64, 60,   0,    0x64, 0xf0,
                         2, 1,    0xf7, 0x64, 0x91, 62, 90,  0,    0xff, 0x2f, 0};
    const Bytes data = midi(1, 100, {tempo, notes});
    MidiFile file;
    CHECK(!readMidi(data, file));
    CHECK(file.events.size() == 4 && file.ticks == 300 && file.tempos.size() == 2);
    if (file.events.size() == 4) {
        CHECK(file.events[0].kind() == 0xc0 && file.events[0].channel() == 1 && file.events[0].data1 == 5);
        CHECK(file.events[2].status == 0x91 && file.events[2].data2 == 0 && near(file.events[2].seconds, 0.5));
        CHECK(near(file.events[3].seconds, 1.25));
    }
    CHECK(near(file.seconds, 1.25) && near(file.secondsAt(250), 1.125) && near(file.tickAt(1.125), 250));
    // In a RIFF file; and by film frames: 25 a second, 40 ticks each.
    Bytes riff;
    put(riff, "RIFF");
    put(riff, uint32_t(data.size() + 12), 4);
    put(riff, "RMIDdata");
    put(riff, uint32_t(data.size()), 4);
    riff.insert(riff.end(), data.begin(), data.end());
    CHECK(!readMidi(riff, file) && file.events.size() == 4);
    CHECK(!readMidi(midi(0, 0xe728, {notes}), file) && file.ticksPerQuarter == 0 && near(file.seconds, 0.3));

    CHECK(readMidi(midi(2, 100, {notes}), file) && readMidi(midi(0, 0, {notes}), file) &&
          readMidi(midi(0, 1, {}), file));
    CHECK(readMidi(midi(0, 100, {{0, 60, 100}}), file));          // no status to run on
    CHECK(readMidi(midi(0, 100, {{0, 0x90, 60}}), file));         // a message cut short
    CHECK(readMidi(midi(0, 100, {{0, 0x90, 0x90, 60}}), file));   // and by another
    CHECK(readMidi(midi(0, 100, {{0, 0xff, 1, 0x7f, 0}}), file)); // a text longer than the track
    for (size_t size = 0; size < data.size(); ++size)
        (void)readMidi(std::span(data).first(size), file); // read or refused

    // The same tune for both sorts of synthesizer.
    const Bytes both = {0, 0x90, 60, 100, 0, 0x99, 36, 100, 0, 0x9c, 60, 100, 0, 0x9f, 36, 100};
    CHECK(!readMidi(midi(0, 100, {both}), file) && hasTwoParts(file));
    MidiFile base = file;
    keepPart(base, MidiPart::kBase);
    CHECK(base.events.size() == 2 && base.events[0].channel() == 12 && base.events[1].channel() == kDrumChannel);
    keepPart(file, MidiPart::kExtended);
    CHECK(file.events.size() == 2 && file.events[1].channel() == kDrumChannel && !hasTwoParts(file));
}

using Message = std::array<int, 3>;

void testSequencer() {
    // Volume, a note from 0 to 0.5 s, another at 1 s; 1.5 s in all.
    auto file = std::make_shared<MidiFile>();
    CHECK(!readMidi(midi(0, 100, {{0, 0xb0, 7, 90, 0, 0x90, 60, 100, 100, 60, 0, 100, 62, 100, 100, 0xff, 0x2f, 0}}),
                    *file));
    std::vector<Message> sent;
    MidiSequencer player(file, [&](uint8_t status, uint8_t a, uint8_t b) { sent.push_back({status, a, b}); });
    player.advance(0);
    CHECK((sent == std::vector<Message>{{0xb0, 7, 90}, {0x90, 60, 100}}) && near(player.untilNext(), 0.5));
    player.setSpeed(2);
    CHECK(near(player.untilNext(), 0.25));
    player.advance(0.25);
    CHECK(sent.back() == Message({0x90, 60, 0}) && near(player.position(), 0.5));
    player.setSpeed(1);

    // Going on past the end of a loop: the rest of the time counts from its start.
    player.setLoop(true, 0.25);
    sent.clear();
    player.advance(1.1);
    CHECK(near(player.position(), 0.35) && !player.finished());
    CHECK(sent.front() == Message({0x90, 62, 100}));
    // A seek restores the volume but starts no notes.
    CHECK(std::count(sent.begin(), sent.end(), Message({0xb0, 7, 90})) > 0);
    CHECK(std::count(sent.begin(), sent.end(), Message({0xb0, 7, 100})) == 0);
    CHECK(std::count(sent.begin(), sent.end(), Message({0x90, 60, 100})) == 0);
    CHECK(std::count(sent.begin(), sent.end(), Message({0xb3, 123, 0})) == 1);
    player.setLoop(false);
    player.advance(5);
    CHECK(player.finished() && near(player.position(), 1.5) && player.untilNext() == 0);
    // Back at the start, each channel is as it was there, whatever has been changed since.
    auto fading = std::make_shared<MidiFile>();
    CHECK(!readMidi(midi(0, 100, {{0, 0x91, 60, 100, 100, 0xb1, 7, 0, 0, 0xc1, 40, 10, 0x91, 60, 0, 0, 0xff, 0x2f, 0}}),
                    *fading));
    MidiPlayer looping(fading, [](int rate) { return std::make_unique<FMSynth>(rate); });
    looping.setLoop(true);
    const auto loudest = [&looping](double seconds) {
        std::vector<int16_t> out(size_t(seconds * 22050) * 2);
        looping.read(out.data(), int(out.size() / 2), 22050);
        return *std::max_element(out.begin(), out.end());
    };
    // The same part of the note both times: the tune is 0.55 s long.
    (void)loudest(0.1);
    const int first = loudest(0.35);
    (void)loudest(0.2);
    CHECK(first > 100 && std::abs(loudest(0.35) - first) < first / 4);
    // What was faded out and still rings doesn't come back with the volume.
    auto held = std::make_shared<MidiFile>();
    CHECK(!readMidi(midi(0, 100, {{0, 0xc1, 48, 100, 0x91, 60, 100, 100, 0xb1, 7, 10, 10, 7, 0, 0, 0xff, 0x2f, 0}}),
                    *held));
    MidiPlayer fadingAway(held, [](int rate) { return std::make_unique<FMSynth>(rate); });
    fadingAway.setLoop(true);
    std::vector<int16_t> pass(size_t(1.05 * 22050) * 2);
    const auto from = [&pass](double seconds) { return pass.begin() + std::ptrdiff_t(seconds * 22050) * 2; };
    fadingAway.read(pass.data(), int(pass.size() / 2), 22050);
    CHECK(*std::max_element(from(0.6), from(1)) > 1000);
    fadingAway.read(pass.data(), int(pass.size() / 2), 22050);
    CHECK(*std::max_element(from(0.02), from(0.45)) < 100); // the half second before the note
    // One that's only quiet rings on into the next time round, and no louder, though the tune takes a moment
    // to say how loud it is.
    auto steady = std::make_shared<MidiFile>();
    CHECK(!readMidi(midi(0, 100, {{0, 0xc1, 48, 10, 0xb1, 11, 40, 50, 0x91, 60, 100, 50, 0xff, 0x2f, 0}}), *steady));
    MidiPlayer ringing(steady, [](int rate) { return std::make_unique<FMSynth>(rate); });
    ringing.setLoop(true);
    pass.resize(size_t(steady->seconds * 22050) * 2);
    ringing.read(pass.data(), int(pass.size() / 2), 22050);
    const int last = *std::max_element(from(0.5), pass.end());
    ringing.read(pass.data(), int(pass.size() / 2), 22050);
    CHECK(last > 100 && *std::max_element(from(0.02), from(0.07)) > last / 4);
    const auto [low, high] = std::minmax_element(pass.begin(), from(0.07));
    CHECK(*high < last * 5 / 4 && *low > -last * 5 / 4);
    // Nor does it crackle, or jump to the other side: here all is heard on the left.
    auto smooth = std::make_shared<MidiFile>();
    CHECK(!readMidi(midi(0, 100, {{0, 0xc1, 48, 0, 0xb1, 10, 0, 50, 0x91, 60, 100, 100, 0xff, 0x2f, 0}}), *smooth));
    MidiPlayer left(smooth, [](int rate) { return std::make_unique<FMSynth>(rate); });
    left.setLoop(true);
    pass.resize(size_t(smooth->seconds * 22050) * 2);
    const auto bend = [&pass](size_t first, size_t end) { // the wave's sharpest
        int most = 0;
        for (size_t i = first + 4; i < end; i += 2)
            most = std::max(most, std::abs(pass[i] - 2 * pass[i - 2] + pass[i - 4]));
        return most;
    };
    left.read(pass.data(), int(pass.size() / 2), 22050);
    const int usual = bend(pass.size() - 1000, pass.size());
    left.read(pass.data(), int(pass.size() / 2), 22050);
    CHECK(usual > 100 && bend(0, 1000) < usual * 3 / 2 && bend(1, 1000) < usual / 10);
    // A loop's first note is on time, however many voices have been used.
    auto chords = std::make_shared<MidiFile>();
    std::vector<uint8_t> track;
    for (const uint8_t status : {0x90, 0x80})
        for (uint8_t i = 0; i < 16; ++i) {
            const uint8_t first = i == 0 && status == 0x80 ? 20 : 0;
            track.insert(track.end(), {first, uint8_t(status | i % 4), uint8_t(50 + i), 100});
        }
    track.insert(track.end(), {0x81, 0x00, 0xff, 0x2f, 0});
    CHECK(!readMidi(midi(0, 100, {track}), *chords));
    MidiPlayer onTime(chords, [](int rate) { return std::make_unique<FMSynth>(rate); });
    onTime.setLoop(true);
    pass.resize(size_t(chords->seconds * 22050) * 2);
    const auto starts = [&] {
        onTime.read(pass.data(), int(pass.size() / 2), 22050);
        return std::find_if(pass.begin(), pass.end(), [](int16_t v) { return std::abs(v) > 500; }) - pass.begin();
    };
    const std::ptrdiff_t start = starts();
    CHECK(start < std::ptrdiff_t(pass.size()) && std::abs(starts() - start) < 2 * 22050 * 3 / 1000);
    // A loop with no length ends.
    player.seek(0);
    player.setLoop(true, 9);
    player.advance(5);
    CHECK(player.finished());
}

// The frequency by how often a tone rises through 0, and how loud it is.
struct Tone {
    double frequency = 0;
    double level = 0;
};
Tone measure(MidiSynth &synth, size_t frames) {
    std::vector<float> out(frames * 2);
    synth.render(out.data(), frames);
    Tone t;
    int rises = 0;
    size_t first = 0;
    size_t last = 0;
    for (size_t i = 1; i < frames; ++i) {
        t.level = std::max(t.level, double(std::abs(out[i * 2])));
        if (out[i * 2 - 2] < 0 && out[i * 2] >= 0) {
            first = rises++ ? first : i;
            last = i;
        }
    }
    if (rises > 1)
        t.frequency = double(rises - 1) * synth.rate() / double(last - first);
    return t;
}

void testFMSynth() {
    constexpr int kRate = 44100;
    constexpr int kFlute = 73; // near enough to a plain wave to count
    FMSynth synth(kRate);
    CHECK(measure(synth, 1000).level < 0.001);
    synth.send(0xc0, kFlute, 0);
    synth.send(0x90, 69, 127);
    measure(synth, kRate / 4);
    const Tone a = measure(synth, kRate);
    CHECK(std::abs(a.frequency - 440) < 5 && a.level > 0.02);
    // Bent up by its reach of 2 semitones, then by one of 12.
    synth.send(0xe0, 0x7f, 0x7f);
    CHECK(std::abs(measure(synth, kRate).frequency - 493.9) < 6);
    for (const Message m : {Message{0xb0, 101, 0}, {0xb0, 100, 0}, {0xb0, 6, 12}})
        synth.send(uint8_t(m[0]), uint8_t(m[1]), uint8_t(m[2]));
    CHECK(std::abs(measure(synth, kRate).frequency - 880) < 10);
    // Half the volume is a quarter of the level.
    synth.send(0xb0, 7, 50);
    measure(synth, 1000);
    const double quiet = measure(synth, kRate).level;
    CHECK(quiet > a.level / 6 && quiet < a.level / 2.5);
    // The pedal holds a note let go of.
    synth.send(0xb0, 64, 127);
    synth.send(0x80, 69, 0);
    CHECK(synth.voices() == 1);
    synth.send(0xb0, 64, 0);
    CHECK(synth.voices() == 0);
    measure(synth, kRate);
    CHECK(measure(synth, kRate).level < 0.001);

    // More notes than voices; and every instrument and drum is heard.
    for (int key = 30; key < 60; ++key)
        synth.send(0x90, uint8_t(key), 100);
    CHECK(synth.voices() == 18);
    synth.reset();
    CHECK(synth.voices() == 0);
    measure(synth, kRate);
    for (int program = 0; program < 128; ++program) {
        synth.reset();
        synth.send(0xc0, uint8_t(program), 0);
        synth.send(0x90, 60, 127);
        const bool swells = program == 119; // a cymbal backwards
        CHECK(measure(synth, swells ? kRate * 2 : kRate / 2).level > 0.01);
    }
    for (int key = kFirstFMDrum; key <= kLastFMDrum; ++key) {
        synth.reset();
        synth.send(0x99, uint8_t(key), 127);
        CHECK(measure(synth, kRate / 10).level > 0.005);
    }
    CHECK(fmDrumInstruments().size() == 19);
    for (const FMDrum &drum : fmDrums())
        CHECK(drum.instrument < fmDrumInstruments().size());
}

void chunk(Bytes &b, std::string_view id, const Bytes &body) {
    put(b, id);
    put(b, uint32_t(body.size()), 4);
    b.insert(b.end(), body.begin(), body.end());
}

void name(Bytes &b, std::string_view text) {
    put(b, text);
    b.resize(b.size() + 20 - text.size(), 0);
}

void generators(Bytes &b, const std::vector<std::pair<int, int>> &list) {
    for (const auto &[number, amount] : list) {
        put(b, uint32_t(number), 2);
        put(b, uint32_t(amount), 2);
    }
}

// One preset, of an instrument with two zones: keys up to 63 play a square
// wave of 100 frames at 44,100 Hz, its root key 69, and an octave above it
// plays along, quieter; the preset lowers it all by 6 dB.
Bytes soundFont() {
    Bytes samples;
    for (int i = 0; i < 200; ++i)
        put(samples, uint32_t(i % 100 < 50 ? 16000 : -16000), 2);
    Bytes phdr;
    for (int i = 0; i < 2; ++i) {
        name(phdr, i ? "EOP" : "Square");
        put(phdr, i ? 0 : 5, 2);
        put(phdr, 0, 2);
        put(phdr, uint32_t(i), 2);
        put(phdr, 0, 4);
        put(phdr, 0, 4);
        put(phdr, 0, 4);
    }
    Bytes pgen;
    generators(pgen, {{48, 150}, {41, 0}, {0, 0}});
    Bytes inst;
    name(inst, "Square");
    put(inst, 0, 2);
    name(inst, "EOI");
    put(inst, 3, 2);
    // A zone for all the others (it loops), and the two.
    Bytes igen;
    generators(igen, {{54, 1}, {43, 63 << 8}, {53, 0}, {43, 63 << 8}, {48, 200}, {51, 12}, {53, 0}, {0, 0}});
    Bytes ibag;
    generators(ibag, {{0, 0}, {1, 0}, {3, 0}, {7, 0}});
    Bytes shdr;
    for (int i = 0; i < 2; ++i) {
        name(shdr, i ? "EOS" : "Square");
        for (const uint32_t v : {0u, 200u, 0u, 100u, 44100u})
            put(shdr, i ? 0 : v, 4);
        put(shdr, 69, 1);
        put(shdr, 0, 1);
        put(shdr, 0, 2);
        put(shdr, 1, 2);
    }
    Bytes pbag;
    generators(pbag, {{0, 0}, {2, 0}});
    Bytes data;
    put(data, "sfbk");
    const auto list = [&](std::string_view type, const std::vector<std::pair<const char *, Bytes>> &chunks) {
        Bytes body;
        put(body, type);
        for (const auto &[id, bytes] : chunks)
            chunk(body, id, bytes);
        chunk(data, "LIST", body);
    };
    list("INFO", {{"ifil", {2, 0, 1, 0}}});
    list("sdta", {{"smpl", samples}});
    list("pdta", {{"phdr", phdr},
                  {"pbag", pbag},
                  {"pgen", pgen},
                  {"inst", inst},
                  {"ibag", ibag},
                  {"igen", igen},
                  {"shdr", shdr}});
    Bytes file;
    chunk(file, "RIFF", data);
    return file;
}

void testSoundFont() {
    const Bytes data = soundFont();
    auto fonts = std::make_shared<DlsCollection>();
    CHECK(!readInstruments(data, *fonts));
    CHECK(fonts->waves.size() == 1 && fonts->instruments.size() == 1);
    const DlsInstrument *square = fonts->find(0, 5);
    CHECK(square && square->layered && square->regions.size() == 2 && square->regions[1].info.fineTune == 1200);
    CHECK(square && square->regions[0].info.looped && square->regions[0].info.loopLength == 100);
    SampleSynth synth(44100, fonts);
    synth.send(0xc0, 5, 0);
    synth.send(0x90, 57, 127); // an octave below its root: 220.5 Hz
    measure(synth, 4410);
    const Tone tone = measure(synth, 44100);
    CHECK(std::abs(tone.frequency - 220.5) < 1.5);
    CHECK(tone.level > 0.08 && tone.level < 0.25);
    synth.send(0xb0, 120, 0);
    CHECK(measure(synth, 100).level == 0);
    synth.send(0x90, 64, 127); // above both zones
    CHECK(measure(synth, 1000).level == 0);
    for (size_t size = 0; size < data.size(); ++size) {
        DlsCollection cut;
        (void)readInstruments({data.begin(), data.begin() + ptrdiff_t(size)}, cut); // read or refused
    }
}

// The file a player chose: played, or an error that names it.
void testLoadInstruments(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp);
    const auto write = [&](const char *name, const Bytes &data) {
        std::ofstream(tmp / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
        return tmp / name;
    };
    MidiPlayer::MakeSynth make;
    for (const auto &bad : {tmp / "none.sf2", tmp, write("text.sf2", Bytes(100, 'x')), write("empty.dls", {})}) {
        const Error e = loadInstruments(bad, make);
        CHECK(e && e.message.find(bad.string()) != std::string::npos && !make);
    }
    CHECK(!loadInstruments(write("font.sf2", soundFont()), make));
    const auto synth = make(44100);
    synth->send(0xc0, 5, 0);
    synth->send(0x90, 57, 127);
    CHECK(measure(*synth, 4410).level > 0.05);
}

void testMidiPlayer() {
    // A quarter of a second's rest, a note for as long, and no more.
    auto file = std::make_shared<MidiFile>();
    CHECK(!readMidi(midi(0, 100, {{0, 0xc0, 80, 50, 0x90, 69, 127, 50, 69, 0, 0, 0xff, 0x2f, 0}}), *file));
    MidiPlayer player(file, [](int rate) { return std::make_unique<FMSynth>(rate); });
    std::vector<int16_t> out(2 * 11025);
    const auto loudest = [&] {
        return std::abs(
            *std::max_element(out.begin(), out.end(), [](int a, int b) { return std::abs(a) < std::abs(b); }));
    };
    player.read(out.data(), 11000, 44100);
    CHECK(loudest() < 40);
    player.read(out.data(), 11025, 44100);
    CHECK(loudest() > 1000 && near(player.position(), 22025.0 / 44100));
    player.setPaused(true);
    player.read(out.data(), 11025, 44100);
    CHECK(near(player.position(), 22025.0 / 44100) && !player.finished());
    player.setPaused(false);
    player.read(out.data(), 11025, 22050); // the output's rate changed
    CHECK(player.finished());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.midi",
                                        {
                                            {"WAV formats", [](const std::filesystem::path &) { testWavFormats(); }},
                                            {"VOC files", [](const std::filesystem::path &) { testVoc(); }},
                                            {"MIDI files", [](const std::filesystem::path &) { testMidiFile(); }},
                                            {"sequencer", [](const std::filesystem::path &) { testSequencer(); }},
                                            {"FM synthesizer", [](const std::filesystem::path &) { testFMSynth(); }},
                                            {"SoundFont", [](const std::filesystem::path &) { testSoundFont(); }},
                                            {"a player's instruments", testLoadInstruments},
                                            {"MIDI player", [](const std::filesystem::path &) { testMidiPlayer(); }},
                                        });
