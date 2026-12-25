// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_file.h"
#include "audio/midi_player.h"
#include "audio/midi_synth.h"
#include "audio/mixer.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <memory>
#include <mutex>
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
 * Plays music as iMUSE does, LucasArts' music system
 * (docs/common/audio/imuse.md): one track of a file at a time, going from
 * place to place where the file's messages or the game say.
 */
class ImuseSequencer {
public:
    /** Takes a message for a synthesizer, as MidiSequencer's. */
    using Sink = MidiSequencer::Sink;
    /** A place in the music, as a musician counts it: only the tick is from 0. */
    struct Place {
        int track = 0; // 0: nothing is playing
        int measure = 1;
        int beat = 1;
        int tick = 0; // of the beat
    };

    explicit ImuseSequencer(Sink sink) : _sink(std::move(sink)) {}

    /** Plays a file's first track from its start, in place of what's playing. */
    void start(std::shared_ptr<const MidiTracks> music);
    /** Lets go of every note, and plays no more. */
    void stop();
    /** Whether a track is playing. */
    bool playing() const { return bool(_music); }
    /** Where the music is. */
    Place place() const;
    /**
     * Goes on from another place at once; with `sustain`, the notes that
     * sound last as long as they would have. False, and nothing changes, if
     * there's no such place.
     */
    bool jump(const Place &to, bool sustain);
    /** Lets the file's jumps with this number be taken, once; 0x80 keeps the next of those always taken from being. */
    void setHook(int id) { _hook = id; }

    /** Fades what's playing, in ImuseFade's steps; at 0 it stops. */
    void fade(int volume, int steps);
    /** The volume of all music. */
    void setVolume(int volume);
    /** How many times as fast as written it plays, fades too; above 0. */
    void setSpeed(double speed);

    /** Lets `seconds` pass, sending what's due. */
    void advance(double seconds);
    /** The seconds that can pass before there may be something to send. */
    double untilNext() const;
    /** Sets up a synthesizer that has had none of the messages so far. */
    void restate();

private:
    // A channel of the file. It plays the drums until it's given a program,
    // and then has a channel of the synthesizer's to itself.
    struct Part {
        int channel = kDrumChannel;
        int program = 0;
        int volume = kImuseMaxVolume;
        int pan = 64;
        int modulation = 0;
        int bend = 0; // from the middle
        int bendRange = 2;
        int reserve = 1;  // as many notes at once are safe from other parts'
        int priority = 0; // over other parts
        bool pedal = false;
        std::bitset<128> notes; // that sound
        std::bitset<128> held;  // of those, let go of under the pedal
    };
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
    void playDue();
    void play(const MidiTrack::Event &event);
    void exclusive(const std::vector<uint8_t> &message);
    void control(Part &part, int number, int value);
    void takeProgram(Part &part, int program);
    void strike(Part &part, int key, int velocity);
    void letGo(Part &part, int key);
    void rank(const Part &part);
    void startNote(int channel, int key, int velocity);
    void endNote(int channel, int key);
    void drop(std::vector<Note>::iterator note);
    void silence(Part &part);
    void endNotes();
    std::vector<Lasting> lasting() const;
    void endBefore(std::vector<Lasting> &notes) const;
    int volumeOf(const Part &part) const;
    void sendVolume(Part &part);
    void sendVolumes();
    void sendBend(const Part &part);
    void sendSettings(Part &part);
    void sendControl(const Part &part, int number, int value);
    void send(int kind, int channel, int data1, int data2) const;
    void step();

    Sink _sink;
    std::shared_ptr<const MidiTracks> _music;
    size_t _track = 0;
    Scan _scan;
    double _tick = 0;
    std::array<Part, 16> _parts;
    const Part *_drums = nullptr; // the part whose volume the drums' channel has
    std::array<Channel, 16> _channels;
    std::vector<Note> _sounding; // the oldest first
    std::vector<Lasting> _lasting;
    int _hook = 0;
    int _jumps = 0; // since time last passed
    ImuseFade _fade{kImuseMaxVolume};
    int _volume = kImuseMaxVolume; // of all music
    double _speed = 1;
    double _clock = 0; // seconds since the last step
};

/**
 * An ImuseSequencer playing through the mixer (Mixer::playOutput) on a
 * synthesizer. Thread-safe: read() runs on the audio thread.
 */
class ImusePlayer : public OutputStream {
public:
    explicit ImusePlayer(MidiPlayer::MakeSynth makeSynth);

    /** As ImuseSequencer has them. */
    ///@{
    using Place = ImuseSequencer::Place;
    void start(std::shared_ptr<const MidiTracks> music);
    void stop();
    bool playing() const;
    Place place() const;
    bool jump(const Place &to, bool sustain);
    void setHook(int id);
    void fade(int volume, int steps);
    void setVolume(int volume);
    void setSpeed(double speed);
    ///@}

    void read(int16_t *out, int frames, int rate) override;

private:
    mutable std::mutex _mutex;
    MidiPlayer::MakeSynth _makeSynth;
    std::unique_ptr<MidiSynth> _synth;
    ImuseSequencer _sequencer;
    std::vector<float> _mix;
};

} // namespace reluva::audio
