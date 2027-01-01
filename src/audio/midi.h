// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/fm_synth.h"
#include "audio/general_midi.h"
#include "audio/mixer.h"
#include "audio/synth.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace reluva::audio {

/**
 * A General MIDI synthesizer: 16 channels' messages, the tenth's to the
 * drums, played on a DlsSynth. As a mixer's OutputStream it plays each
 * message at its time, by a clock the caller gives, not when the mixer
 * happens to ask for sound. Thread-safe.
 * See docs/common/audio/general-midi.md.
 */
class GeneralMidiSynth : public OutputStream {
public:
    /** Milliseconds, asked on the audio thread. */
    using Clock = std::function<double()>;
    /**
     * Plays on `instruments`, on FM voices where they're
     * MidiInstruments::frequencyModulation's. Without a clock, messages
     * take effect at the start of the next read().
     */
    explicit GeneralMidiSynth(std::shared_ptr<const MidiInstruments> instruments, Clock clock = nullptr);
    /** On a port (MidiInstruments::port), its notes are stopped. */
    ~GeneralMidiSynth() override;

    /**
     * A message to be played at `ms` on the clock: its status byte in bits
     * 0-7, then its data bytes. Times before the last one's count as it.
     */
    void send(uint32_t message, double ms = 0);
    /**
     * A system exclusive message, from its 0xf0: "GM System On" resets the
     * synthesizer, "Master Volume" sets its volume, others do nothing.
     */
    void sendExclusive(std::vector<uint8_t> message, double ms = 0);
    /**
     * Forgets the messages still to come, and cuts every note and
     * controller back to the start; on a port, by telling it to.
     */
    void reset();
    /**
     * As reset(), but of the notes and the messages still to come alone:
     * programs and controllers stay as they were last sent. At `ms`.
     */
    void clear(double ms = 0);
    /** The left and right volume, 0 to 1, besides the messages' own; not a port's. */
    void setVolume(double left, double right);
    /** How many voices are sounding. */
    size_t voices() const;

    void read(int16_t *out, int frames, int rate) override;

private:
    struct Channel {
        uint32_t bank = 0;     // as selected, for the next program change
        uint32_t playBank = 0; // the program's
        uint32_t program = 0;
        bool chosen = false;    // the synthesizer has the program
        int bend = 0;           // -8192 to 8191
        int parameter = 0x3fff; // the registered parameter being set; 0x3fff none
        double bendRange = 2;   // semitones
        double coarse = 0;      // tuning, semitones
        double fine = 0;
        std::array<int, 3> data = {}; // each registered parameter's coarse byte
    };
    struct Event {
        double ms;
        uint32_t message;
        std::vector<uint8_t> exclusive;
    };
    MidiInstruments::Patch patchOf(int channel, const Channel &c) const;
    static void selectBank(Channel &c, bool coarse, uint32_t value);
    void add(Event event);
    void start();
    void play(const Event &event);
    void control(int channel, int controller, int value);
    void setPitch(int channel);
    void resetControllers(int channel);

    void silencePort();

    std::shared_ptr<const MidiInstruments> _instruments;
    std::shared_ptr<MidiPort> _port; // the instruments', where they're a port's
    Clock _clock;
    mutable std::mutex _mutex;
    std::unique_ptr<DlsSynth> _synth;
    std::unique_ptr<FMSynth> _fm; // in _synth's place, for FM instruments
    std::array<Channel, 16> _channels;
    std::array<Channel, 16> _sent; // the programs, as of the last message sent
    std::deque<Event> _events;
    double _at = 0;          // on the clock: the next frame's time
    bool _following = false; // the clock has been read
    double _left = 1;
    double _right = 1;
    double _master = 1;
    std::vector<float> _mix;
};

/** A Standard MIDI File's events, its tracks merged into one, in order. */
struct MidiSequence {
    /** A message, or a change of tempo. */
    struct Event {
        uint32_t tick = 0;
        double ms = 0;                  // from the start
        uint32_t message = 0;           // as GeneralMidiSynth::send takes it; 0 for the others
        uint32_t tempo = 0;             // microseconds a quarter note, if that's what it is
        std::vector<uint8_t> exclusive; // from its 0xf0
    };
    std::vector<Event> events;
    int ticksPerQuarter = 0; // 0: its ticks are times of day
    double msPerTick = 0;    // then, always this
    uint32_t lengthTicks = 0;
    double lengthMs = 0;

    /** A tick's time by the tempos up to it, and back. */
    ///@{
    double msAt(double tick) const;
    double tickAt(double ms) const;
    ///@}
};

/**
 * Reads a Standard MIDI File, of format 0 or 1 (2's tracks play one after
 * another), alone or in a RIFF RMID file. A track cut short keeps the
 * events before the cut.
 * @return An error if it isn't one or has no tracks.
 */
Error readMidiFile(const std::vector<uint8_t> &data, MidiSequence &out);

/**
 * Whether it holds its music twice, as files made for Windows 3.1's MIDI
 * Mapper do: for "extended" synthesizers on channels 1 to 10, for
 * "base-level" ones on 13 to 16, and none on 11 and 12.
 */
bool hasTwoParts(const MidiSequence &sequence);
/** Takes out the base-level part's channels. */
void keepExtendedPart(MidiSequence &sequence);

/**
 * A MIDI file playing from one time to another. Notes sounding at the start
 * aren't heard, but programs and controllers are as the file has left them.
 */
class MidiSong : public OutputStream {
public:
    /** @param speed Times as fast as written; `fromMs` and `toMs` are as written. */
    MidiSong(std::shared_ptr<const MidiSequence> sequence, std::shared_ptr<const MidiInstruments> instruments,
             double fromMs, double toMs, double speed = 1);
    void read(int16_t *out, int frames, int rate) override;

private:
    std::shared_ptr<const MidiSequence> _sequence;
    double _ms;
    GeneralMidiSynth _synth;
};

} // namespace reluva::audio
