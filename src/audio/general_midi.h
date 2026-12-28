// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/dls.h"

#include <cstdint>
#include <memory>

namespace reluva::audio {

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
};

/**
 * Reluva's own General MIDI set, every wave worked out here from partials
 * and noise (docs/common/audio/general-midi.md). One set, shared.
 */
std::shared_ptr<const MidiInstruments> generalMidi();

/**
 * The instruments of a DLS collection, Windows' gm.dls say. A bank it
 * hasn't plays bank 0's program, and a drum kit it hasn't its first.
 */
std::shared_ptr<const MidiInstruments> dlsInstruments(DlsCollection collection);

} // namespace reluva::audio
