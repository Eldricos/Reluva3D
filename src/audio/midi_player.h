// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_file.h"
#include "audio/midi_synth.h"
#include "audio/mixer.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace reluva::audio {

/**
 * Sends a MIDI file's messages as time passes, to whatever takes them: a
 * synthesizer, or a program's own device.
 */
class MidiSequencer {
public:
    /** Takes a message: its status and two bytes. */
    using Sink = std::function<void(uint8_t status, uint8_t data1, uint8_t data2)>;
    /** At the music's start, shared with the caller. */
    MidiSequencer(std::shared_ptr<const MidiFile> file, Sink sink);

    /** Lets `seconds` pass, sending what's due; past the end, only when looping. */
    void advance(double seconds);
    /** The seconds that can pass before there's something to send, or the end; 0 once finished. */
    double untilNext() const;
    /** Whether the end was reached. */
    bool finished() const { return _finished; }

    /** Where it is in the music, in seconds at its own tempo. */
    double position() const { return _position; }
    /**
     * Goes to a place in the music: every note is let go, and the channels are
     * set as they would be had it played up to there.
     */
    void seek(double seconds);
    /** Lets go of every note. */
    void releaseNotes();
    /** Whether it goes back to `start` (seconds) from the end, for ever. */
    void setLoop(bool loop, double start = 0);
    /** How many times as fast as written it plays; above 0. */
    void setSpeed(double speed);

private:
    std::shared_ptr<const MidiFile> _file;
    Sink _sink;
    size_t _next = 0; // the next event
    double _position = 0;
    double _speed = 1;
    double _loopStart = 0;
    bool _loop = false;
    bool _finished = false;
};

/**
 * Fills an OutputStream's frames from a synthesizer, in pieces that end
 * where the next message is due: in `untilNext()` seconds, which
 * `advance()` lets pass. Silence without a synthesizer. `mix` is room to
 * work in.
 */
void renderInTime(MidiSynth *synth, int16_t *out, int frames, int rate, std::vector<float> &mix,
                  const std::function<double()> &untilNext, const std::function<void(double seconds)> &advance);

/**
 * A MIDI file playing through the mixer (Mixer::playOutput) on a
 * synthesizer. Thread-safe: read() runs on the audio thread.
 */
class MidiPlayer : public OutputStream {
public:
    /** Makes a synthesizer for an output rate. */
    using MakeSynth = std::function<std::unique_ptr<MidiSynth>(int rate)>;
    /** Plays from the start, at once when read. */
    MidiPlayer(std::shared_ptr<const MidiFile> file, MakeSynth makeSynth);

    /** As MidiSequencer has them. */
    ///@{
    void seek(double seconds);
    void setLoop(bool loop, double start = 0);
    void setSpeed(double speed);
    double position() const;
    bool finished() const;
    ///@}
    /** Holds the music where it is, its notes let go, or plays on. */
    void setPaused(bool paused);

    void read(int16_t *out, int frames, int rate) override;

private:
    mutable std::mutex _mutex;
    MakeSynth _makeSynth;
    std::unique_ptr<MidiSynth> _synth;
    MidiSequencer _sequencer;
    std::vector<float> _mix;
    bool _paused = false;
};

} // namespace reluva::audio
