// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/dls.h"

#include <array>
#include <cstdint>
#include <memory>

namespace reluva::audio {

class MidiPort;

/**
 * The instruments a MIDI synthesizer (midi.h) plays: what General MIDI's
 * 128 programs and its drum channel's keys sound like. Thread-safe.
 */
class MidiInstruments {
public:
    /** An instrument and the collection its waves are in; null for none. */
    struct Patch {
        const DlsCollection *collection = nullptr;
        const DlsInstrument *instrument = nullptr;
    };
    virtual ~MidiInstruments() = default;
    /**
     * The instrument of a bank and program (0-127): the bank as
     * DlsInstrument::bank, with kDrums for a drum kit. It lasts as long as
     * this does. It may take some milliseconds to make the first time, so
     * the sound's thread should only ask for one asked for before.
     */
    virtual Patch patch(uint32_t bank, uint32_t program) const = 0;
    /**
     * Whether these are played by FM voices, as an OPL3's MIDI driver plays
     * them (fm_synth.h), rather than on recorded waves: patch() has none.
     */
    virtual bool frequencyModulation() const { return false; }
    /**
     * The MIDI output of the player's computer these are, where they are
     * one (midi_port.h): a synthesizer sends its messages there, and
     * patch() has none.
     */
    virtual std::shared_ptr<MidiPort> port() const { return nullptr; }
    /**
     * For music written for another synthesizer: the program each of its
     * programs plays here, where a synthesizer is to change them; none
     * for General MIDI's own.
     */
    virtual const std::array<uint8_t, 128> *programMap() const { return nullptr; }
};

/** By an MT-32 preset timbre's program (0-127), the General MIDI program most like it. */
const std::array<uint8_t, 128> &mt32Programs();
/**
 * `instruments` played as by an MT-32: its melodic parts' program
 * changes through mt32Programs() (docs/common/audio/mt32-map.md).
 */
std::shared_ptr<const MidiInstruments> fromMt32(std::shared_ptr<const MidiInstruments> instruments);

/**
 * Reluva's own General MIDI set, every wave worked out here from partials
 * and noise (docs/common/audio/general-midi.md). One set, shared.
 */
std::shared_ptr<const MidiInstruments> generalMidi();

/**
 * General MIDI on an OPL3's FM voices (fm_synth.h), for a synthesizer to
 * play as a sound card of the time did. One set, shared.
 */
std::shared_ptr<const MidiInstruments> fmVoices();
/**
 * The instruments of a DLS collection, Windows' gm.dls say. A bank it
 * hasn't plays bank 0's program, and a drum kit it hasn't its first.
 */
std::shared_ptr<const MidiInstruments> dlsInstruments(DlsCollection collection);

} // namespace reluva::audio
