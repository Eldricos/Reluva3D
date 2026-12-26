// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "audio/stream.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::audio {

// Tracker music: MOD (ProTracker and its multi-channel kin), S3M (Scream
// Tracker 3), XM (FastTracker 2) and IT (Impulse Tracker). The loaders turn
// each format into one common form, which renderTrackerModule plays whole
// into a sound, or a TrackerStream as it's heard.

/** The file format a module was read from, whose rules the player follows. */
enum class TrackerFormat { kMOD, kS3M, kXM, kIT };

/**
 * TrackerCell::note: 0 none, 1..120 a note (1 = C-0; 61 = C-5, which plays a
 * sample at its c5speed), or one of these.
 */
///@{
constexpr uint8_t kNoteFade = 253;
constexpr uint8_t kNoteCut = 254;
constexpr uint8_t kNoteOff = 255;
///@}

/**
 * One channel's entry in a pattern row. The volume column and effect are in
 * the player's own codes (tracker.cpp), which the loaders translate to.
 */
struct TrackerCell {
    uint8_t note = 0;       // 0 none, 1..120 a note, or kNoteFade, kNoteCut, kNoteOff
    uint8_t instrument = 0; // 1-based, 0 none
    uint8_t volCmd = 0;
    uint8_t volParam = 0;
    uint8_t effect = 0;
    uint8_t param = 0;
};

/** A pattern: its rows of cells, a cell for each of the module's channels. */
struct TrackerPattern {
    int rows = 64;
    std::vector<TrackerCell> cells; // rows x the module's channels
};

/** A sample, converted to 16-bit mono, with its loops and defaults. */
struct TrackerSample {
    std::vector<int16_t> data; // mono
    bool loop = false;
    bool pingPong = false;
    // In frames, loopEnd past the last.
    size_t loopStart = 0;
    size_t loopEnd = 0;
    // IT's sustain loop, played while the key is held.
    bool sustain = false;
    bool sustainPingPong = false;
    size_t sustainStart = 0;
    size_t sustainEnd = 0;
    double c5speed = 8363; // Hz at C-5 (MOD/XM finetune folded in)
    int relativeNote = 0;  // XM
    int volume = 64;       // default, 0..64
    int globalVolume = 64; // IT, 0..64
    int pan = -1;          // default pan 0 (left)..255, -1 none
};

/** An XM or IT instrument's volume or pan envelope, as points in ticks. */
struct TrackerEnvelope {
    /** A point of the envelope. */
    struct Point {
        int tick;
        int value; // 0..64 (pan: 32 is the middle)
    };
    std::vector<Point> points;
    bool enabled = false;
    bool loop = false;
    bool sustain = false;
    // Indices into points.
    int loopStart = 0;
    int loopEnd = 0;
    int sustainStart = 0;
    int sustainEnd = 0;
};

/** XM and IT instruments: which sample each note plays, and envelopes. */
struct TrackerInstrument {
    std::array<uint8_t, 120> sample{}; // per note, 1-based, 0 none
    std::array<uint8_t, 120> note{};   // the note played instead (IT's note map)
    TrackerEnvelope volumeEnvelope;
    TrackerEnvelope panEnvelope;
    int fadeout = 0;        // per tick after release, out of 65536
    int globalVolume = 128; // 0..128
    int pan = -1;           // default pan 0..255, -1 none
};

/** A tracker module (MOD, S3M, XM or IT) read from its file's bytes. */
struct TrackerModule {
    TrackerFormat format = TrackerFormat::kMOD;
    std::string title;
    int channels = 0;
    int speed = 6;
    int tempo = 125;
    int globalVolume = 128;    // 0..128
    int mixVolume = 64;        // 64 is unity (S3M master volume, IT mix volume)
    bool linearSlides = false; // pitch in 1/64 semitones (XM/IT flag), else Amiga periods
    bool s3mEffects = false;   // S3M/IT parameter rules: DxF fine slides, shared memories
    bool effectMemory = false; // a zero parameter repeats the last (all but MOD)
    bool orderMarkers = false; // orders 254 (skip) and 255 (end), S3M/IT
    int restartOrder = 0;
    std::vector<uint8_t> orders;
    std::vector<TrackerPattern> patterns;
    std::vector<TrackerSample> samples;
    std::vector<TrackerInstrument> instruments; // empty: cells name samples directly
    std::vector<uint8_t> channelPan;            // 0..255 per channel
    std::vector<uint8_t> channelVolume;         // 0..64 per channel
};

/**
 * Reads a module, its format told by its contents (anything else is
 * taken for a MOD).
 * @return An error if it doesn't read, or has no orders; `out` is then empty.
 */
Error loadTrackerModule(const std::vector<uint8_t> &data, TrackerModule &out);

/** The module's format's name: "MOD", "S3M", "XM" or "IT". */
std::string trackerFormat(const TrackerModule &m);

/**
 * Renders the song to 16-bit stereo at `rate`, from order `startOrder` (a
 * UE1 "song section"), until it ends or loops back (to a row already played)
 * or `maxSeconds` pass. out.loopStart is where the loop goes back to and
 * out.loopEnd its end, so the sound can be played looped.
 * @param rate 1,000 to 384,000 Hz; any other fails.
 */
Error renderTrackerModule(const TrackerModule &m, int rate, int startOrder, double maxSeconds, Sound &out);

/**
 * A module played as the mixer pulls it (Mixer::play), a tick at a time:
 * it starts at once, holds no more than a tick's sound, and has no length
 * cap. Until it first goes back to a row already played its sound is
 * renderTrackerModule's, sample for sample. Then, looping, it plays on
 * from there as a tracker does, its channels still sounding and its speed,
 * tempo and global volume as they were; not looping, it ends there. A
 * song with nothing playable after it starts over from its first order.
 * Read only on one thread at a time (the mixer's, once it plays).
 */
class TrackerStream : public Stream {
public:
    /**
     * Makes a stream of `module`, 16-bit stereo at `rate`, from order
     * `startOrder`.
     * @param rate 1,000 to 384,000 Hz; any other fails.
     * @return An error for nothing playable from that order, or the rate; `out` is then null.
     */
    static Error open(TrackerModule module, int rate, int startOrder, bool loop, std::shared_ptr<TrackerStream> &out);
    ~TrackerStream() override;
    TrackerStream(const TrackerStream &) = delete;
    TrackerStream &operator=(const TrackerStream &) = delete;

    int read(int16_t *out, int samples) override;
    bool stereo() const override { return true; }
    int rate() const override { return _rate; }
    bool ended() const override;
    /** How many times, looping, it has come back round to where it first went back to, or started over. */
    int laps() const;

private:
    struct State;
    TrackerStream(std::unique_ptr<State> state, int rate);

    std::unique_ptr<State> _state;
    int _rate;
};

} // namespace reluva::audio
