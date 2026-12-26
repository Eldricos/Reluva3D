// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_file.h"
#include "audio/midi_player.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::audio {

/** iMUSE's loudest volume: they run from 0, and pans too, with 64 the middle. */
constexpr int kImuseMaxVolume = 127;

/** A volume or a pan that goes to another as iMUSE takes them there: 60 steps a second, every sixth of them heard. */
class ImuseFade {
public:
    /** Steps a second. */
    static constexpr int kRate = 60;

    explicit ImuseFade(int value) : _value(value), _to(value) {}

    int value() const { return _value; }
    /** Whether it's still on its way. */
    bool running() const { return _left > 0; }
    /** Goes to `to` in so many steps; 0 is at once. */
    void start(int to, int steps);
    /** Takes a step. Whether the value changed. */
    bool step();

private:
    int _value;
    int _from = 0;
    int _to;
    int _steps = 0;
    int _left = 0;
};

/**
 * The synthesizer as iMUSE's pieces of music share it: which notes sound,
 * and which gives way to another (docs/common/audio/imuse.md).
 */
class ImuseChannels {
public:
    using Sink = MidiSequencer::Sink;

    explicit ImuseChannels(Sink sink) : _sink(std::move(sink)) {}

    void startNote(int channel, int key, int velocity);
    /** Ends a note, if it hasn't had to give way. */
    void endNote(int channel, int key);
    /** How a channel's notes stand to others': see Channel. */
    void rank(int channel, int reserve, int priority);
    /** Sets up a synthesizer that has had no message. */
    void setUp() const;
    void send(int kind, int channel, int data1, int data2) const;

    int volume = kImuseMaxVolume; // of all music
    const void *drums = nullptr;  // the part whose volume the drums' channel has

private:
    // What decides, on each of the synthesizer's channels, which note gives
    // way when all that it can have are sounding.
    struct Channel {
        int reserve = 1; // as Part's
        int priority = 0;
        int notes = 0;        // that sound
        bool crowded = false; // more than its reserve
    };
    struct Note {
        int channel = 0;
        int key = 0;
    };

    void drop(std::vector<Note>::iterator note);

    Sink _sink;
    std::array<Channel, 16> _channels;
    std::vector<Note> _sounding; // the oldest first
};

/** A piece of music playing: one track of its file at a time, from place to place. */
class ImusePiece {
public:
    /** A place in the music, as a musician counts it: only the tick is from 0. */
    struct Place {
        int track = 0; // 0: nothing is playing
        int measure = 1;
        int beat = 1;
        int tick = 0; // of the beat
    };
    /** Is given the text of each marker as the music comes to it. */
    using Told = std::function<void(const std::string &text)>;

    /** @param beside One that may sound at the same time: the same part of both has the same channel. */
    ImusePiece(ImuseChannels &out, const ImusePiece &beside, Told told)
        : _out(out), _beside(beside), _told(std::move(told)) {}

    /** Plays a file's first track from its start, in place of what's playing. */
    void start(std::shared_ptr<const MidiTracks> music);
    /** Lets go of every note, and plays no more. */
    void stop();
    /** The same in so many of ImuseFade's steps. */
    void stopIn(int steps) { _stopsIn = steps; }
    bool playing() const { return bool(_music); }
    Place place() const;
    bool jump(const Place &to, bool sustain);
    void setHook(int id) { _hook = id; }
    void fade(int volume, int steps);
    /** Sends each part's volume, as when that of all music has changed. */
    void sendVolumes();
    /** The seconds, as written, till something is due. */
    double untilNext() const;
    /** Lets no more than that pass. */
    void pass(double seconds);
    void playDue();
    /** One of ImuseFade's steps. */
    void step();
    void endNotes();
    /** Sends all that a synthesizer has to know, but the notes. */
    void sendSettings();

private:
    // A channel of the file. It plays the drums until it's given a program,
    // and then has a channel of the synthesizer's to itself.
    struct Part {
        int channel = kDrumChannel;
        int program = 0;
        int volume = kImuseMaxVolume;
        int pan = 64;
        int modulation = 0;
        int bend = 0;      // from the middle
        int bendRange = 2; // semitones; 0: they swell its volume
        int reserve = 1;   // as many notes at once are safe from other parts'
        int priority = 0;  // over other parts
        bool pedal = false;
        std::bitset<128> notes; // that sound
        std::bitset<128> held;  // of those, let go of under the pedal
    };
    // A note from before a jump, and when it ends.
    struct Lasting {
        int channel = 0;
        int key = 0;
        double left = 0; // ticks
    };
    // Where in a track to go on, and what the events before it set.
    struct Scan {
        size_t next = 0; // the next event
        uint32_t tempo = 500000;
        int beats = 4; // to a measure
        int beatTicks = 480;
        uint32_t measureTick = 0; // where this measure started
        int measure = 1;

        void pass(const MidiTrack::Event &event, int quarter);
        void enter(uint32_t tick);
    };
    static constexpr int kNoChannel = -1; // the others have them all

    const MidiTrack &track() const { return _music->tracks[_track]; }
    double secondsPerTick() const { return _scan.tempo / 1e6 / _music->division; }
    double nextEvent() const; // its tick, or the track's end
    double ticksToNext() const;
    void play(const MidiTrack::Event &event);
    void exclusive(const std::vector<uint8_t> &message);
    void control(Part &part, int number, int value);
    void takeProgram(Part &part, int program);
    int channelFor(const Part &part) const;
    void strike(Part &part, int key, int velocity);
    void letGo(Part &part, int key);
    void rank(const Part &part);
    void silence(Part &part);
    std::vector<Lasting> lasting() const;
    void endBefore(std::vector<Lasting> &notes) const;
    int volumeOf(const Part &part) const;
    void sendVolume(Part &part);
    void bend(Part &part, int by);
    void sendBend(const Part &part);
    void sendSettings(Part &part);
    void sendControl(const Part &part, int number, int value);

    ImuseChannels &_out;
    const ImusePiece &_beside;
    Told _told;
    std::shared_ptr<const MidiTracks> _music;
    size_t _track = 0;
    Scan _scan;
    double _tick = 0;
    std::array<Part, 16> _parts;
    std::vector<Lasting> _lasting;
    int _hook = 0;
    int _jumps = 0; // and markers told of, since time last passed
    ImuseFade _fade{kImuseMaxVolume};
    int _stopsIn = 0; // steps; 0: it doesn't
};

} // namespace reluva::audio
