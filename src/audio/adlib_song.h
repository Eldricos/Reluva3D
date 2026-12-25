// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/opl.h"
#include "audio/stream.h"
#include "common/types.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::audio {

// Songs for the AdLib card in the format of its maker's own composer
// (docs/common/audio/adlib-song.md): read, turned into what's written to
// the card's chip, and played on an emulated one.

/** An instrument: 13 values for each of its two operators, then each one's waveform. */
using AdLibInstrument = std::array<uint8_t, 28>;

/** A song: its header, and its events as they're stored. */
struct AdLibSong {
    std::string name;
    int ticksPerBeat = 0;
    int beatsPerMeasure = 0;
    int beatsPerMinute = 0;
    bool percussion = false;     ///< Channels 6 to 10 are drums, not 6 to 8 instruments.
    int bendRange = 1;           ///< Semitones a full bend is, 1 to 12.
    uint32_t ticks = 0;          ///< Its length, counted from its events.
    std::vector<uint8_t> events; ///< Each after its delay, up to the end's 0xfc.
};

/** Reads a song (`.mus`), all its events checked; `out` is only set if they're sound. */
Error readAdLibSong(std::span<const uint8_t> data, AdLibSong &out);

/** Instruments stored one after another, 28 words each; what's left over at the end is ignored. */
std::vector<AdLibInstrument> readAdLibInstruments(std::span<const uint8_t> data);

/**
 * What a song writes to the card's chip, and when, just as AdLib's driver
 * works it out.
 */
class AdLibSequencer {
public:
    /** A register's new value. */
    struct Write {
        uint8_t reg = 0;
        uint8_t value = 0;
        /** Equal when both are. */
        bool operator==(const Write &) const = default;
    };

    AdLibSequencer(AdLibSong song, std::vector<AdLibInstrument> instruments);

    /**
     * Plays the events that are due, adding what they write to `out` (the
     * first time, what sets the chip up too). Past the end the song starts
     * again, as games loop it.
     * @return Ticks until the next are due.
     */
    int step(std::vector<Write> &out);
    /** Ticks a second now, by the PC's timer; the song may change it. */
    double tickRate() const { return _tickRate; }
    /** How many times it has got to its end. */
    int timesPlayed() const { return _timesPlayed; }
    /** Lets go of every note. */
    void silence(std::vector<Write> &out);

private:
    static constexpr int kChannels = 11;
    static constexpr int kSlots = 18; // the chip's operators

    void write(int reg, int value);
    void setUp();
    void setTempo(int beatsPerMinute);
    void event();
    int delay();
    void noteOn(int channel, int note);
    void noteOff(int channel);
    void setVolume(int channel, int volume);
    void setInstrument(int channel, int instrument);
    void setBend(int channel, int bend);
    void setPitch(int voice, int note, bool on);
    void setSlot(int slot, std::span<const uint8_t, 13> values, int wave);
    void writeLevel(int slot);
    void writeDrums();
    bool isDrum(int channel) const;

    AdLibSong _song;
    std::vector<AdLibInstrument> _instruments;
    std::vector<Write> *_out = nullptr; // the step's
    size_t _at = 0;                     // into the song's events,
    size_t _start = 0;                  // whose first is here, after its delay
    bool _started = false;
    int _timesPlayed = 0;
    double _tickRate = 0;
    uint8_t _status = 0;                    // the last event's, for those that leave it out
    std::array<int, kChannels> _velocity{}; // the last note's
    // The driver's: notes are its own, an octave below MIDI's.
    struct Voice {
        int note = 0;
        bool on = false;
        int bentNotes = 0; // by whole semitones,
        int bentSteps = 0; // and up from there by 25ths of one
    };
    std::array<Voice, kChannels> _voices{};
    std::array<int, kSlots> _volumes{};
    std::array<std::array<uint8_t, 14>, kSlots> _slots{}; // an instrument's values, and its waveform
    int _drums = 0;                                       // register 0xbd's bits for those sounding
};

/** How long a song is, in seconds, its changes of tempo counted. */
double adLibSongSeconds(const AdLibSong &song);

/** A song playing on an emulated AdLib. */
class AdLibPlayer : public Stream {
public:
    /** Plays it `loops` times (0: until stopped), at `rate` samples a second. */
    AdLibPlayer(AdLibSong song, std::vector<AdLibInstrument> instruments, int rate, int loops = 1);

    /**
     * Lets go of every note and stays there in the song, or goes on from
     * there. Can be called while it plays, from another thread.
     */
    void setHeld(bool held) { _held = held; }

    int read(int16_t *out, int samples) override;
    bool stereo() const override { return false; }
    int rate() const override { return _rate; }
    bool ended() const override;

private:
    void write();

    AdLibSequencer _sequencer;
    OPLChip _chip;
    std::vector<AdLibSequencer::Write> _writes;
    int _rate;
    int _loops;
    double _untilStep = 0; // samples
    std::atomic<bool> _held = false;
    bool _silenced = false; // the notes were let go of for it
};

} // namespace reluva::audio
