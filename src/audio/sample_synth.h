// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/dls.h"
#include "audio/midi_player.h"
#include "audio/midi_synth.h"
#include "audio/synth.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

namespace reluva::audio {

/** Reads a DLS or SoundFont file, told apart by its contents. */
Error readInstruments(const std::vector<uint8_t> &data, DlsCollection &out);

/**
 * MIDI on recorded instruments: a DLS or SoundFont file's (dls.h,
 * soundfont.h). A bank it doesn't have falls back to the first, and a drum
 * kit to any there is; a program it doesn't have is silent.
 */
class SampleSynth : public MidiSynth {
public:
    /** Plays the collection's instruments, sharing it. */
    SampleSynth(int rate, std::shared_ptr<const DlsCollection> collection);
    void render(float *out, size_t frames, float gain = 1) override;

protected:
    void noteOn(int channel, int key, int velocity) override { _synth.noteOn(channel, key, velocity); }
    void noteOff(int channel, int key) override { _synth.noteOff(channel, key); }
    void channelChanged(int channel) override;
    void releaseNotes(int channel) override { _synth.releaseNotes(channel); }
    void cutNotes(int channel) override { _synth.cutNotes(channel); }

private:
    const DlsInstrument *instrumentFor(int channel) const;

    std::shared_ptr<const DlsCollection> _collection;
    DlsSynth _synth;
};

/**
 * Reads the DLS or SoundFont file a player has chosen
 * (settings::kMidiInstruments). What `out` makes plays it, sharing one copy.
 */
Error loadInstruments(const std::filesystem::path &file, MidiPlayer::MakeSynth &out);

} // namespace reluva::audio
