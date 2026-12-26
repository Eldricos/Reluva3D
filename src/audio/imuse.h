// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/imuse_piece.h"
#include "audio/midi_file.h"
#include "audio/midi_player.h"
#include "audio/midi_synth.h"
#include "audio/mixer.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace reluva::audio {

/**
 * Plays music as iMUSE does, LucasArts' music system
 * (docs/common/audio/imuse.md): one track of a file at a time, going from
 * place to place where the file's messages or the game say.
 */
class ImuseSequencer {
public:
    /** Takes a message for a synthesizer, as MidiSequencer's. */
    using Sink = ImuseChannels::Sink;
    using Place = ImusePiece::Place;
    using Told = ImusePiece::Told;

    explicit ImuseSequencer(Sink sink) : _out(std::move(sink)) {}
    ImuseSequencer(const ImuseSequencer &) = delete;
    ImuseSequencer &operator=(const ImuseSequencer &) = delete;

    /** Plays a file's first track from its start, in place of what's playing. */
    void start(std::shared_ptr<const MidiTracks> music);
    /**
     * The same, but what's playing goes on for so many of ImuseFade's steps.
     * It has no more say: all that follows is about the new one.
     */
    void handOver(std::shared_ptr<const MidiTracks> music, int steps);
    /** Lets go of every note, and plays no more. */
    void stop();
    /** Whether a track is playing. */
    bool playing() const { return main().playing(); }
    /** Where the music is. */
    Place place() const { return main().place(); }
    /**
     * Goes on from another place at once; with `sustain`, the notes that
     * sound last as long as they would have. False, and nothing changes, if
     * there's no such place.
     */
    bool jump(const Place &to, bool sustain) { return main().jump(to, sustain); }
    /** Lets the file's jumps with this number be taken, once; 0x80 keeps the next of those always taken from being. */
    void setHook(int id) { main().setHook(id); }
    /** Has something told of each of the file's markers with a text, as the music comes to it. It may call any of these. */
    void onMarker(Told told) { _told = std::move(told); }

    /** Fades what's playing, in ImuseFade's steps; at 0 it stops. */
    void fade(int volume, int steps) { main().fade(volume, steps); }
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
    ImusePiece &main() { return *_pieces[_main]; }
    const ImusePiece &main() const { return *_pieces[_main]; }
    void tell(const ImusePiece &piece, const std::string &text);
    double untilDue() const;
    void playDue();

    ImuseChannels _out;
    ImusePiece _first{_out, _second, [this](const std::string &text) { tell(_first, text); }};
    ImusePiece _second{_out, _first, [this](const std::string &text) { tell(_second, text); }};
    std::array<ImusePiece *, 2> _pieces = {&_first, &_second};
    size_t _main = 0; // the other is on its way out, or silent
    Told _told;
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
    /** Holds the music where it is, or lets it go on. What sounds rings on: a volume of 0 ends it. */
    void pause(bool on);
    /** Has something done to the sequencer between two of its messages; what it's told of markers, too, comes then. */
    void conduct(const std::function<void(ImuseSequencer &)> &work);

    void read(int16_t *out, int frames, int rate) override;

private:
    mutable std::mutex _mutex;
    MidiPlayer::MakeSynth _makeSynth;
    std::unique_ptr<MidiSynth> _synth;
    ImuseSequencer _sequencer;
    bool _paused = false;
    std::vector<float> _mix;
};

} // namespace reluva::audio
